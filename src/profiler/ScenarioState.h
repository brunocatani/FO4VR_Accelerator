#pragma once

#include "trace/TraceRecord.h"

#include <array>
#include <atomic>
#include <cstdint>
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
        ScenarioState() noexcept;

        [[nodiscard]] ScenarioSnapshot set(std::string_view name) noexcept;
        [[nodiscard]] ScenarioSnapshot snapshot() const noexcept;

    private:
        static constexpr std::size_t SNAPSHOT_ATTEMPTS = 8;

        // F4SE lifecycle messages serialize writes. Readers use a bounded
        // sequence check over atomic bytes, so render-report publication never
        // enters an OS mutex or waits for a lifecycle callback.
        std::atomic<std::uint64_t> _version{};
        std::atomic<std::uint64_t> _epoch{};
        std::array<std::atomic<char>, trace::TEXT_CAPACITY> _name{};
    };

    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    static_assert(std::atomic<char>::is_always_lock_free);
}
