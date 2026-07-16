#include "trace/TraceWriter.h"

#include "trace/TraceJson.h"

#include <Windows.h>

#include <utility>

namespace accelerator::trace
{
    namespace
    {
        // THREAD_MODE_BACKGROUND_BEGIN lowers both CPU and I/O scheduling for
        // the calling thread. Failure is non-fatal: queue publication remains
        // bounded and non-waiting even on systems that reject background mode.
        class BackgroundSchedulingGuard
        {
        public:
            BackgroundSchedulingGuard() noexcept :
                _active(::SetThreadPriority(::GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN) != FALSE)
            {}

            ~BackgroundSchedulingGuard()
            {
                if (_active) {
                    (void)::SetThreadPriority(::GetCurrentThread(), THREAD_MODE_BACKGROUND_END);
                }
            }

            BackgroundSchedulingGuard(const BackgroundSchedulingGuard&) = delete;
            BackgroundSchedulingGuard& operator=(const BackgroundSchedulingGuard&) = delete;

        private:
            bool _active{};
        };
    }

    TraceWriter::~TraceWriter()
    {
        stop();
    }

    bool TraceWriter::start(const std::filesystem::path& path, const FailureCallback failureCallback) noexcept
    {
        if (_running.load(std::memory_order_acquire)) {
            return true;
        }

        try {
            _queue = std::make_unique<Queue>();
            std::filesystem::create_directories(path.parent_path());
            _output.clear();
            (void)_output.rdbuf()->pubsetbuf(_outputBuffer.data(), static_cast<std::streamsize>(_outputBuffer.size()));
            _output.open(path, std::ios::out | std::ios::app);
        } catch (...) {
            _writeFailed.store(true, std::memory_order_release);
            if (_output.is_open()) {
                _output.close();
            }
            _queue.reset();
            return false;
        }

        if (!_output.is_open()) {
            _writeFailed.store(true, std::memory_order_release);
            _queue.reset();
            return false;
        }

        _failureCallback = failureCallback;
        _runId = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());
        _writeFailed.store(false, std::memory_order_release);
        _pending.store(false, std::memory_order_release);
        _nextSequence.store(1, std::memory_order_release);
        _droppedPending.store(0, std::memory_order_release);
        _droppedTotal.store(0, std::memory_order_release);
        _dirty = false;
        _running.store(true, std::memory_order_release);
        try {
            _worker = std::jthread([this](const std::stop_token stopToken) { run(stopToken); });
        } catch (...) {
            _running.store(false, std::memory_order_release);
            _writeFailed.store(true, std::memory_order_release);
            _output.close();
            _queue.reset();
            _failureCallback = nullptr;
            return false;
        }
        return true;
    }

    void TraceWriter::stop() noexcept
    {
        if (!_running.exchange(false, std::memory_order_acq_rel)) {
            return;
        }

        if (_worker.joinable()) {
            _worker.request_stop();
            _wake.notify_all();
            _worker.join();
        }

        drain();
        if (_output.is_open()) {
            flushIfDue(true);
            _output.close();
        }
        _queue.reset();
        _failureCallback = nullptr;
    }

    bool TraceWriter::submit(TraceRecord record) noexcept
    {
        TraceBatch batch{};
        if (!batch.tryAppend(record)) {
            return false;
        }
        return submitBatch(std::move(batch));
    }

    bool TraceWriter::submitBatch(TraceBatch batch) noexcept
    {
        if (!_running.load(std::memory_order_acquire) || _writeFailed.load(std::memory_order_acquire) ||
            !_queue || batch.empty() || batch.count > batch.records.size()) {
            return false;
        }

        const auto firstSequence = _nextSequence.fetch_add(batch.count, std::memory_order_relaxed);
        for (std::uint32_t index = 0; index < batch.count; ++index) {
            batch.records[index].runId = _runId;
            batch.records[index].sequence = firstSequence + index;
        }

        if (!_queue->tryPush(batch)) {
            _droppedPending.fetch_add(batch.count, std::memory_order_relaxed);
            _droppedTotal.fetch_add(batch.count, std::memory_order_relaxed);
            return false;
        }

        if (!_pending.exchange(true, std::memory_order_acq_rel)) {
            _wake.notify_one();
        }
        return true;
    }

    void TraceWriter::run(const std::stop_token stopToken) noexcept
    {
        BackgroundSchedulingGuard backgroundScheduling;
        _nextFlush = std::chrono::steady_clock::now() + FLUSH_INTERVAL;

        while (!stopToken.stop_requested()) {
            {
                std::unique_lock lock(_waitMutex);
                _wake.wait_for(lock, stopToken, WAIT_INTERVAL, [this] { return _pending.load(std::memory_order_acquire); });
                _pending.store(false, std::memory_order_release);
            }
            drain();
            flushIfDue(false);
        }
        drain();
        flushIfDue(true);
    }

    void TraceWriter::drain() noexcept
    {
        TraceBatch batch{};
        while (_queue && _queue->tryPop(batch)) {
            for (std::uint32_t index = 0; index < batch.count && index < batch.records.size(); ++index) {
                writeRecord(batch.records[index]);
            }
        }

        const auto dropped = _droppedPending.exchange(0, std::memory_order_acq_rel);
        if (dropped != 0) {
            TraceRecord diagnostic{};
            diagnostic.kind = RecordKind::kDiagnostic;
            diagnostic.runId = _runId;
            diagnostic.sequence = _nextSequence.fetch_add(1, std::memory_order_relaxed);
            diagnostic.steadyNanoseconds = static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
            diagnostic.name.assign("trace_queue_overflow");
            diagnostic.detail.assign("bounded queue dropped records");
            diagnostic.count = dropped;
            writeRecord(diagnostic);
        }
    }

    void TraceWriter::writeRecord(const TraceRecord& record) noexcept
    {
        if (_writeFailed.load(std::memory_order_acquire) || !_output.is_open()) {
            return;
        }
        try {
            const auto line = toJsonLine(record);
            _output.write(line.data(), static_cast<std::streamsize>(line.size()));
            if (!_output.good()) {
                recordRuntimeWriteFailure("write");
            } else {
                _dirty = true;
            }
        } catch (...) {
            recordRuntimeWriteFailure("write");
        }
    }

    void TraceWriter::flushIfDue(const bool force) noexcept
    {
        if (!_dirty || _writeFailed.load(std::memory_order_acquire) || !_output.is_open()) {
            return;
        }

        const auto now = std::chrono::steady_clock::now();
        if (!force && now < _nextFlush) {
            return;
        }

        try {
            _output.flush();
            if (!_output.good()) {
                recordRuntimeWriteFailure("flush");
            } else {
                _dirty = false;
            }
        } catch (...) {
            recordRuntimeWriteFailure("flush");
        }
        _nextFlush = now + FLUSH_INTERVAL;
    }

    void TraceWriter::recordRuntimeWriteFailure(const std::string_view operation) noexcept
    {
        if (_writeFailed.exchange(true, std::memory_order_acq_rel)) {
            return;
        }

        // The trace stream cannot report its own failure. Emit exactly one
        // out-of-band diagnostic from the background writer thread. Producer
        // submissions observe the sticky flag and return without queueing,
        // notifying, formatting, or attempting more trace I/O.
        if (_failureCallback) {
            _failureCallback(operation);
        }
    }
}
