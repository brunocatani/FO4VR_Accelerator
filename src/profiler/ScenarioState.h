#pragma once

#include "trace/TraceRecord.h"

#include <cstdint>
#include <mutex>
#include <string_view>

namespace accelerator::profiler
{
    struct ScenarioSnapshot
    {
        std::uint64_t epoch{};
        trace::FixedText name{};
    };

    class ScenarioState
    {
    public:
        ScenarioState();

        [[nodiscard]] ScenarioSnapshot set(std::string_view name);
        [[nodiscard]] ScenarioSnapshot snapshot() const;

    private:
        mutable std::mutex _mutex;
        ScenarioSnapshot _current{};
    };
}
