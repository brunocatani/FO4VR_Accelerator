#include "runtime/AcceleratorRuntime.h"

#include "d3d/D3D11CapabilityProbe.h"

namespace accelerator::runtime
{
    namespace
    {
        std::uint64_t steadyNanoseconds() noexcept
        {
            return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        }

        void logTraceWriterFailure(const std::string_view operation) noexcept
        {
            try {
                logger::critical("FO4VR Accelerator: trace {} failed; telemetry disabled for this process.", operation);
            } catch (...) {
            }
        }
    }

    AcceleratorRuntime::AcceleratorRuntime() noexcept :
        _frameProfiler(_writer, _scenario),
        _renderProfiler(_writer, _scenario)
    {}

    AcceleratorRuntime::~AcceleratorRuntime()
    {
        stop();
    }

    bool AcceleratorRuntime::start(const std::filesystem::path& tracePath) noexcept
    {
        if (_running) {
            return true;
        }
        if (!_writer.start(tracePath, logTraceWriterFailure)) {
            return false;
        }

        _running = true;
        emitLifecycle("plugin_start", "measurement-only runtime initialized");
        return true;
    }

    void AcceleratorRuntime::stop() noexcept
    {
        if (!_running) {
            return;
        }
        emitLifecycle("plugin_stop", "trace writer draining");
        _running = false;
        _writer.stop();
    }

    void AcceleratorRuntime::onEvent(const RuntimeEvent event) noexcept
    {
        if (!_running) {
            return;
        }

        switch (event) {
        case RuntimeEvent::kGameLoaded:
            transitionScenario("main-menu");
            emitD3D11Capability();
            break;
        case RuntimeEvent::kNewGame:
            transitionNumberedScenario("new-game-");
            break;
        case RuntimeEvent::kPostLoadGame:
            transitionNumberedScenario("loaded-save-");
            break;
        default:
            break;
        }
    }

    void AcceleratorRuntime::onFrameBoundary(const std::chrono::steady_clock::time_point now) noexcept
    {
        if (_running) {
            _frameProfiler.onFrameBoundary(now);
        }
    }

    void AcceleratorRuntime::completeFrameBoundary(const std::uint64_t hookNanoseconds) noexcept
    {
        if (_running) {
            _frameProfiler.completeFrameBoundary(hookNanoseconds);
        }
    }

    void AcceleratorRuntime::recordRenderTiming(const profiler::RenderTimingBoundary boundary,
        const std::uint64_t nanoseconds, const std::chrono::steady_clock::time_point completedAt) noexcept
    {
        if (_running) {
            _renderProfiler.record(boundary, nanoseconds, completedAt, _frameProfiler.frameCount());
        }
    }

    void AcceleratorRuntime::recordRenderCounter(const profiler::RenderCounterBoundary boundary,
        const std::uint64_t count, const std::chrono::steady_clock::time_point completedAt) noexcept
    {
        if (_running) {
            _renderProfiler.recordCounter(boundary, count, completedAt, _frameProfiler.frameCount());
        }
    }

    void AcceleratorRuntime::emitDiagnostic(const std::string_view name, const std::string_view detail, const std::uint64_t value) noexcept
    {
        if (!_running) {
            return;
        }

        const auto scenario = _scenario.snapshot();
        trace::TraceRecord record{};
        record.kind = trace::RecordKind::kDiagnostic;
        record.steadyNanoseconds = steadyNanoseconds();
        record.scenarioEpoch = scenario.epoch;
        record.scenario = scenario.name;
        record.name.assign(name);
        record.detail.assign(detail);
        record.count = value;
        (void)_writer.submit(record);
    }

    void AcceleratorRuntime::transitionScenario(const std::string_view name) noexcept
    {
        const auto scenario = _scenario.set(name);
        _frameProfiler.resetForScenarioTransition();
        _renderProfiler.resetForScenarioTransition();

        trace::TraceRecord record{};
        record.kind = trace::RecordKind::kLifecycle;
        record.steadyNanoseconds = steadyNanoseconds();
        record.scenarioEpoch = scenario.epoch;
        record.scenario = scenario.name;
        record.name.assign("scenario_transition");
        record.detail.assign("frame aggregates reset");
        (void)_writer.submit(record);
    }

    void AcceleratorRuntime::transitionNumberedScenario(const std::string_view prefix) noexcept
    {
        ++_sessionNumber;
        std::array<char, trace::TEXT_CAPACITY> buffer{};
        const auto prefixCount = std::min(prefix.size(), buffer.size() - 1);
        std::copy_n(prefix.data(), prefixCount, buffer.data());
        const auto [end, error] = std::to_chars(buffer.data() + prefixCount, buffer.data() + buffer.size() - 1, _sessionNumber);
        const auto length = error == std::errc{} ? static_cast<std::size_t>(end - buffer.data()) : prefixCount;
        transitionScenario(std::string_view(buffer.data(), length));
    }

    void AcceleratorRuntime::emitLifecycle(const std::string_view name, const std::string_view detail) noexcept
    {
        const auto scenario = _scenario.snapshot();
        trace::TraceRecord record{};
        record.kind = trace::RecordKind::kLifecycle;
        record.steadyNanoseconds = steadyNanoseconds();
        record.scenarioEpoch = scenario.epoch;
        record.scenario = scenario.name;
        record.name.assign(name);
        record.detail.assign(detail);
        (void)_writer.submit(record);
    }

    void AcceleratorRuntime::emitD3D11Capability() noexcept
    {
        const auto capability = d3d::probeD3D11Capability();
        emitDiagnostic("d3d11_capability", capability.detail.view(), capability.available ? 1 : 0);
        if (capability.available) {
            emitDiagnostic("d3d11_feature_level", "D3D_FEATURE_LEVEL numeric value", capability.featureLevel);
            emitDiagnostic("d3d11_context_type", "D3D11_DEVICE_CONTEXT_TYPE numeric value", capability.contextType);
        }
    }

    AcceleratorRuntime& getRuntime() noexcept
    {
        static AcceleratorRuntime runtime;
        return runtime;
    }
}
