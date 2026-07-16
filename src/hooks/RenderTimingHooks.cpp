#include "hooks/RenderTimingHooks.h"

#include "profiler/RenderProfiler.h"
#include "runtime/AcceleratorRuntime.h"
#include "runtime/ModuleMemory.h"
#include "runtime/VerifiedAddresses.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>

namespace accelerator::hooks
{
    namespace
    {
        using PrimaryRenderGroup = void (*)(void* owner);
        using PrimarySceneBody = void (*)();
        using RenderProducer = void (*)();
        using SubmissionBarrier = void (*)(void* submissionThread);

        PrimaryRenderGroup s_primaryRenderGroupOriginal{};
        PrimarySceneBody s_primarySceneBodyOriginal{};
        std::array<RenderProducer, 5> s_renderProducerOriginal{};
        SubmissionBarrier s_submissionBarrierOriginal{};
        RenderTimingHookSetStatus s_installStatus{};
        bool s_installAttempted{};

        template <std::size_t SuffixSize, std::size_t TargetPrefixSize>
        CallsiteInspection inspectCallsite(const std::uintptr_t callRva, const std::uintptr_t vanillaTargetRva,
            const std::array<std::uint8_t, SuffixSize>& suffix,
            const std::array<std::uint8_t, TargetPrefixSize>& vanillaTargetPrefix) noexcept
        {
            const auto image = runtime::currentExecutableImage();
            const auto callsite = image.base + callRva;
            const auto vanillaTarget = image.base + vanillaTargetRva;
            constexpr auto callsiteLength = 5 + SuffixSize;
            if (!image.contains(callsite, callsiteLength) || !runtime::isReadableMemory(callsite, callsiteLength)) {
                return {};
            }

            const std::span<const std::uint8_t> callsiteBytes(
                reinterpret_cast<const std::uint8_t*>(callsite), callsiteLength);
            const auto currentTarget = decodeRelativeCallTarget(callsite, callsiteBytes);
            std::span<const std::uint8_t> targetBytes{};
            if (currentTarget == vanillaTarget && image.contains(currentTarget, vanillaTargetPrefix.size()) &&
                runtime::isReadableMemory(currentTarget, vanillaTargetPrefix.size())) {
                targetBytes = { reinterpret_cast<const std::uint8_t*>(currentTarget), vanillaTargetPrefix.size() };
            }

            return inspectRelativeCall(callsite, callsiteBytes, suffix, vanillaTarget, targetBytes,
                vanillaTargetPrefix, runtime::isExecutableAddress(currentTarget));
        }

        RenderTimingBoundaryStatus inspectPrimaryRenderGroup() noexcept
        {
            return {
                RenderTimingHookBoundary::kPrimaryRenderGroup,
                inspectCallsite(verified::PRIMARY_RENDER_GROUP_CALL_RVA,
                    verified::PRIMARY_RENDER_GROUP_VANILLA_TARGET_RVA,
                    verified::PRIMARY_RENDER_GROUP_SUFFIX,
                    verified::PRIMARY_RENDER_GROUP_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectPrimarySceneBody() noexcept
        {
            return {
                RenderTimingHookBoundary::kPrimarySceneBody,
                inspectCallsite(verified::PRIMARY_SCENE_BODY_CALL_RVA,
                    verified::PRIMARY_SCENE_BODY_VANILLA_TARGET_RVA,
                    verified::PRIMARY_SCENE_BODY_SUFFIX,
                    verified::PRIMARY_SCENE_BODY_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup1() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup1,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_1_CALL_RVA,
                    verified::RENDER_PRODUCER_GROUP_1_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_1_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_1_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup2() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup2,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_2_CALL_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_2_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup3() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup3,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_3_CALL_RVA,
                    verified::RENDER_PRODUCER_GROUP_3_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_3_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_3_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup4() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup4,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_4_CALL_RVA,
                    verified::RENDER_PRODUCER_GROUP_4_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_4_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_4_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup5() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup5,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_5_CALL_RVA,
                    verified::RENDER_PRODUCER_GROUP_5_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_5_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_5_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectSubmissionBarrier() noexcept
        {
            return {
                RenderTimingHookBoundary::kSubmissionBarrier,
                inspectCallsite(verified::RENDER_SUBMISSION_BARRIER_CALL_RVA,
                    verified::RENDER_SUBMISSION_BARRIER_VANILLA_TARGET_RVA,
                    verified::RENDER_SUBMISSION_BARRIER_SUFFIX,
                    verified::RENDER_SUBMISSION_BARRIER_VANILLA_TARGET_PREFIX),
                false
            };
        }

        void recordElapsed(const profiler::RenderTimingBoundary boundary,
            const std::chrono::steady_clock::time_point start,
            const std::chrono::steady_clock::time_point end) noexcept
        {
            const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
            if (elapsed >= 0) {
                runtime::getRuntime().recordRenderTiming(boundary,
                    static_cast<std::uint64_t>(elapsed), end);
            }
        }

        void primaryRenderGroupHook(void* const owner) noexcept
        {
            if (!s_primaryRenderGroupOriginal) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            s_primaryRenderGroupOriginal(owner);
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kPrimaryRenderGroup, start, end);
        }

        void primarySceneBodyHook() noexcept
        {
            if (!s_primarySceneBodyOriginal) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            s_primarySceneBodyOriginal();
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kPrimarySceneBody, start, end);
        }

        template <std::size_t Index, profiler::RenderTimingBoundary Boundary>
        void renderProducerHook() noexcept
        {
            static_assert(Index < s_renderProducerOriginal.size());
            const auto predecessor = s_renderProducerOriginal[Index];
            if (!predecessor) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            predecessor();
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(Boundary, start, end);
        }

        void submissionBarrierHook(void* const submissionThread) noexcept
        {
            if (!s_submissionBarrierOriginal) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            s_submissionBarrierOriginal(submissionThread);
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kSubmissionBarrier, start, end);
        }

        template <class Function>
        void installBoundary(RenderTimingBoundaryStatus& status, const std::uintptr_t callRva,
            Function& predecessor, Function hook) noexcept
        {
            if (!status.inspection.accepted()) {
                return;
            }

            const auto image = runtime::currentExecutableImage();
            const auto callsite = image.base + callRva;
            predecessor = reinterpret_cast<Function>(status.inspection.currentTarget);
            try {
                const auto observedPredecessor = F4SE::GetTrampoline().write_call<5>(callsite, hook);
                status.installed = observedPredecessor == status.inspection.currentTarget &&
                                   runtime::isExecutableAddress(observedPredecessor);
                if (status.installed) {
                    predecessor = reinterpret_cast<Function>(observedPredecessor);
                }
            } catch (...) {
                // The validated predecessor is established before the write. If
                // the trampoline wrote before reporting failure, the hook can
                // still forward safely; installation remains visibly failed.
                status.installed = false;
            }
        }
    }

    bool RenderTimingHookSetStatus::accepted() const noexcept
    {
        return std::all_of(boundaries.begin(), boundaries.end(), [](const RenderTimingBoundaryStatus& status) {
            return status.inspection.accepted();
        });
    }

    bool RenderTimingHookSetStatus::installed() const noexcept
    {
        return std::all_of(boundaries.begin(), boundaries.end(), [](const RenderTimingBoundaryStatus& status) {
            return status.installed;
        });
    }

    RenderTimingHookSetStatus inspectRenderTimingHooks() noexcept
    {
        return { {
            inspectPrimaryRenderGroup(),
            inspectPrimarySceneBody(),
            inspectProducerGroup1(),
            inspectProducerGroup2(),
            inspectProducerGroup3(),
            inspectProducerGroup4(),
            inspectProducerGroup5(),
            inspectSubmissionBarrier()
        } };
    }

    RenderTimingHookSetStatus installRenderTimingHooks() noexcept
    {
        if (s_installAttempted) {
            return s_installStatus;
        }
        s_installAttempted = true;
        s_installStatus = inspectRenderTimingHooks();
        if (!s_installStatus.accepted()) {
            return s_installStatus;
        }

        installBoundary<PrimaryRenderGroup>(s_installStatus.boundaries[0], verified::PRIMARY_RENDER_GROUP_CALL_RVA,
            s_primaryRenderGroupOriginal, &primaryRenderGroupHook);
        installBoundary<PrimarySceneBody>(s_installStatus.boundaries[1], verified::PRIMARY_SCENE_BODY_CALL_RVA,
            s_primarySceneBodyOriginal, &primarySceneBodyHook);
        installBoundary<RenderProducer>(s_installStatus.boundaries[2], verified::RENDER_PRODUCER_GROUP_1_CALL_RVA,
            s_renderProducerOriginal[0], &renderProducerHook<0, profiler::RenderTimingBoundary::kProducerGroup1>);
        installBoundary<RenderProducer>(s_installStatus.boundaries[3], verified::RENDER_PRODUCER_GROUP_2_CALL_RVA,
            s_renderProducerOriginal[1], &renderProducerHook<1, profiler::RenderTimingBoundary::kProducerGroup2>);
        installBoundary<RenderProducer>(s_installStatus.boundaries[4], verified::RENDER_PRODUCER_GROUP_3_CALL_RVA,
            s_renderProducerOriginal[2], &renderProducerHook<2, profiler::RenderTimingBoundary::kProducerGroup3>);
        installBoundary<RenderProducer>(s_installStatus.boundaries[5], verified::RENDER_PRODUCER_GROUP_4_CALL_RVA,
            s_renderProducerOriginal[3], &renderProducerHook<3, profiler::RenderTimingBoundary::kProducerGroup4>);
        installBoundary<RenderProducer>(s_installStatus.boundaries[6], verified::RENDER_PRODUCER_GROUP_5_CALL_RVA,
            s_renderProducerOriginal[4], &renderProducerHook<4, profiler::RenderTimingBoundary::kProducerGroup5>);
        installBoundary<SubmissionBarrier>(s_installStatus.boundaries[7], verified::RENDER_SUBMISSION_BARRIER_CALL_RVA,
            s_submissionBarrierOriginal, &submissionBarrierHook);
        return s_installStatus;
    }
}
