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
        using ProducerGroup2ManagerCall1 = void (*)(void* context);
        using ProducerGroup2ManagerCall2 = std::uint8_t (*)(void* context, void* source, std::uint32_t selectionMask);
        using ProducerGroup2ManagerCall3 = void (*)(void* context);
        using ProducerGroup2ManagerCall4 = void (*)(void* context, void* source, std::uint32_t selectionMask, std::uint8_t mode);
        using ProducerGroup2ManagerCall5 = void (*)(void* context);
        using ProducerGroup2OwnedPublishA = void (*)(void* owner, const void* snapshot);
        using ProducerGroup2OwnedPublishB = void (*)(void* owner, void* associatedObject, void* mutableSource, std::uint8_t flag);
        using SubmissionBarrier = void (*)(void* submissionThread);

        PrimaryRenderGroup s_primaryRenderGroupOriginal{};
        PrimarySceneBody s_primarySceneBodyOriginal{};
        std::array<RenderProducer, 5> s_renderProducerOriginal{};
        ProducerGroup2ManagerCall1 s_producerGroup2ManagerCall1Original{};
        ProducerGroup2ManagerCall2 s_producerGroup2ManagerCall2Original{};
        ProducerGroup2ManagerCall3 s_producerGroup2ManagerCall3Original{};
        ProducerGroup2ManagerCall4 s_producerGroup2ManagerCall4Original{};
        ProducerGroup2ManagerCall5 s_producerGroup2ManagerCall5Original{};
        ProducerGroup2OwnedPublishA s_producerGroup2OwnedPublishAOriginal{};
        ProducerGroup2OwnedPublishB s_producerGroup2OwnedPublishBOriginal{};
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

        RenderTimingBoundaryStatus inspectProducerGroup2ManagerCall1() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup2ManagerCall1,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_1_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_1_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_1_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_1_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup2ManagerCall2() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup2ManagerCall2,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_2_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_2_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_2_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_2_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup2ManagerCall3() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup2ManagerCall3,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_3_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_3_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_3_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_3_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup2ManagerCall4() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup2ManagerCall4,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup2ManagerCall5() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup2ManagerCall5,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_5_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_5_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_5_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_5_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup2OwnedPublishA() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup2OwnedPublishA,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_A_CALL_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_A_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_A_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_A_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup2OwnedPublishB() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup2OwnedPublishB,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_B_CALL_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_B_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_B_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_B_VANILLA_TARGET_PREFIX),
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

        void producerGroup2ManagerCall1Hook(void* const context) noexcept
        {
            if (!s_producerGroup2ManagerCall1Original) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            s_producerGroup2ManagerCall1Original(context);
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2ManagerCall1, start, end);
        }

        std::uint8_t producerGroup2ManagerCall2Hook(
            void* const context, void* const source, const std::uint32_t selectionMask) noexcept
        {
            if (!s_producerGroup2ManagerCall2Original) {
                return 0;
            }
            const auto start = std::chrono::steady_clock::now();
            const auto result = s_producerGroup2ManagerCall2Original(context, source, selectionMask);
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2ManagerCall2, start, end);
            return result;
        }

        void producerGroup2ManagerCall3Hook(void* const context) noexcept
        {
            if (!s_producerGroup2ManagerCall3Original) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            s_producerGroup2ManagerCall3Original(context);
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2ManagerCall3, start, end);
        }

        void producerGroup2ManagerCall4Hook(void* const context, void* const source,
            const std::uint32_t selectionMask, const std::uint8_t mode) noexcept
        {
            if (!s_producerGroup2ManagerCall4Original) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            s_producerGroup2ManagerCall4Original(context, source, selectionMask, mode);
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2ManagerCall4, start, end);
        }

        void producerGroup2ManagerCall5Hook(void* const context) noexcept
        {
            if (!s_producerGroup2ManagerCall5Original) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            s_producerGroup2ManagerCall5Original(context);
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2ManagerCall5, start, end);
        }

        void producerGroup2OwnedPublishAHook(void* const owner, const void* const snapshot) noexcept
        {
            if (!s_producerGroup2OwnedPublishAOriginal) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            s_producerGroup2OwnedPublishAOriginal(owner, snapshot);
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2OwnedPublishA, start, end);
        }

        void producerGroup2OwnedPublishBHook(void* const owner, void* const associatedObject,
            void* const mutableSource, const std::uint8_t flag) noexcept
        {
            if (!s_producerGroup2OwnedPublishBOriginal) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            s_producerGroup2OwnedPublishBOriginal(owner, associatedObject, mutableSource, flag);
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2OwnedPublishB, start, end);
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
            inspectProducerGroup2ManagerCall1(),
            inspectProducerGroup2ManagerCall2(),
            inspectProducerGroup2ManagerCall3(),
            inspectProducerGroup2ManagerCall4(),
            inspectProducerGroup2ManagerCall5(),
            inspectProducerGroup2OwnedPublishA(),
            inspectProducerGroup2OwnedPublishB(),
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
        installBoundary<ProducerGroup2ManagerCall1>(s_installStatus.boundaries[4],
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_1_RVA,
            s_producerGroup2ManagerCall1Original, &producerGroup2ManagerCall1Hook);
        installBoundary<ProducerGroup2ManagerCall2>(s_installStatus.boundaries[5],
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_2_RVA,
            s_producerGroup2ManagerCall2Original, &producerGroup2ManagerCall2Hook);
        installBoundary<ProducerGroup2ManagerCall3>(s_installStatus.boundaries[6],
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_3_RVA,
            s_producerGroup2ManagerCall3Original, &producerGroup2ManagerCall3Hook);
        installBoundary<ProducerGroup2ManagerCall4>(s_installStatus.boundaries[7],
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RVA,
            s_producerGroup2ManagerCall4Original, &producerGroup2ManagerCall4Hook);
        installBoundary<ProducerGroup2ManagerCall5>(s_installStatus.boundaries[8],
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_5_RVA,
            s_producerGroup2ManagerCall5Original, &producerGroup2ManagerCall5Hook);
        installBoundary<ProducerGroup2OwnedPublishA>(s_installStatus.boundaries[9],
            verified::RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_A_CALL_RVA,
            s_producerGroup2OwnedPublishAOriginal, &producerGroup2OwnedPublishAHook);
        installBoundary<ProducerGroup2OwnedPublishB>(s_installStatus.boundaries[10],
            verified::RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_B_CALL_RVA,
            s_producerGroup2OwnedPublishBOriginal, &producerGroup2OwnedPublishBHook);
        installBoundary<RenderProducer>(s_installStatus.boundaries[11], verified::RENDER_PRODUCER_GROUP_3_CALL_RVA,
            s_renderProducerOriginal[2], &renderProducerHook<2, profiler::RenderTimingBoundary::kProducerGroup3>);
        installBoundary<RenderProducer>(s_installStatus.boundaries[12], verified::RENDER_PRODUCER_GROUP_4_CALL_RVA,
            s_renderProducerOriginal[3], &renderProducerHook<3, profiler::RenderTimingBoundary::kProducerGroup4>);
        installBoundary<RenderProducer>(s_installStatus.boundaries[13], verified::RENDER_PRODUCER_GROUP_5_CALL_RVA,
            s_renderProducerOriginal[4], &renderProducerHook<4, profiler::RenderTimingBoundary::kProducerGroup5>);
        installBoundary<SubmissionBarrier>(s_installStatus.boundaries[14], verified::RENDER_SUBMISSION_BARRIER_CALL_RVA,
            s_submissionBarrierOriginal, &submissionBarrierHook);
        return s_installStatus;
    }
}
