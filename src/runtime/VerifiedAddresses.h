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
    inline constexpr std::uintptr_t PRIMARY_RENDER_GROUP_CALL_RVA = 0x0D844BC;
    inline constexpr std::uintptr_t PRIMARY_RENDER_GROUP_VANILLA_TARGET_RVA = 0x0D831F0;
    inline constexpr std::uintptr_t PRIMARY_SCENE_BODY_CALL_RVA = 0x0D87B52;
    inline constexpr std::uintptr_t PRIMARY_SCENE_BODY_VANILLA_TARGET_RVA = 0x284E9E0;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_1_CALL_RVA = 0x284EC5F;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_1_VANILLA_TARGET_RVA = 0x2845320;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_CALL_RVA = 0x284EC64;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_VANILLA_TARGET_RVA = 0x2846D60;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_1_RVA = 0x2847897;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_1_VANILLA_TARGET_RVA = 0x290D5C0;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_2_RVA = 0x28478EB;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_2_VANILLA_TARGET_RVA = 0x290DBD0;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_3_RVA = 0x28478FC;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_3_VANILLA_TARGET_RVA = 0x290F740;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RVA = 0x2847921;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_VANILLA_TARGET_RVA = 0x290D640;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PAGE_CONSTRUCTION_RVA = 0x290D7C7;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PAGE_CONSTRUCTION_VANILLA_TARGET_RVA = 0x06384E0;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_TRAVERSAL_RVA = 0x290D812;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_TRAVERSAL_VANILLA_TARGET_RVA = 0x27E0F60;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_ALTERNATE_TRAVERSAL_RVA = 0x290D966;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_ALTERNATE_TRAVERSAL_VANILLA_TARGET_RVA = 0x27E11C0;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PRIOR_WORK_DRAIN_RVA = 0x290DA3E;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PRIOR_WORK_DRAIN_VANILLA_TARGET_RVA = 0x1D4B6D0;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RECORD_PROCESS_PUBLISH_RVA = 0x290DAD8;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RECORD_PROCESS_PUBLISH_VANILLA_TARGET_RVA = 0x1D4B6F0;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_RECORD_PROCESS_RVA = 0x290DAE7;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_RECORD_PROCESS_VANILLA_TARGET_RVA = 0x1D4C860;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_5_RVA = 0x2847929;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_MANAGER_CALL_5_VANILLA_TARGET_RVA = 0x290D410;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_A_CALL_RVA = 0x2847CE5;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_A_VANILLA_TARGET_RVA = 0x2853CE0;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_B_CALL_RVA = 0x2847DEE;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_B_VANILLA_TARGET_RVA = 0x28BC4B0;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_3_CALL_RVA = 0x284EC73;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_3_VANILLA_TARGET_RVA = 0x284BD00;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_4_CALL_RVA = 0x284EC82;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_4_VANILLA_TARGET_RVA = 0x284D680;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_5_CALL_RVA = 0x284EC87;
    inline constexpr std::uintptr_t RENDER_PRODUCER_GROUP_5_VANILLA_TARGET_RVA = 0x284E060;
    inline constexpr std::uintptr_t RENDER_SUBMISSION_BARRIER_CALL_RVA = 0x284EC8F;
    inline constexpr std::uintptr_t RENDER_SUBMISSION_BARRIER_VANILLA_TARGET_RVA = 0x28BBAC0;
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

    inline constexpr std::array<std::uint8_t, 16> PRIMARY_RENDER_GROUP_SUFFIX{
        0xE8, 0x9A, 0xFF, 0xF7, 0xFF, 0x83, 0x3D, 0xB3,
        0xA3, 0xBA, 0x02, 0x02, 0x74, 0x13, 0x48, 0x8D
    };

    inline constexpr std::array<std::uint8_t, 16> PRIMARY_RENDER_GROUP_VANILLA_TARGET_PREFIX{
        0x48, 0x8B, 0xC4, 0x48, 0x89, 0x48, 0x08, 0x57,
        0x48, 0x81, 0xEC, 0xB0, 0x01, 0x00, 0x00, 0x48
    };

    inline constexpr std::array<std::uint8_t, 16> PRIMARY_SCENE_BODY_SUFFIX{
        0x40, 0x84, 0xFF, 0x74, 0x0D, 0xBA, 0x11, 0x00,
        0x00, 0x00, 0x8D, 0x4A, 0xF0, 0xE8, 0x17, 0x8D
    };

    inline constexpr std::array<std::uint8_t, 16> PRIMARY_SCENE_BODY_VANILLA_TARGET_PREFIX{
        0x48, 0x8B, 0xC4, 0x56, 0x48, 0x83, 0xEC, 0x70,
        0x48, 0x89, 0x58, 0x08, 0xF3, 0x48, 0x0F, 0x2C
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_1_SUFFIX{
        0xE8, 0xF7, 0x80, 0xFF, 0xFF, 0x33, 0xD2, 0x48,
        0x8B, 0xCB, 0xE8, 0xDD, 0xD3, 0x06, 0x00, 0xE8
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_1_VANILLA_TARGET_PREFIX{
        0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
        0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_SUFFIX{
        0x33, 0xD2, 0x48, 0x8B, 0xCB, 0xE8, 0xDD, 0xD3,
        0x06, 0x00, 0xE8, 0x88, 0xD0, 0xFF, 0xFF, 0xB2
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_VANILLA_TARGET_PREFIX{
        0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41,
        0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0xAC
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_1_SUFFIX{
        0x8B, 0x15, 0xA6, 0xB2, 0xD5, 0x03, 0xB9, 0x01,
        0x00, 0x00, 0x00, 0x39, 0x0D, 0x5B, 0x85, 0x0D
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_1_VANILLA_TARGET_PREFIX{
        0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83,
        0xEC, 0x20, 0x33, 0xFF, 0x48, 0x8B, 0xF1, 0x39
    };

    inline constexpr std::array<std::uint8_t, 12> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_2_SUFFIX{
        0x44, 0x38, 0x35, 0x41, 0x41, 0x05, 0x04, 0x74,
        0x08, 0x48, 0x8B, 0xCF
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_2_VANILLA_TARGET_PREFIX{
        0x4C, 0x8B, 0xDC, 0x45, 0x89, 0x43, 0x18, 0x55,
        0x56, 0x41, 0x55, 0x49, 0x8D, 0xAB, 0x38, 0xFB
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_3_SUFFIX{
        0x44, 0x38, 0x35, 0x98, 0x57, 0x0E, 0x01, 0x44,
        0x8B, 0x05, 0xB5, 0xE3, 0x03, 0x04, 0x48, 0x8D
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_3_VANILLA_TARGET_PREFIX{
        0x4C, 0x8B, 0xDC, 0x55, 0x56, 0x41, 0x56, 0x49,
        0x8D, 0x6B, 0xA1, 0x48, 0x81, 0xEC, 0xC0, 0x00
    };

    inline constexpr std::array<std::uint8_t, 3> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_SUFFIX{
        0x48, 0x8B, 0xCF
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_VANILLA_TARGET_PREFIX{
        0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74,
        0x24, 0x18, 0x55, 0x57, 0x41, 0x54, 0x41, 0x56
    };

    inline constexpr std::array<std::uint8_t, 12> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PAGE_CONSTRUCTION_SUFFIX{
        0x48, 0x8B, 0x96, 0xB8, 0x02, 0x00, 0x00, 0x48,
        0x8D, 0x4C, 0x24, 0x30
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PAGE_CONSTRUCTION_VANILLA_TARGET_PREFIX{
        0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
        0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_TRAVERSAL_SUFFIX{
        0x45, 0x85, 0xF6, 0x0F, 0x84, 0x00, 0x01, 0x00,
        0x00, 0x4C, 0x89, 0xAC, 0x24, 0x50, 0x02, 0x00
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_TRAVERSAL_VANILLA_TARGET_PREFIX{
        0x40, 0x55, 0x57, 0x41, 0x56, 0x48, 0x83, 0xEC,
        0x50, 0x4C, 0x8B, 0xF1, 0x48, 0x8D, 0x0D, 0x65
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_ALTERNATE_TRAVERSAL_SUFFIX{
        0x45, 0x85, 0xF6, 0x0F, 0x84, 0x34, 0x02, 0x00,
        0x00, 0x41, 0xF6, 0xC6, 0x01, 0x74, 0x68, 0x44
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_ALTERNATE_TRAVERSAL_VANILLA_TARGET_PREFIX{
        0x40, 0x55, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B,
        0x15, 0x63, 0x79, 0x09, 0x04, 0x8B, 0xE9, 0x48
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PRIOR_WORK_DRAIN_SUFFIX{
        0x45, 0x33, 0xC9, 0x45, 0x33, 0xC0, 0xB2, 0x01,
        0x49, 0x8B, 0xCF, 0x48, 0x89, 0x5C, 0x24, 0x28
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PRIOR_WORK_DRAIN_VANILLA_TARGET_PREFIX{
        0x48, 0x8B, 0x0D, 0x79, 0x54, 0x3A, 0x04, 0x48,
        0x83, 0xC1, 0x40, 0xE9, 0xA0, 0x47, 0xE8, 0xFF
    };

    // Stop at the route-ending JMP. The following bytes belong to the
    // separately chainable direct-record-processing route.
    inline constexpr std::array<std::uint8_t, 5> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RECORD_PROCESS_PUBLISH_SUFFIX{
        0xE9, 0xC6, 0x00, 0x00, 0x00
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RECORD_PROCESS_PUBLISH_VANILLA_TARGET_PREFIX{
        0x48, 0x8B, 0x0D, 0x59, 0x54, 0x3A, 0x04, 0xE9,
        0x84, 0x7F, 0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC
    };

    inline constexpr std::array<std::uint8_t, 14> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_RECORD_PROCESS_SUFFIX{
        0x41, 0xC6, 0x87, 0x78, 0x01, 0x00, 0x00, 0x01,
        0x39, 0x9E, 0x90, 0x01, 0x00, 0x00
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_RECORD_PROCESS_VANILLA_TARGET_PREFIX{
        0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74,
        0x24, 0x18, 0x55, 0x57, 0x41, 0x55, 0x41, 0x56
    };

    inline constexpr std::array<std::uint8_t, 11> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_5_SUFFIX{
        0x48, 0x8D, 0x55, 0xB8, 0x49, 0x8B, 0xCF, 0x48,
        0x89, 0x7D, 0xB8
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_5_VANILLA_TARGET_PREFIX{
        0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83,
        0xEC, 0x20, 0x33, 0xFF, 0x48, 0x8B, 0xF1, 0x39
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_A_SUFFIX{
        0x45, 0x33, 0xF6, 0xE9, 0x0E, 0x01, 0x00, 0x00,
        0x48, 0x8B, 0x44, 0x24, 0x58, 0xF3, 0x0F, 0x10
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_A_VANILLA_TARGET_PREFIX{
        0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
        0xEC, 0x20, 0x48, 0x8D, 0x59, 0x50, 0x48, 0x8B
    };

    inline constexpr std::array<std::uint8_t, 8> RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_B_SUFFIX{
        0x48, 0x8D, 0x54, 0x24, 0x41, 0x49, 0x8B, 0xCF
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_B_VANILLA_TARGET_PREFIX{
        0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
        0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_3_SUFFIX{
        0xB2, 0x01, 0x48, 0x8B, 0xCB, 0xE8, 0xCE, 0xD3,
        0x06, 0x00, 0xE8, 0xF9, 0xE9, 0xFF, 0xFF, 0xE8
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_3_VANILLA_TARGET_PREFIX{
        0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41,
        0x55, 0x41, 0x56, 0x48, 0x8D, 0xAC, 0x24, 0xD0
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_4_SUFFIX{
        0xE8, 0xD4, 0xF3, 0xFF, 0xFF, 0x48, 0x8B, 0xCB,
        0xE8, 0x2C, 0xCE, 0x06, 0x00, 0x48, 0x39, 0x2D
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_4_VANILLA_TARGET_PREFIX{
        0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C,
        0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_5_SUFFIX{
        0x48, 0x8B, 0xCB, 0xE8, 0x2C, 0xCE, 0x06, 0x00,
        0x48, 0x39, 0x2D, 0x6D, 0x7F, 0x03, 0x04, 0x48
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_PRODUCER_GROUP_5_VANILLA_TARGET_PREFIX{
        0x40, 0x57, 0x48, 0x81, 0xEC, 0x10, 0x04, 0x00,
        0x00, 0x4C, 0x8B, 0x05, 0x68, 0x7D, 0x03, 0x04
    };

    inline constexpr std::array<std::uint8_t, 16> RENDER_SUBMISSION_BARRIER_SUFFIX{
        0x48, 0x39, 0x2D, 0x6D, 0x7F, 0x03, 0x04, 0x48,
        0x8B, 0x9C, 0x24, 0x80, 0x00, 0x00, 0x00, 0x74
    };

    inline constexpr std::array<std::uint8_t, 9> RENDER_SUBMISSION_BARRIER_VANILLA_TARGET_PREFIX{
        0x48, 0x83, 0xC1, 0x50, 0xE9, 0x37, 0xE1, 0x00, 0x00
    };
}
