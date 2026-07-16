#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string_view>
#include <type_traits>

namespace accelerator::trace
{
    enum class RecordKind : std::uint8_t
    {
        kLifecycle,
        kMetric,
        kDiagnostic
    };

    inline constexpr std::size_t TEXT_CAPACITY = 64;

    struct FixedText
    {
        std::array<char, TEXT_CAPACITY> bytes{};

        void assign(const std::string_view value) noexcept
        {
            bytes.fill('\0');
            const auto count = std::min(value.size(), bytes.size() - 1);
            std::copy_n(value.data(), count, bytes.data());
        }

        [[nodiscard]] std::string_view view() const noexcept
        {
            const auto end = std::find(bytes.begin(), bytes.end(), '\0');
            return { bytes.data(), static_cast<std::size_t>(std::distance(bytes.begin(), end)) };
        }
    };

    struct TraceRecord
    {
        RecordKind kind{ RecordKind::kLifecycle };
        std::uint64_t runId{};
        std::uint64_t sequence{};
        std::uint64_t steadyNanoseconds{};
        std::uint64_t scenarioEpoch{};
        std::uint64_t frameFirst{};
        std::uint64_t frameLast{};
        std::uint64_t count{};
        std::uint64_t totalNanoseconds{};
        std::uint64_t minimumNanoseconds{};
        std::uint64_t maximumNanoseconds{};
        FixedText scenario{};
        FixedText name{};
        FixedText detail{};
    };

    static_assert(std::is_trivially_copyable_v<TraceRecord>);

    // One render report currently contains at most 31 timing records and five
    // health diagnostics. Publishing them as one fixed batch keeps the render
    // role to a single bounded queue operation instead of one operation and
    // wake notification per record.
    inline constexpr std::size_t TRACE_BATCH_CAPACITY = 40;

    struct TraceBatch
    {
        std::array<TraceRecord, TRACE_BATCH_CAPACITY> records{};
        std::uint32_t count{};

        [[nodiscard]] bool tryAppend(const TraceRecord& record) noexcept
        {
            if (count >= records.size()) {
                return false;
            }
            records[count++] = record;
            return true;
        }

        [[nodiscard]] bool empty() const noexcept { return count == 0; }
    };

    static_assert(std::is_trivially_copyable_v<TraceBatch>);
}
