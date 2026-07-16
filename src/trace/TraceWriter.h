#pragma once

#include "trace/BoundedMpscQueue.h"
#include "trace/TraceRecord.h"

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string_view>
#include <thread>

namespace accelerator::trace
{
    class TraceWriter
    {
    public:
        using FailureCallback = void (*)(std::string_view operation) noexcept;

        TraceWriter() = default;
        ~TraceWriter();

        TraceWriter(const TraceWriter&) = delete;
        TraceWriter& operator=(const TraceWriter&) = delete;

        [[nodiscard]] bool start(const std::filesystem::path& path, FailureCallback failureCallback = nullptr) noexcept;
        void stop() noexcept;
        [[nodiscard]] bool submit(TraceRecord record) noexcept;
        [[nodiscard]] bool submitBatch(TraceBatch batch) noexcept;

        [[nodiscard]] bool running() const noexcept { return _running.load(std::memory_order_acquire); }
        [[nodiscard]] bool writeFailed() const noexcept { return _writeFailed.load(std::memory_order_acquire); }
        [[nodiscard]] std::uint64_t droppedRecords() const noexcept { return _droppedTotal.load(std::memory_order_acquire); }

    private:
        void run(std::stop_token stopToken) noexcept;
        void drain() noexcept;
        void writeRecord(const TraceRecord& record) noexcept;
        void flushIfDue(bool force) noexcept;
        void recordRuntimeWriteFailure(std::string_view operation) noexcept;

        static constexpr std::size_t QUEUE_CAPACITY = 64;
        static constexpr std::size_t OUTPUT_BUFFER_SIZE = 256 * 1024;
        static constexpr auto WAIT_INTERVAL = std::chrono::milliseconds(250);
        static constexpr auto FLUSH_INTERVAL = std::chrono::seconds(2);
        using Queue = BoundedMpscQueue<TraceBatch, QUEUE_CAPACITY>;
        std::unique_ptr<Queue> _queue;
        std::array<char, OUTPUT_BUFFER_SIZE> _outputBuffer{};
        std::ofstream _output;
        std::jthread _worker;
        std::condition_variable_any _wake;
        std::mutex _waitMutex;
        std::atomic<bool> _pending{};
        std::atomic<bool> _running{};
        std::atomic<bool> _writeFailed{};
        std::uint64_t _runId{};
        std::atomic<std::uint64_t> _nextSequence{ 1 };
        std::atomic<std::uint64_t> _droppedPending{};
        std::atomic<std::uint64_t> _droppedTotal{};
        std::chrono::steady_clock::time_point _nextFlush{};
        FailureCallback _failureCallback{};
        bool _dirty{};
    };
}
