#pragma once

#include "trace/TraceRecord.h"

#include <cstdint>

namespace accelerator::d3d
{
    struct CapabilityResult
    {
        bool available{};
        std::uint32_t featureLevel{};
        std::uint32_t contextType{};
        trace::FixedText detail{};
    };

    [[nodiscard]] CapabilityResult probeD3D11Capability() noexcept;
}
