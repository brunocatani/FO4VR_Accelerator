#include "hooks/FrameBoundaryHook.h"

#include "runtime/AcceleratorRuntime.h"
#include "runtime/ModuleMemory.h"
#include "runtime/VerifiedAddresses.h"

namespace accelerator::hooks
{
    namespace
    {
        using OriginalFunction = bool (*)(std::uintptr_t context);
        OriginalFunction s_original{};
        bool s_installed{};

        CallsiteInspection inspectImpl() noexcept
        {
            const auto image = runtime::currentExecutableImage();
            const auto callsite = image.base + verified::FRAME_BOUNDARY_CALL_RVA;
            const auto vanillaTarget = image.base + verified::FRAME_BOUNDARY_VANILLA_TARGET_RVA;
            constexpr auto callsiteLength = 5 + verified::FRAME_BOUNDARY_SUFFIX.size();
            if (!image.contains(callsite, callsiteLength) || !runtime::isReadableMemory(callsite, callsiteLength)) {
                return {};
            }

            const std::span<const std::uint8_t> callsiteBytes(reinterpret_cast<const std::uint8_t*>(callsite), callsiteLength);
            const auto currentTarget = decodeRelativeCallTarget(callsite, callsiteBytes);
            std::span<const std::uint8_t> targetBytes{};
            if (currentTarget == vanillaTarget && image.contains(currentTarget, verified::FRAME_BOUNDARY_VANILLA_TARGET_PREFIX.size()) &&
                runtime::isReadableMemory(currentTarget, verified::FRAME_BOUNDARY_VANILLA_TARGET_PREFIX.size())) {
                targetBytes = { reinterpret_cast<const std::uint8_t*>(currentTarget), verified::FRAME_BOUNDARY_VANILLA_TARGET_PREFIX.size() };
            }

            return inspectRelativeCall(callsite, callsiteBytes, verified::FRAME_BOUNDARY_SUFFIX, vanillaTarget, targetBytes,
                verified::FRAME_BOUNDARY_VANILLA_TARGET_PREFIX, runtime::isExecutableAddress(currentTarget));
        }

        bool frameBoundaryHook(const std::uintptr_t context) noexcept
        {
            const auto start = std::chrono::steady_clock::now();
            runtime::getRuntime().onFrameBoundary(start);
            const auto end = std::chrono::steady_clock::now();
            const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
            if (elapsed >= 0) {
                runtime::getRuntime().completeFrameBoundary(static_cast<std::uint64_t>(elapsed));
            }

            return s_original ? s_original(context) : false;
        }
    }

    FrameHookStatus inspectFrameBoundaryHook() noexcept
    {
        return { inspectImpl(), false };
    }

    FrameHookStatus installFrameBoundaryHook() noexcept
    {
        if (s_installed) {
            return { { CallsiteVerdict::kExistingHook, reinterpret_cast<std::uintptr_t>(frameBoundaryHook) }, true };
        }

        const auto inspection = inspectImpl();
        if (!inspection.accepted()) {
            return { inspection, false };
        }

        const auto image = runtime::currentExecutableImage();
        const auto callsite = image.base + verified::FRAME_BOUNDARY_CALL_RVA;
        auto& trampoline = F4SE::GetTrampoline();
        // Establish the already-validated chain before changing code. Even if the
        // trampoline reports an unexpected return value after writing, the hook can
        // still forward safely instead of swallowing the engine call.
        s_original = reinterpret_cast<OriginalFunction>(inspection.currentTarget);
        std::uintptr_t original{};
        try {
            original = trampoline.write_call<5>(callsite, frameBoundaryHook);
        } catch (...) {
            // If the write completed before the trampoline reported failure,
            // s_original already preserves the validated predecessor.
            return { { CallsiteVerdict::kInvalidTarget, inspection.currentTarget }, false };
        }
        if (original != inspection.currentTarget || !runtime::isExecutableAddress(original)) {
            return { { CallsiteVerdict::kInvalidTarget, original }, false };
        }

        s_original = reinterpret_cast<OriginalFunction>(original);
        s_installed = true;
        return { inspection, true };
    }
}
