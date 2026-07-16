#include "hooks/RenderTimingHooks.h"

#include "hooks/Manager4TailTracker.h"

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
        using ProducerGroup2ManagerCall4PageConstruction = void (*)(void* record, void* source);
        using ProducerGroup2ManagerCall4DirectTraversal = void (*)(void* record);
        using ProducerGroup2ManagerCall4AlternateTraversal = void (*)(std::uint32_t selectionMask);
        using ProducerGroup2ManagerCall4PriorWorkDrain = void (*)();
        using ProducerGroup2ManagerCall4RecordProcessPublish = void (*)();
        using ProducerGroup2ManagerCall4DirectRecordProcess = void (*)(void* record, std::uint8_t enabled);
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
        ProducerGroup2ManagerCall4PageConstruction s_producerGroup2ManagerCall4PageConstructionOriginal{};
        ProducerGroup2ManagerCall4DirectTraversal s_producerGroup2ManagerCall4DirectTraversalOriginal{};
        ProducerGroup2ManagerCall4AlternateTraversal s_producerGroup2ManagerCall4AlternateTraversalOriginal{};
        ProducerGroup2ManagerCall4PriorWorkDrain s_producerGroup2ManagerCall4PriorWorkDrainOriginal{};
        ProducerGroup2ManagerCall4RecordProcessPublish s_producerGroup2ManagerCall4RecordProcessPublishOriginal{};
        ProducerGroup2ManagerCall4DirectRecordProcess s_producerGroup2ManagerCall4DirectRecordProcessOriginal{};
        ProducerGroup2ManagerCall5 s_producerGroup2ManagerCall5Original{};
        ProducerGroup2OwnedPublishA s_producerGroup2OwnedPublishAOriginal{};
        ProducerGroup2OwnedPublishB s_producerGroup2OwnedPublishBOriginal{};
        SubmissionBarrier s_submissionBarrierOriginal{};
        RenderTimingHookSetStatus s_installStatus{};
        bool s_installAttempted{};
        thread_local Manager4TailTracker s_manager4TailTracker{};

        [[nodiscard]] constexpr std::size_t boundaryIndex(const RenderTimingHookBoundary boundary) noexcept
        {
            return static_cast<std::size_t>(boundary);
        }

        [[nodiscard]] RenderTimingBoundaryStatus& statusFor(
            RenderTimingHookSetStatus& status, const RenderTimingHookBoundary boundary) noexcept
        {
            return status.boundaries[boundaryIndex(boundary)];
        }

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

        RenderTimingBoundaryStatus inspectProducerGroup2ManagerCall4PageConstruction() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup2ManagerCall4PageConstruction,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PAGE_CONSTRUCTION_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PAGE_CONSTRUCTION_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PAGE_CONSTRUCTION_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PAGE_CONSTRUCTION_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup2ManagerCall4DirectTraversal() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup2ManagerCall4DirectTraversal,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_TRAVERSAL_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_TRAVERSAL_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_TRAVERSAL_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_TRAVERSAL_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup2ManagerCall4AlternateTraversal() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup2ManagerCall4AlternateTraversal,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_ALTERNATE_TRAVERSAL_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_ALTERNATE_TRAVERSAL_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_ALTERNATE_TRAVERSAL_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_ALTERNATE_TRAVERSAL_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup2ManagerCall4PriorWorkDrain() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup2ManagerCall4PriorWorkDrain,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PRIOR_WORK_DRAIN_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PRIOR_WORK_DRAIN_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PRIOR_WORK_DRAIN_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PRIOR_WORK_DRAIN_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup2ManagerCall4RecordProcessPublish() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup2ManagerCall4RecordProcessPublish,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RECORD_PROCESS_PUBLISH_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RECORD_PROCESS_PUBLISH_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RECORD_PROCESS_PUBLISH_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RECORD_PROCESS_PUBLISH_VANILLA_TARGET_PREFIX),
                false
            };
        }

        RenderTimingBoundaryStatus inspectProducerGroup2ManagerCall4DirectRecordProcess() noexcept
        {
            return {
                RenderTimingHookBoundary::kProducerGroup2ManagerCall4DirectRecordProcess,
                inspectCallsite(verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_RECORD_PROCESS_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_RECORD_PROCESS_VANILLA_TARGET_RVA,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_RECORD_PROCESS_SUFFIX,
                    verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_RECORD_PROCESS_VANILLA_TARGET_PREFIX),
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

        void recordCounter(const profiler::RenderCounterBoundary boundary,
            const std::chrono::steady_clock::time_point completedAt) noexcept
        {
            runtime::getRuntime().recordRenderCounter(boundary, 1, completedAt);
        }

        [[nodiscard]] profiler::RenderTimingBoundary manager4TailClassBoundary(
            const std::uint32_t selectionMask, const std::uint8_t mode) noexcept
        {
            using Boundary = profiler::RenderTimingBoundary;
            switch (classifyManager4TailInput(selectionMask, mode)) {
            case Manager4TailInputClass::kMask3Mode2:
                return Boundary::kProducerGroup2ManagerCall4TailMask3Mode2;
            case Manager4TailInputClass::kMask3Mode3:
                return Boundary::kProducerGroup2ManagerCall4TailMask3Mode3;
            case Manager4TailInputClass::kMask5Mode2:
                return Boundary::kProducerGroup2ManagerCall4TailMask5Mode2;
            case Manager4TailInputClass::kMask5Mode3:
                return Boundary::kProducerGroup2ManagerCall4TailMask5Mode3;
            case Manager4TailInputClass::kMask9Mode2:
                return Boundary::kProducerGroup2ManagerCall4TailMask9Mode2;
            case Manager4TailInputClass::kMask9Mode3:
                return Boundary::kProducerGroup2ManagerCall4TailMask9Mode3;
            case Manager4TailInputClass::kMaskFMode2:
                return Boundary::kProducerGroup2ManagerCall4TailMaskFMode2;
            case Manager4TailInputClass::kMaskFMode3:
                return Boundary::kProducerGroup2ManagerCall4TailMaskFMode3;
            case Manager4TailInputClass::kUnexpected:
            default:
                return Boundary::kProducerGroup2ManagerCall4TailUnexpectedInput;
            }
        }

        void recordManager4Tail(const Manager4TailTracker::ParentCompletion& completion,
            const std::chrono::steady_clock::time_point parentEnd) noexcept
        {
            using Outcome = Manager4TailTracker::ParentCompletionOutcome;
            using Counter = profiler::RenderCounterBoundary;
            switch (completion.outcome) {
            case Outcome::kSample:
                recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2ManagerCall4SelectedLaneProcessTail,
                    completion.tailStart, parentEnd);
                recordElapsed(manager4TailClassBoundary(completion.selectionMask, completion.mode),
                    completion.tailStart, parentEnd);
                break;
            case Outcome::kFrameMismatch:
                recordCounter(Counter::kManagerCall4TailFrameMismatch, parentEnd);
                break;
            case Outcome::kTimestampRegression:
                recordCounter(Counter::kManagerCall4TailTimestampRegression, parentEnd);
                break;
            case Outcome::kNoChild:
            case Outcome::kOverflowSuppressed:
            case Outcome::kInvalidMultipleChildren:
            default:
                break;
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
            const auto tracking = s_manager4TailTracker.beginParent(selectionMask, mode);
            const auto start = std::chrono::steady_clock::now();
            if (tracking == Manager4TailTracker::ParentBeginResult::kStackOverflow) {
                recordCounter(profiler::RenderCounterBoundary::kManagerCall4TailStackOverflow, start);
            }
            s_producerGroup2ManagerCall4Original(context, source, selectionMask, mode);
            const auto end = std::chrono::steady_clock::now();
            recordManager4Tail(s_manager4TailTracker.completeParent(end), end);
            recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2ManagerCall4, start, end);
        }

        // These exact callsites are mutually exclusive route witnesses inside
        // manager call 4. Their metric counts classify the active route without
        // retaining engine pointers or mutable global/thread-local route state.
        void producerGroup2ManagerCall4PageConstructionHook(void* const record, void* const source) noexcept
        {
            if (!s_producerGroup2ManagerCall4PageConstructionOriginal) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            s_producerGroup2ManagerCall4PageConstructionOriginal(record, source);
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2ManagerCall4PageConstruction, start, end);
        }

        void producerGroup2ManagerCall4DirectTraversalHook(void* const record) noexcept
        {
            if (!s_producerGroup2ManagerCall4DirectTraversalOriginal) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            s_producerGroup2ManagerCall4DirectTraversalOriginal(record);
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2ManagerCall4DirectTraversal, start, end);
        }

        void producerGroup2ManagerCall4AlternateTraversalHook(const std::uint32_t selectionMask) noexcept
        {
            if (!s_producerGroup2ManagerCall4AlternateTraversalOriginal) {
                return;
            }
            s_manager4TailTracker.beginChild();
            const auto start = std::chrono::steady_clock::now();
            s_producerGroup2ManagerCall4AlternateTraversalOriginal(selectionMask);
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2ManagerCall4AlternateTraversal, start, end);
            const auto tailStart = std::chrono::steady_clock::now();
            using ChildResult = Manager4TailTracker::ChildCompletionResult;
            const auto completion = s_manager4TailTracker.completeChild(tailStart);
            if (completion == ChildResult::kMultipleOuterChildren) {
                recordCounter(profiler::RenderCounterBoundary::kManagerCall4TailMultipleOuterChildren, tailStart);
            } else if (completion == ChildResult::kDepthUnderflow) {
                recordCounter(profiler::RenderCounterBoundary::kManagerCall4TailChildDepthUnderflow, tailStart);
            }
        }

        void producerGroup2ManagerCall4PriorWorkDrainHook() noexcept
        {
            if (!s_producerGroup2ManagerCall4PriorWorkDrainOriginal) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            s_producerGroup2ManagerCall4PriorWorkDrainOriginal();
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2ManagerCall4PriorWorkDrain, start, end);
        }

        void producerGroup2ManagerCall4RecordProcessPublishHook() noexcept
        {
            if (!s_producerGroup2ManagerCall4RecordProcessPublishOriginal) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            s_producerGroup2ManagerCall4RecordProcessPublishOriginal();
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2ManagerCall4RecordProcessPublish, start, end);
        }

        void producerGroup2ManagerCall4DirectRecordProcessHook(
            void* const record, const std::uint8_t enabled) noexcept
        {
            if (!s_producerGroup2ManagerCall4DirectRecordProcessOriginal) {
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            s_producerGroup2ManagerCall4DirectRecordProcessOriginal(record, enabled);
            const auto end = std::chrono::steady_clock::now();
            recordElapsed(profiler::RenderTimingBoundary::kProducerGroup2ManagerCall4DirectRecordProcess, start, end);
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
            inspectProducerGroup2ManagerCall4PageConstruction(),
            inspectProducerGroup2ManagerCall4DirectTraversal(),
            inspectProducerGroup2ManagerCall4AlternateTraversal(),
            inspectProducerGroup2ManagerCall4PriorWorkDrain(),
            inspectProducerGroup2ManagerCall4RecordProcessPublish(),
            inspectProducerGroup2ManagerCall4DirectRecordProcess(),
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

        installBoundary<PrimaryRenderGroup>(statusFor(s_installStatus, RenderTimingHookBoundary::kPrimaryRenderGroup),
            verified::PRIMARY_RENDER_GROUP_CALL_RVA, s_primaryRenderGroupOriginal, &primaryRenderGroupHook);
        installBoundary<PrimarySceneBody>(statusFor(s_installStatus, RenderTimingHookBoundary::kPrimarySceneBody),
            verified::PRIMARY_SCENE_BODY_CALL_RVA, s_primarySceneBodyOriginal, &primarySceneBodyHook);
        installBoundary<RenderProducer>(statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup1),
            verified::RENDER_PRODUCER_GROUP_1_CALL_RVA, s_renderProducerOriginal[0],
            &renderProducerHook<0, profiler::RenderTimingBoundary::kProducerGroup1>);
        installBoundary<RenderProducer>(statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup2),
            verified::RENDER_PRODUCER_GROUP_2_CALL_RVA, s_renderProducerOriginal[1],
            &renderProducerHook<1, profiler::RenderTimingBoundary::kProducerGroup2>);
        installBoundary<ProducerGroup2ManagerCall1>(
            statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup2ManagerCall1),
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_1_RVA,
            s_producerGroup2ManagerCall1Original, &producerGroup2ManagerCall1Hook);
        installBoundary<ProducerGroup2ManagerCall2>(
            statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup2ManagerCall2),
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_2_RVA,
            s_producerGroup2ManagerCall2Original, &producerGroup2ManagerCall2Hook);
        installBoundary<ProducerGroup2ManagerCall3>(
            statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup2ManagerCall3),
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_3_RVA,
            s_producerGroup2ManagerCall3Original, &producerGroup2ManagerCall3Hook);
        installBoundary<ProducerGroup2ManagerCall4>(
            statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup2ManagerCall4),
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RVA,
            s_producerGroup2ManagerCall4Original, &producerGroup2ManagerCall4Hook);
        installBoundary<ProducerGroup2ManagerCall4PageConstruction>(
            statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup2ManagerCall4PageConstruction),
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PAGE_CONSTRUCTION_RVA,
            s_producerGroup2ManagerCall4PageConstructionOriginal, &producerGroup2ManagerCall4PageConstructionHook);
        installBoundary<ProducerGroup2ManagerCall4DirectTraversal>(
            statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup2ManagerCall4DirectTraversal),
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_TRAVERSAL_RVA,
            s_producerGroup2ManagerCall4DirectTraversalOriginal, &producerGroup2ManagerCall4DirectTraversalHook);
        installBoundary<ProducerGroup2ManagerCall4AlternateTraversal>(
            statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup2ManagerCall4AlternateTraversal),
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_ALTERNATE_TRAVERSAL_RVA,
            s_producerGroup2ManagerCall4AlternateTraversalOriginal, &producerGroup2ManagerCall4AlternateTraversalHook);
        installBoundary<ProducerGroup2ManagerCall4PriorWorkDrain>(
            statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup2ManagerCall4PriorWorkDrain),
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PRIOR_WORK_DRAIN_RVA,
            s_producerGroup2ManagerCall4PriorWorkDrainOriginal, &producerGroup2ManagerCall4PriorWorkDrainHook);
        installBoundary<ProducerGroup2ManagerCall4RecordProcessPublish>(
            statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup2ManagerCall4RecordProcessPublish),
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RECORD_PROCESS_PUBLISH_RVA,
            s_producerGroup2ManagerCall4RecordProcessPublishOriginal, &producerGroup2ManagerCall4RecordProcessPublishHook);
        installBoundary<ProducerGroup2ManagerCall4DirectRecordProcess>(
            statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup2ManagerCall4DirectRecordProcess),
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_RECORD_PROCESS_RVA,
            s_producerGroup2ManagerCall4DirectRecordProcessOriginal, &producerGroup2ManagerCall4DirectRecordProcessHook);
        installBoundary<ProducerGroup2ManagerCall5>(
            statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup2ManagerCall5),
            verified::RENDER_PRODUCER_GROUP_2_MANAGER_CALL_5_RVA,
            s_producerGroup2ManagerCall5Original, &producerGroup2ManagerCall5Hook);
        installBoundary<ProducerGroup2OwnedPublishA>(
            statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup2OwnedPublishA),
            verified::RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_A_CALL_RVA,
            s_producerGroup2OwnedPublishAOriginal, &producerGroup2OwnedPublishAHook);
        installBoundary<ProducerGroup2OwnedPublishB>(
            statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup2OwnedPublishB),
            verified::RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_B_CALL_RVA,
            s_producerGroup2OwnedPublishBOriginal, &producerGroup2OwnedPublishBHook);
        installBoundary<RenderProducer>(statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup3),
            verified::RENDER_PRODUCER_GROUP_3_CALL_RVA, s_renderProducerOriginal[2],
            &renderProducerHook<2, profiler::RenderTimingBoundary::kProducerGroup3>);
        installBoundary<RenderProducer>(statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup4),
            verified::RENDER_PRODUCER_GROUP_4_CALL_RVA, s_renderProducerOriginal[3],
            &renderProducerHook<3, profiler::RenderTimingBoundary::kProducerGroup4>);
        installBoundary<RenderProducer>(statusFor(s_installStatus, RenderTimingHookBoundary::kProducerGroup5),
            verified::RENDER_PRODUCER_GROUP_5_CALL_RVA, s_renderProducerOriginal[4],
            &renderProducerHook<4, profiler::RenderTimingBoundary::kProducerGroup5>);
        installBoundary<SubmissionBarrier>(statusFor(s_installStatus, RenderTimingHookBoundary::kSubmissionBarrier),
            verified::RENDER_SUBMISSION_BARRIER_CALL_RVA, s_submissionBarrierOriginal, &submissionBarrierHook);
        return s_installStatus;
    }
}
