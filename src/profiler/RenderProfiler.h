#pragma once

#include "profiler/MetricAccumulator.h"
#include "profiler/ScenarioState.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace accelerator::trace
{
    class TraceWriter;
}

namespace accelerator::profiler
{
    enum class RenderTimingBoundary : std::uint8_t
    {
        kPrimaryRenderGroup,
        kPrimarySceneBody,
        kProducerGroup1,
        kProducerGroup2,
        kProducerGroup2ManagerCall1,
        kProducerGroup2ManagerCall2,
        kProducerGroup2ManagerCall3,
        kProducerGroup2ManagerCall4,
        kProducerGroup2ManagerCall4PageConstruction,
        kProducerGroup2ManagerCall4DirectTraversal,
        kProducerGroup2ManagerCall4AlternateTraversal,
        kProducerGroup2ManagerCall4PriorWorkDrain,
        kProducerGroup2ManagerCall4RecordProcessPublish,
        kProducerGroup2ManagerCall4DirectRecordProcess,
        kProducerGroup2ManagerCall5,
        kProducerGroup2OwnedPublishA,
        kProducerGroup2OwnedPublishB,
        kProducerGroup3,
        kProducerGroup4,
        kProducerGroup5,
        kSubmissionBarrier,
        kCount
    };

    // Owned by FO4VR's serialized primary-render role. The role may migrate
    // between Windows threads across frames, but these verified callsites
    // are nested on the same primary-render execution path and do not execute in
    // parallel. No engine pointer or thread identity is retained.
    class RenderProfiler
    {
    public:
        RenderProfiler(trace::TraceWriter& writer, ScenarioState& scenario) noexcept;

        void record(RenderTimingBoundary boundary, std::uint64_t nanoseconds,
            std::chrono::steady_clock::time_point completedAt, std::uint64_t frameCount) noexcept;
        void resetForScenarioTransition() noexcept;

    private:
        static constexpr auto REPORT_INTERVAL = std::chrono::seconds(1);
        static constexpr auto BOUNDARY_COUNT = static_cast<std::size_t>(RenderTimingBoundary::kCount);

        [[nodiscard]] static constexpr std::size_t index(RenderTimingBoundary boundary) noexcept
        {
            return static_cast<std::size_t>(boundary);
        }

        [[nodiscard]] static std::string_view metricName(RenderTimingBoundary boundary) noexcept;
        void publishWindow(std::chrono::steady_clock::time_point completedAt, std::uint64_t frameCount) noexcept;
        void publishMetric(std::string_view name, const MetricSnapshot& snapshot,
            const ScenarioSnapshot& scenario, std::uint64_t steadyNanoseconds,
            std::uint64_t frameFirst, std::uint64_t frameLast) noexcept;

        trace::TraceWriter& _writer;
        ScenarioState& _scenario;
        std::array<MetricAccumulator, BOUNDARY_COUNT> _metrics{};
        std::chrono::steady_clock::time_point _reportStart{};
        std::uint64_t _reportFirstFrame{ 1 };
        bool _hasReportStart{};
    };
}
