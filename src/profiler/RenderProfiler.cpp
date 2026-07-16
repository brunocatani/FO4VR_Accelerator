#include "profiler/RenderProfiler.h"

#include "trace/TraceWriter.h"

#include <utility>

namespace accelerator::profiler
{
    RenderProfiler::RenderProfiler(trace::TraceWriter& writer, ScenarioState& scenario) noexcept :
        _writer(writer),
        _scenario(scenario)
    {}

    void RenderProfiler::record(const RenderTimingBoundary boundary, const std::uint64_t nanoseconds,
        const std::chrono::steady_clock::time_point completedAt, const std::uint64_t frameCount) noexcept
    {
        const auto metricIndex = index(boundary);
        if (metricIndex >= _metrics.size()) {
            return;
        }

        if (!_hasReportStart) {
            _reportStart = completedAt;
            _reportFirstFrame = frameCount;
            _hasReportStart = true;
        }
        _metrics[metricIndex].add(nanoseconds);

        // The outer group returns after every nested scene-body and barrier
        // sample for that invocation. Publishing here keeps complete nested
        // samples in the same window without adding work to every inner hook.
        if (boundary == RenderTimingBoundary::kPrimaryRenderGroup &&
            completedAt - _reportStart >= REPORT_INTERVAL) {
            publishWindow(completedAt, frameCount);
        }
    }

    void RenderProfiler::recordCounter(const RenderCounterBoundary boundary, const std::uint64_t count,
        const std::chrono::steady_clock::time_point completedAt, const std::uint64_t frameCount) noexcept
    {
        const auto counterIndex = static_cast<std::size_t>(boundary);
        if (counterIndex >= _counters.size() || count == 0) {
            return;
        }

        if (!_hasReportStart) {
            _reportStart = completedAt;
            _reportFirstFrame = frameCount;
            _hasReportStart = true;
        }
        _counters[counterIndex] += count;
    }

    void RenderProfiler::resetForScenarioTransition() noexcept
    {
        for (auto& metric : _metrics) {
            metric.reset();
        }
        _counters.fill(0);
        _reportPublicationOverhead.reset();
        _reportStart = {};
        _reportFirstFrame = 1;
        _hasReportStart = false;
    }

    std::string_view RenderProfiler::metricName(const RenderTimingBoundary boundary) noexcept
    {
        switch (boundary) {
        case RenderTimingBoundary::kPrimaryRenderGroup:
            return "primary_render_group_total";
        case RenderTimingBoundary::kPrimarySceneBody:
            return "primary_scene_body_total";
        case RenderTimingBoundary::kProducerGroup1:
            return "render_producer_group_1_total";
        case RenderTimingBoundary::kProducerGroup2:
            return "render_producer_group_2_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall1:
            return "render_producer_group_2_manager_call_1_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall2:
            return "render_producer_group_2_manager_call_2_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall3:
            return "render_producer_group_2_manager_call_3_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4:
            return "render_producer_group_2_manager_call_4_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4PageConstruction:
            return "render_producer_group_2_m4_page_construction_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4DirectTraversal:
            return "render_producer_group_2_m4_direct_traversal_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4AlternateTraversal:
            return "render_producer_group_2_m4_alternate_traversal_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4PriorWorkDrain:
            return "render_producer_group_2_m4_prior_work_drain_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4RecordProcessPublish:
            return "render_producer_group_2_m4_record_process_publish_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4DirectRecordProcess:
            return "render_producer_group_2_m4_direct_record_process_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4SelectedLaneProcessTail:
            return "render_producer_group_2_m4_selected_lane_process_tail_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4TailMask3Mode2:
            return "render_producer_group_2_m4_tail_mask_3_mode_2_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4TailMask3Mode3:
            return "render_producer_group_2_m4_tail_mask_3_mode_3_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4TailMask5Mode2:
            return "render_producer_group_2_m4_tail_mask_5_mode_2_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4TailMask5Mode3:
            return "render_producer_group_2_m4_tail_mask_5_mode_3_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4TailMask9Mode2:
            return "render_producer_group_2_m4_tail_mask_9_mode_2_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4TailMask9Mode3:
            return "render_producer_group_2_m4_tail_mask_9_mode_3_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4TailMaskFMode2:
            return "render_producer_group_2_m4_tail_mask_f_mode_2_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4TailMaskFMode3:
            return "render_producer_group_2_m4_tail_mask_f_mode_3_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall4TailUnexpectedInput:
            return "render_producer_group_2_m4_tail_unexpected_input_total";
        case RenderTimingBoundary::kProducerGroup2ManagerCall5:
            return "render_producer_group_2_manager_call_5_total";
        case RenderTimingBoundary::kProducerGroup2OwnedPublishA:
            return "render_producer_group_2_owned_publish_a_total";
        case RenderTimingBoundary::kProducerGroup2OwnedPublishB:
            return "render_producer_group_2_owned_publish_b_total";
        case RenderTimingBoundary::kProducerGroup3:
            return "render_producer_group_3_total";
        case RenderTimingBoundary::kProducerGroup4:
            return "render_producer_group_4_total";
        case RenderTimingBoundary::kProducerGroup5:
            return "render_producer_group_5_total";
        case RenderTimingBoundary::kSubmissionBarrier:
            return "render_submission_barrier_wait";
        default:
            return "unknown_render_timing";
        }
    }

    std::string_view RenderProfiler::counterName(const RenderCounterBoundary boundary) noexcept
    {
        switch (boundary) {
        case RenderCounterBoundary::kManagerCall4TailStackOverflow:
            return "render_m4_tail_tracker_stack_overflow";
        case RenderCounterBoundary::kManagerCall4TailChildDepthUnderflow:
            return "render_m4_tail_tracker_child_depth_underflow";
        case RenderCounterBoundary::kManagerCall4TailMultipleOuterChildren:
            return "render_m4_tail_tracker_multiple_outer_children";
        case RenderCounterBoundary::kManagerCall4TailFrameMismatch:
            return "render_m4_tail_tracker_frame_mismatch";
        case RenderCounterBoundary::kManagerCall4TailTimestampRegression:
            return "render_m4_tail_tracker_timestamp_regression";
        default:
            return "unknown_render_counter";
        }
    }

    void RenderProfiler::publishWindow(const std::chrono::steady_clock::time_point completedAt,
        const std::uint64_t frameCount) noexcept
    {
        static_assert(BOUNDARY_COUNT + COUNTER_COUNT + 1 <= trace::TRACE_BATCH_CAPACITY);

        const auto publicationStart = std::chrono::steady_clock::now();
        const auto scenario = _scenario.snapshot();
        const auto steadyNanoseconds = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(completedAt.time_since_epoch()).count());
        trace::TraceBatch batch{};

        for (std::size_t metricIndex = 0; metricIndex < _metrics.size(); ++metricIndex) {
            const auto boundary = static_cast<RenderTimingBoundary>(metricIndex);
            appendMetric(batch, metricName(boundary), _metrics[metricIndex].snapshotAndReset(), scenario,
                steadyNanoseconds, _reportFirstFrame, frameCount);
        }
        for (std::size_t counterIndex = 0; counterIndex < _counters.size(); ++counterIndex) {
            const auto boundary = static_cast<RenderCounterBoundary>(counterIndex);
            appendCounter(batch, counterName(boundary), std::exchange(_counters[counterIndex], 0), scenario,
                steadyNanoseconds);
        }
        appendMetric(batch, "render_report_publication_overhead", _reportPublicationOverhead.snapshotAndReset(), scenario,
            steadyNanoseconds, _reportFirstFrame, frameCount);
        if (!batch.empty()) {
            (void)_writer.submitBatch(std::move(batch));
        }
        const auto publicationNanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - publicationStart).count();
        if (publicationNanoseconds >= 0) {
            _reportPublicationOverhead.add(static_cast<std::uint64_t>(publicationNanoseconds));
        }

        _reportStart = completedAt;
        _reportFirstFrame = frameCount + 1;
    }

    void RenderProfiler::appendMetric(trace::TraceBatch& batch, const std::string_view name, const MetricSnapshot& snapshot,
        const ScenarioSnapshot& scenario, const std::uint64_t steadyNanoseconds,
        const std::uint64_t frameFirst, const std::uint64_t frameLast) noexcept
    {
        if (snapshot.count == 0) {
            return;
        }

        trace::TraceRecord record{};
        record.kind = trace::RecordKind::kMetric;
        record.steadyNanoseconds = steadyNanoseconds;
        record.scenarioEpoch = scenario.epoch;
        record.scenario = scenario.name;
        record.name.assign(name);
        record.detail.assign("nanoseconds");
        record.frameFirst = frameFirst;
        record.frameLast = frameLast;
        record.count = snapshot.count;
        record.totalNanoseconds = snapshot.totalNanoseconds;
        record.minimumNanoseconds = snapshot.minimumNanoseconds;
        record.maximumNanoseconds = snapshot.maximumNanoseconds;
        (void)batch.tryAppend(record);
    }

    void RenderProfiler::appendCounter(trace::TraceBatch& batch, const std::string_view name, const std::uint64_t count,
        const ScenarioSnapshot& scenario, const std::uint64_t steadyNanoseconds) noexcept
    {
        trace::TraceRecord record{};
        record.kind = trace::RecordKind::kDiagnostic;
        record.steadyNanoseconds = steadyNanoseconds;
        record.scenarioEpoch = scenario.epoch;
        record.scenario = scenario.name;
        record.name.assign(name);
        record.detail.assign("occurrences in render timing window");
        record.count = count;
        (void)batch.tryAppend(record);
    }
}
