#include "profiler/FrameProfiler.h"

#include "trace/TraceWriter.h"

#include <utility>

namespace accelerator::profiler
{
    FrameProfiler::FrameProfiler(trace::TraceWriter& writer, ScenarioState& scenario) noexcept :
        _writer(writer),
        _scenario(scenario)
    {}

    void FrameProfiler::onFrameBoundary(const std::chrono::steady_clock::time_point now) noexcept
    {
        ++_frameCount;
        if (_hasPreviousBoundary) {
            const auto cadence = std::chrono::duration_cast<std::chrono::nanoseconds>(now - _previousBoundary).count();
            if (cadence >= 0) {
                _frameCadence.add(static_cast<std::uint64_t>(cadence));
            }
        } else {
            _hasPreviousBoundary = true;
            _reportStart = now;
            _reportFirstFrame = _frameCount;
        }
        _previousBoundary = now;

        _reportDue = now - _reportStart >= REPORT_INTERVAL;
    }

    void FrameProfiler::completeFrameBoundary(const std::uint64_t hookNanoseconds) noexcept
    {
        _hookOverhead.add(hookNanoseconds);
        if (!_reportDue) {
            return;
        }

        const auto publicationStart = std::chrono::steady_clock::now();
        const auto scenario = _scenario.snapshot();
        const auto steadyNanoseconds = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(_previousBoundary.time_since_epoch()).count());
        trace::TraceBatch batch{};
        appendMetric(batch, "frame_boundary_cadence", _frameCadence.snapshotAndReset(), scenario, steadyNanoseconds, _reportFirstFrame, _frameCount);
        appendMetric(batch, "accelerator_hook_overhead", _hookOverhead.snapshotAndReset(), scenario, steadyNanoseconds, _reportFirstFrame, _frameCount);
        appendMetric(batch, "frame_report_publication_overhead", _reportPublicationOverhead.snapshotAndReset(), scenario, steadyNanoseconds,
            _reportFirstFrame, _frameCount);
        if (!batch.empty()) {
            (void)_writer.submitBatch(std::move(batch));
        }
        const auto publicationNanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - publicationStart).count();
        if (publicationNanoseconds >= 0) {
            _reportPublicationOverhead.add(static_cast<std::uint64_t>(publicationNanoseconds));
        }
        _reportStart = _previousBoundary;
        _reportFirstFrame = _frameCount + 1;
        _reportDue = false;
    }

    void FrameProfiler::resetForScenarioTransition() noexcept
    {
        _frameCadence.reset();
        _hookOverhead.reset();
        _reportPublicationOverhead.reset();
        _hasPreviousBoundary = false;
        _reportDue = false;
        _reportFirstFrame = _frameCount + 1;
    }

    void FrameProfiler::appendMetric(trace::TraceBatch& batch, const std::string_view name, const MetricSnapshot& snapshot, const ScenarioSnapshot& scenario,
        const std::uint64_t steadyNanoseconds, const std::uint64_t frameFirst, const std::uint64_t frameLast) noexcept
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
}
