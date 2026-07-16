#pragma once

#include "trace/BoundedMpscQueue.h"
#include "trace/TraceRecord.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>

namespace accelerator::trace
{
    class TraceWriter
    {
    public:
        TraceWriter() = default;
        ~TraceWriter();

        TraceWriter(const TraceWriter&) = delete;
        TraceWriter& operator=(const TraceWriter&) = delete;

        [[nodiscard]] bool start(const std::filesystem::path& path) noexcept;
        void stop() noexcept;
        [[nodiscard]] bool submit(TraceRecord record) noexcept;

        [[nodiscard]] bool running() const noexcept { return _running.load(std::memory_order_acquire); }
        [[nodiscard]] bool writeFailed() const noexcept { return _writeFailed.load(std::memory_order_acquire); }
        [[nodiscard]] std::uint64_t droppedRecords() const noexcept { return _droppedTotal.load(std::memory_order_acquire); }

    private:
        void run(std::stop_token stopToken) noexcept;
        void drain() noexcept;
        void writeRecord(const TraceRecord& record) noexcept;

        static constexpr std::size_t QUEUE_CAPACITY = 1024;
        BoundedMpscQueue<TraceRecord, QUEUE_CAPACITY> _queue;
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
    };
}
