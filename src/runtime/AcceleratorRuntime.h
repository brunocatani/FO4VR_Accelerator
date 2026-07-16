#pragma once

#include "profiler/FrameProfiler.h"
#include "profiler/RenderProfiler.h"
#include "profiler/ScenarioState.h"
#include "trace/TraceWriter.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string_view>

namespace accelerator::runtime
{
    enum class RuntimeEvent : std::uint8_t
    {
        kGameLoaded,
        kNewGame,
        kPostLoadGame
    };

    class AcceleratorRuntime
    {
    public:
        AcceleratorRuntime() noexcept;
        ~AcceleratorRuntime();

        AcceleratorRuntime(const AcceleratorRuntime&) = delete;
        AcceleratorRuntime& operator=(const AcceleratorRuntime&) = delete;

        [[nodiscard]] bool start(const std::filesystem::path& tracePath) noexcept;
        void stop() noexcept;
        void onEvent(RuntimeEvent event) noexcept;
        void onFrameBoundary(std::chrono::steady_clock::time_point now) noexcept;
        void completeFrameBoundary(std::uint64_t hookNanoseconds) noexcept;
        void recordRenderTiming(profiler::RenderTimingBoundary boundary, std::uint64_t nanoseconds,
            std::chrono::steady_clock::time_point completedAt) noexcept;
        void recordRenderCounter(profiler::RenderCounterBoundary boundary, std::uint64_t count,
            std::chrono::steady_clock::time_point completedAt) noexcept;
        void emitDiagnostic(std::string_view name, std::string_view detail, std::uint64_t value = 0) noexcept;

        [[nodiscard]] bool running() const noexcept { return _running; }

    private:
        void transitionScenario(std::string_view name) noexcept;
        void transitionNumberedScenario(std::string_view prefix) noexcept;
        void emitLifecycle(std::string_view name, std::string_view detail) noexcept;
        void emitD3D11Capability() noexcept;

        trace::TraceWriter _writer;
        profiler::ScenarioState _scenario;
        profiler::FrameProfiler _frameProfiler;
        profiler::RenderProfiler _renderProfiler;
        std::uint64_t _sessionNumber{};
        bool _running{};
    };

    [[nodiscard]] AcceleratorRuntime& getRuntime() noexcept;
}
