#include "hooks/FrameBoundaryHook.h"
#include "hooks/RenderTimingHooks.h"
#include "runtime/AcceleratorRuntime.h"

#include <spdlog/spdlog.h>

namespace
{
    constexpr std::string_view PLUGIN_NAME = "FO4VRAccelerator";

    std::string_view verdictName(const accelerator::hooks::CallsiteVerdict verdict) noexcept
    {
        using Verdict = accelerator::hooks::CallsiteVerdict;
        switch (verdict) {
        case Verdict::kInvalidBounds:
            return "invalid_bounds";
        case Verdict::kInvalidOpcode:
            return "invalid_opcode";
        case Verdict::kUnexpectedSurroundings:
            return "unexpected_surroundings";
        case Verdict::kInvalidTarget:
            return "invalid_target";
        case Verdict::kVanilla:
            return "vanilla";
        case Verdict::kExistingHook:
            return "existing_hook";
        default:
            return "unknown";
        }
    }

    std::string_view renderBoundaryName(const accelerator::hooks::RenderTimingHookBoundary boundary) noexcept
    {
        using Boundary = accelerator::hooks::RenderTimingHookBoundary;
        switch (boundary) {
        case Boundary::kPrimaryRenderGroup:
            return "primary_render_group";
        case Boundary::kPrimarySceneBody:
            return "primary_scene_body";
        case Boundary::kProducerGroup1:
            return "render_producer_group_1";
        case Boundary::kProducerGroup2:
            return "render_producer_group_2";
        case Boundary::kProducerGroup2ManagerCall1:
            return "render_producer_group_2_manager_call_1";
        case Boundary::kProducerGroup2ManagerCall2:
            return "render_producer_group_2_manager_call_2";
        case Boundary::kProducerGroup2ManagerCall3:
            return "render_producer_group_2_manager_call_3";
        case Boundary::kProducerGroup2ManagerCall4:
            return "render_producer_group_2_manager_call_4";
        case Boundary::kProducerGroup2ManagerCall4PageConstruction:
            return "render_producer_group_2_m4_page_construction";
        case Boundary::kProducerGroup2ManagerCall4DirectTraversal:
            return "render_producer_group_2_m4_direct_traversal";
        case Boundary::kProducerGroup2ManagerCall4AlternateTraversal:
            return "render_producer_group_2_m4_alternate_traversal";
        case Boundary::kProducerGroup2ManagerCall4PriorWorkDrain:
            return "render_producer_group_2_m4_prior_work_drain";
        case Boundary::kProducerGroup2ManagerCall4RecordProcessPublish:
            return "render_producer_group_2_m4_record_process_publish";
        case Boundary::kProducerGroup2ManagerCall4DirectRecordProcess:
            return "render_producer_group_2_m4_direct_record_process";
        case Boundary::kProducerGroup2ManagerCall5:
            return "render_producer_group_2_manager_call_5";
        case Boundary::kProducerGroup2OwnedPublishA:
            return "render_producer_group_2_owned_publish_a";
        case Boundary::kProducerGroup2OwnedPublishB:
            return "render_producer_group_2_owned_publish_b";
        case Boundary::kProducerGroup3:
            return "render_producer_group_3";
        case Boundary::kProducerGroup4:
            return "render_producer_group_4";
        case Boundary::kProducerGroup5:
            return "render_producer_group_5";
        case Boundary::kSubmissionBarrier:
            return "render_submission_barrier";
        default:
            return "unknown_render_boundary";
        }
    }

    std::optional<std::filesystem::path> tracePath()
    {
        auto path = F4SE::log::log_directory();
        if (!path) {
            return std::nullopt;
        }
        *path /= "FO4VRAccelerator-trace.jsonl";
        return path;
    }

    void F4SEAPI onF4SEMessage(F4SE::MessagingInterface::Message* message)
    {
        if (!message) {
            return;
        }

        try {
            auto& runtime = accelerator::runtime::getRuntime();
            switch (message->type) {
            case F4SE::MessagingInterface::kGameLoaded:
                runtime.onEvent(accelerator::runtime::RuntimeEvent::kGameLoaded);
                logger::info("FO4VR Accelerator: GameLoaded; renderer capability probe recorded.");
                break;
            case F4SE::MessagingInterface::kNewGame:
                runtime.onEvent(accelerator::runtime::RuntimeEvent::kNewGame);
                logger::info("FO4VR Accelerator: new-game scenario started.");
                break;
            case F4SE::MessagingInterface::kPostLoadGame:
                runtime.onEvent(accelerator::runtime::RuntimeEvent::kPostLoadGame);
                logger::info("FO4VR Accelerator: loaded-save scenario started.");
                break;
            default:
                break;
            }
        } catch (...) {
            // No exception may cross the F4SE callback boundary. The runtime paths
            // themselves are noexcept; this additionally contains logger failures.
            accelerator::runtime::getRuntime().emitDiagnostic("message_callback_failure", "unexpected exception contained");
        }
    }
}

extern "C" DLLEXPORT bool F4SEAPI F4SEPlugin_Query(const F4SE::QueryInterface* f4se, F4SE::PluginInfo* info)
{
    try {
        logger::init(PLUGIN_NAME);
        spdlog::flush_every(std::chrono::seconds(1));

        info->infoVersion = F4SE::PluginInfo::kVersion;
        info->name = PLUGIN_NAME.data();
        info->version = static_cast<std::uint32_t>(Version::MAJOR * 10000 + Version::MINOR * 100 + Version::PATCH);

        logger::info("=== FO4VR Accelerator v{} ===", Version::NAME);
        if (f4se->IsEditor()) {
            logger::critical("FO4VR Accelerator: editor runtime is unsupported.");
            return false;
        }
        if (!REL::Module::IsVR()) {
            logger::critical("FO4VR Accelerator: Fallout 4 VR is required.");
            return false;
        }

        // Use the proven ROCK-stack F4SEVR query contract. F4SEVR 0.6.21
        // reports 1.10.138.0 here, so equality with the VR executable version
        // is invalid; the minimum form also remains compatible with loaders
        // that report the native 1.2.72.0 value.
        const auto requiredRuntime = F4SE::RUNTIME_LATEST_VR;
        const auto f4seCompatibilityVersion = f4se->RuntimeVersion();
        if (f4seCompatibilityVersion < requiredRuntime) {
            logger::critical("FO4VR Accelerator: unsupported F4SEVR compatibility runtime {} (need >= {}).",
                f4seCompatibilityVersion.string(), requiredRuntime.string());
            return false;
        }

        const auto executableVersion = REL::Module::get().version();
        if (executableVersion != F4SE::RUNTIME_VR_1_2_72) {
            logger::critical("FO4VR Accelerator: Fallout4VR.exe 1.2.72.0 required; executable reports {}.", executableVersion.string());
            return false;
        }

        // F4SEVR 0.6.21 deliberately exposes its legacy build-time compatibility
        // value (1.10.138.0) through QueryInterface::RuntimeVersion(), even though
        // the loaded Fallout4VR.exe file version is 1.2.72.0. These are different
        // version domains; RVA safety is enforced by the executable version above
        // and by live opcode/signature checks before the hook is written.
        if (f4seCompatibilityVersion == F4SE::RUNTIME_1_10_138) {
            logger::info("FO4VR Accelerator: canonical F4SEVR compatibility runtime {}.", f4seCompatibilityVersion.string());
        } else {
            logger::warn("FO4VR Accelerator: unexpected F4SEVR compatibility runtime {}; continuing under executable/signature gates.",
                f4seCompatibilityVersion.string());
        }

        logger::info("FO4VR Accelerator: query passed for Fallout4VR.exe 1.2.72.0.");
        return true;
    } catch (...) {
        return false;
    }
}

extern "C" DLLEXPORT bool F4SEAPI F4SEPlugin_Load(const F4SE::LoadInterface* f4se)
{
    try {
        F4SE::Init(f4se, false);

        const auto inspection = accelerator::hooks::inspectFrameBoundaryHook();
        if (!inspection.inspection.accepted()) {
            logger::critical("FO4VR Accelerator: frame hook verification failed ({}, target 0x{:X}); no patch written.",
                verdictName(inspection.inspection.verdict), inspection.inspection.currentTarget);
            return false;
        }

        const auto renderTimingInspection = accelerator::hooks::inspectRenderTimingHooks();
        if (!renderTimingInspection.accepted()) {
            for (const auto& boundary : renderTimingInspection.boundaries) {
                if (!boundary.inspection.accepted()) {
                    logger::critical("FO4VR Accelerator: {} hook verification failed ({}, target 0x{:X}); no patch written.",
                        renderBoundaryName(boundary.boundary), verdictName(boundary.inspection.verdict),
                        boundary.inspection.currentTarget);
                }
            }
            return false;
        }

        const auto outputPath = tracePath();
        if (!outputPath || !accelerator::runtime::getRuntime().start(*outputPath)) {
            logger::critical("FO4VR Accelerator: trace writer initialization failed; no patch written.");
            return false;
        }

        const auto* messaging = F4SE::GetMessagingInterface();
        if (!messaging || !messaging->RegisterListener(onF4SEMessage)) {
            accelerator::runtime::getRuntime().stop();
            logger::critical("FO4VR Accelerator: F4SE message listener registration failed; no patch written.");
            return false;
        }

        F4SE::AllocTrampoline(512);
        const auto hook = accelerator::hooks::installFrameBoundaryHook();
        if (!hook.installed) {
            accelerator::runtime::getRuntime().emitDiagnostic("frame_hook_disabled", verdictName(hook.inspection.verdict), hook.inspection.currentTarget);
            logger::critical("FO4VR Accelerator: frame hook install failed ({}, target 0x{:X}); plugin remains loaded in diagnostic-only mode.",
                verdictName(hook.inspection.verdict), hook.inspection.currentTarget);
            return true;
        }

        const auto renderTimingHooks = accelerator::hooks::installRenderTimingHooks();
        for (const auto& boundary : renderTimingHooks.boundaries) {
            const auto name = renderBoundaryName(boundary.boundary);
            accelerator::runtime::getRuntime().emitDiagnostic(
                boundary.installed ? "render_timing_hook_installed" : "render_timing_hook_disabled",
                name, boundary.inspection.currentTarget);
            if (boundary.installed) {
                logger::info("FO4VR Accelerator: {} timing hook installed ({}, chained target 0x{:X}).",
                    name, verdictName(boundary.inspection.verdict), boundary.inspection.currentTarget);
            } else {
                logger::critical("FO4VR Accelerator: {} timing hook install failed ({}, target 0x{:X}); other measurements remain active.",
                    name, verdictName(boundary.inspection.verdict), boundary.inspection.currentTarget);
            }
        }

        accelerator::runtime::getRuntime().emitDiagnostic(
            "frame_hook_installed", verdictName(hook.inspection.verdict), hook.inspection.currentTarget);
        logger::info("FO4VR Accelerator: measurement hook installed ({}, chained target 0x{:X}).",
            verdictName(hook.inspection.verdict), hook.inspection.currentTarget);
        logger::info("FO4VR Accelerator: load complete; CPU timing only, with no rendering or physics behavior replaced.");
        return true;
    } catch (...) {
        accelerator::runtime::getRuntime().emitDiagnostic("plugin_load_failure", "unexpected exception contained");
        return accelerator::runtime::getRuntime().running();
    }
}
