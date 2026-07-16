#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace accelerator::verified
{
    // Fallout4VR.exe 1.2.72.0, MD5 3FF7FF339409CCC335E62811196A1570.
    // Re-verified from raw disassembly and disk bytes on 2026-07-16.
    inline constexpr std::uintptr_t FRAME_BOUNDARY_CALL_RVA = 0x0D8405E;
    inline constexpr std::uintptr_t FRAME_BOUNDARY_VANILLA_TARGET_RVA = 0x0D3C820;
    inline constexpr std::uintptr_t D3D11_DEVICE_GLOBAL_RVA = 0x60F3CF0;
    inline constexpr std::uintptr_t D3D11_IMMEDIATE_CONTEXT_GLOBAL_RVA = 0x60F3D08;

    inline constexpr std::array<std::uint8_t, 19> FRAME_BOUNDARY_SUFFIX{
        0x48, 0x8B, 0x0D, 0xA6, 0xE2, 0xBA, 0x04, 0xE8, 0xE1, 0x02,
        0x41, 0xFF, 0x48, 0x8B, 0x0D, 0x72, 0x1C, 0xD5, 0x04
    };

    inline constexpr std::array<std::uint8_t, 16> FRAME_BOUNDARY_VANILLA_TARGET_PREFIX{
        0x0F, 0x0D, 0x89, 0xCC, 0x07, 0x00, 0x00, 0x8B,
        0x81, 0xCC, 0x07, 0x00, 0x00, 0x0F, 0x1F, 0x00
    };
}
