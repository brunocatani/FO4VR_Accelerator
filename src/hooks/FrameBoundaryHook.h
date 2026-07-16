#pragma once

#include "hooks/HookValidation.h"

#include <cstdint>

namespace accelerator::hooks
{
    struct FrameHookStatus
    {
        CallsiteInspection inspection{};
        bool installed{};
    };

    [[nodiscard]] FrameHookStatus inspectFrameBoundaryHook() noexcept;
    [[nodiscard]] FrameHookStatus installFrameBoundaryHook() noexcept;
}
