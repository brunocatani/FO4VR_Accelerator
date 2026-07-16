#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace accelerator::hooks
{
    enum class CallsiteVerdict : std::uint8_t
    {
        kInvalidBounds,
        kInvalidOpcode,
        kUnexpectedSurroundings,
        kInvalidTarget,
        kVanilla,
        kExistingHook
    };

    struct CallsiteInspection
    {
        CallsiteVerdict verdict{ CallsiteVerdict::kInvalidBounds };
        std::uintptr_t currentTarget{};

        [[nodiscard]] constexpr bool accepted() const noexcept
        {
            return verdict == CallsiteVerdict::kVanilla || verdict == CallsiteVerdict::kExistingHook;
        }
    };

    inline std::uintptr_t decodeRelativeCallTarget(const std::uintptr_t callsiteAddress, const std::span<const std::uint8_t> bytes) noexcept
    {
        if (bytes.size() < 5 || bytes[0] != 0xE8) {
            return 0;
        }

        std::int32_t displacement{};
        std::memcpy(&displacement, bytes.data() + 1, sizeof(displacement));
        return callsiteAddress + 5 + displacement;
    }

    template <std::size_t SuffixSize, std::size_t TargetPrefixSize>
    CallsiteInspection inspectRelativeCall(const std::uintptr_t callsiteAddress, const std::span<const std::uint8_t> callsiteBytes,
        const std::array<std::uint8_t, SuffixSize>& expectedSuffix, const std::uintptr_t vanillaTarget,
        const std::span<const std::uint8_t> currentTargetBytes, const std::array<std::uint8_t, TargetPrefixSize>& expectedVanillaPrefix,
        const bool currentTargetExecutable) noexcept
    {
        if (callsiteBytes.size() < 5 + expectedSuffix.size()) {
            return {};
        }
        if (callsiteBytes[0] != 0xE8) {
            return { CallsiteVerdict::kInvalidOpcode, 0 };
        }
        if (!std::equal(expectedSuffix.begin(), expectedSuffix.end(), callsiteBytes.begin() + 5)) {
            return { CallsiteVerdict::kUnexpectedSurroundings, 0 };
        }

        const auto currentTarget = decodeRelativeCallTarget(callsiteAddress, callsiteBytes);
        if (currentTarget == 0 || !currentTargetExecutable) {
            return { CallsiteVerdict::kInvalidTarget, currentTarget };
        }

        if (currentTarget != vanillaTarget) {
            return { CallsiteVerdict::kExistingHook, currentTarget };
        }

        if (currentTargetBytes.size() < expectedVanillaPrefix.size() ||
            !std::equal(expectedVanillaPrefix.begin(), expectedVanillaPrefix.end(), currentTargetBytes.begin())) {
            return { CallsiteVerdict::kInvalidTarget, currentTarget };
        }

        return { CallsiteVerdict::kVanilla, currentTarget };
    }
}
