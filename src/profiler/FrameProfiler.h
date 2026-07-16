#pragma once

#include "profiler/MetricAccumulator.h"
#include "profiler/ScenarioState.h"

#include <chrono>
#include <cstdint>
#include <string_view>

namespace accelerator::trace
{
    struct TraceBatch;
    class TraceWriter;
}

namespace accelerator::profiler
{
    class FrameProfiler
    {
    public:
        FrameProfiler(trace::TraceWriter& writer, ScenarioState& scenario) noexcept;

        void onFrameBoundary(std::chrono::steady_clock::time_point now) noexcept;
        void completeFrameBoundary(std::uint64_t hookNanoseconds) noexcept;
        void resetForScenarioTransition() noexcept;

        [[nodiscard]] std::uint64_t frameCount() const noexcept { return _frameCount; }

    private:
        void appendMetric(trace::TraceBatch& batch, std::string_view name, const MetricSnapshot& snapshot, const ScenarioSnapshot& scenario,
            std::uint64_t steadyNanoseconds, std::uint64_t frameFirst, std::uint64_t frameLast) noexcept;

        static constexpr auto REPORT_INTERVAL = std::chrono::seconds(1);

        trace::TraceWriter& _writer;
        ScenarioState& _scenario;
        MetricAccumulator _frameCadence;
        MetricAccumulator _hookOverhead;
        MetricAccumulator _reportPublicationOverhead;
        std::chrono::steady_clock::time_point _previousBoundary{};
        std::chrono::steady_clock::time_point _reportStart{};
        std::uint64_t _frameCount{};
        std::uint64_t _reportFirstFrame{ 1 };
        bool _hasPreviousBoundary{};
        bool _reportDue{};
    };
}
