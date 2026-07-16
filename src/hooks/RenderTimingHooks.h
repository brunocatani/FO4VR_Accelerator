#pragma once

#include "hooks/HookValidation.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace accelerator::hooks
{
    enum class RenderTimingHookBoundary : std::uint8_t
    {
        kPrimaryRenderGroup,
        kPrimarySceneBody,
        kProducerGroup1,
        kProducerGroup2,
        kProducerGroup2ManagerCall1,
        kProducerGroup2ManagerCall2,
        kProducerGroup2ManagerCall3,
        kProducerGroup2ManagerCall4,
        kProducerGroup2ManagerCall4PageConstruction,
        kProducerGroup2ManagerCall4DirectTraversal,
        kProducerGroup2ManagerCall4AlternateTraversal,
        kProducerGroup2ManagerCall4PriorWorkDrain,
        kProducerGroup2ManagerCall4RecordProcessPublish,
        kProducerGroup2ManagerCall4DirectRecordProcess,
        kProducerGroup2ManagerCall5,
        kProducerGroup2OwnedPublishA,
        kProducerGroup2OwnedPublishB,
        kProducerGroup3,
        kProducerGroup4,
        kProducerGroup5,
        kSubmissionBarrier,
        kCount
    };

    struct RenderTimingBoundaryStatus
    {
        RenderTimingHookBoundary boundary{};
        CallsiteInspection inspection{};
        bool installed{};
    };

    struct RenderTimingHookSetStatus
    {
        static constexpr auto BOUNDARY_COUNT = static_cast<std::size_t>(RenderTimingHookBoundary::kCount);
        std::array<RenderTimingBoundaryStatus, BOUNDARY_COUNT> boundaries{};

        [[nodiscard]] bool accepted() const noexcept;
        [[nodiscard]] bool installed() const noexcept;
    };

    [[nodiscard]] RenderTimingHookSetStatus inspectRenderTimingHooks() noexcept;
    [[nodiscard]] RenderTimingHookSetStatus installRenderTimingHooks() noexcept;
}
