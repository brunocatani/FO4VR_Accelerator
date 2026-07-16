#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>

namespace accelerator::profiler
{
    struct MetricSnapshot
    {
        std::uint64_t count{};
        std::uint64_t totalNanoseconds{};
        std::uint64_t minimumNanoseconds{};
        std::uint64_t maximumNanoseconds{};
    };

    // Main-thread owned. Future worker instrumentation must use a separate per-thread
    // accumulator and publish through the bounded MPSC trace queue.
    class MetricAccumulator
    {
    public:
        void add(const std::uint64_t nanoseconds) noexcept
        {
            ++_count;
            _totalNanoseconds += nanoseconds;
            _minimumNanoseconds = std::min(_minimumNanoseconds, nanoseconds);
            _maximumNanoseconds = std::max(_maximumNanoseconds, nanoseconds);
        }

        [[nodiscard]] MetricSnapshot snapshotAndReset() noexcept
        {
            MetricSnapshot snapshot{
                _count,
                _totalNanoseconds,
                _count == 0 ? 0 : _minimumNanoseconds,
                _maximumNanoseconds
            };
            reset();
            return snapshot;
        }

        void reset() noexcept
        {
            _count = 0;
            _totalNanoseconds = 0;
            _minimumNanoseconds = std::numeric_limits<std::uint64_t>::max();
            _maximumNanoseconds = 0;
        }

    private:
        std::uint64_t _count{};
        std::uint64_t _totalNanoseconds{};
        std::uint64_t _minimumNanoseconds{ std::numeric_limits<std::uint64_t>::max() };
        std::uint64_t _maximumNanoseconds{};
    };
}
