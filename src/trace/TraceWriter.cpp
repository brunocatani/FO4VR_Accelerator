#include "trace/TraceWriter.h"

#include "trace/TraceJson.h"

namespace accelerator::trace
{
    TraceWriter::~TraceWriter()
    {
        stop();
    }

    bool TraceWriter::start(const std::filesystem::path& path) noexcept
    {
        if (_running.load(std::memory_order_acquire)) {
            return true;
        }

        try {
            std::filesystem::create_directories(path.parent_path());
            _output.open(path, std::ios::out | std::ios::app);
        } catch (...) {
            _writeFailed.store(true, std::memory_order_release);
            return false;
        }

        if (!_output.is_open()) {
            _writeFailed.store(true, std::memory_order_release);
            return false;
        }

        _runId = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());
        _writeFailed.store(false, std::memory_order_release);
        _running.store(true, std::memory_order_release);
        try {
            _worker = std::jthread([this](const std::stop_token stopToken) { run(stopToken); });
        } catch (...) {
            _running.store(false, std::memory_order_release);
            _writeFailed.store(true, std::memory_order_release);
            _output.close();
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
            _output.flush();
            _output.close();
        }
    }

    bool TraceWriter::submit(TraceRecord record) noexcept
    {
        if (!_running.load(std::memory_order_acquire)) {
            return false;
        }

        record.runId = _runId;
        record.sequence = _nextSequence.fetch_add(1, std::memory_order_relaxed);
        if (!_queue.tryPush(record)) {
            _droppedPending.fetch_add(1, std::memory_order_relaxed);
            _droppedTotal.fetch_add(1, std::memory_order_relaxed);
            return false;
        }

        _pending.store(true, std::memory_order_release);
        _wake.notify_one();
        return true;
    }

    void TraceWriter::run(const std::stop_token stopToken) noexcept
    {
        while (!stopToken.stop_requested()) {
            {
                std::unique_lock lock(_waitMutex);
                _wake.wait_for(lock, stopToken, std::chrono::milliseconds(250), [this] { return _pending.load(std::memory_order_acquire); });
                _pending.store(false, std::memory_order_release);
            }
            drain();
        }
        drain();
    }

    void TraceWriter::drain() noexcept
    {
        TraceRecord record{};
        while (_queue.tryPop(record)) {
            writeRecord(record);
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

        if (_output.is_open()) {
            _output.flush();
        }
    }

    void TraceWriter::writeRecord(const TraceRecord& record) noexcept
    {
        if (_writeFailed.load(std::memory_order_acquire) || !_output.is_open()) {
            return;
        }
        try {
            _output << toJsonLine(record);
            if (!_output.good()) {
                _writeFailed.store(true, std::memory_order_release);
            }
        } catch (...) {
            _writeFailed.store(true, std::memory_order_release);
        }
    }
}
