param(
    [Parameter(Mandatory = $true)]
    [string] $Root
)

$ErrorActionPreference = 'Stop'

function Read-ProjectFile([string] $RelativePath) {
    return Get-Content -LiteralPath (Join-Path $Root $RelativePath) -Raw
}

function Require-Text([string] $Content, [string] $Needle, [string] $Reason) {
    if (-not $Content.Contains($Needle)) {
        throw "Missing '$Needle': $Reason"
    }
}

function Reject-Text([string] $Content, [string] $Needle, [string] $Reason) {
    if ($Content.Contains($Needle)) {
        throw "Forbidden '$Needle': $Reason"
    }
}

$hook = Read-ProjectFile 'src/hooks/FrameBoundaryHook.cpp'
$renderHooks = Read-ProjectFile 'src/hooks/RenderTimingHooks.cpp'
$tailTracker = Read-ProjectFile 'src/hooks/Manager4TailTracker.h'
$renderProfiler = Read-ProjectFile 'src/profiler/RenderProfiler.cpp'
$frameProfiler = Read-ProjectFile 'src/profiler/FrameProfiler.cpp'
$scenarioState = Read-ProjectFile 'src/profiler/ScenarioState.h'
$traceRecord = Read-ProjectFile 'src/trace/TraceRecord.h'
$writerImpl = Read-ProjectFile 'src/trace/TraceWriter.cpp'
$runtimeImpl = Read-ProjectFile 'src/runtime/AcceleratorRuntime.cpp'
$d3d = Read-ProjectFile 'src/d3d/D3D11CapabilityProbe.cpp'
$addresses = Read-ProjectFile 'src/runtime/VerifiedAddresses.h'
$plugin = Read-ProjectFile 'src/PluginMain.cpp'
$writer = Read-ProjectFile 'src/trace/TraceWriter.h'
$cmake = Read-ProjectFile 'CMakeLists.txt'

foreach ($forbidden in @('logger::', 'std::ofstream', 'filesystem::', 'toJsonLine')) {
    Reject-Text $hook $forbidden 'the per-frame hook must not log, allocate trace strings, or perform file I/O'
    Reject-Text $renderHooks $forbidden 'render timing hooks must not log, allocate trace strings, or perform file I/O'
    Reject-Text $tailTracker $forbidden 'the manager-4 tail tracker must remain scalar-only and allocation-free'
}

foreach ($forbidden in @('CreateQuery', 'Begin(', 'End(', 'GetData(', 'Dispatch(', 'Draw(')) {
    Reject-Text $d3d $forbidden 'the first D3D milestone is read-only and must submit no GPU work'
}

Require-Text $hook 'inspectImpl()' 'the hook must validate the live callsite before patching'
Require-Text $hook 'inspection.accepted()' 'validation failure must prevent the patch'
Require-Text $hook 's_original = reinterpret_cast<OriginalFunction>(inspection.currentTarget);' 'the validated chain must be established before the write'
Require-Text $hook 'trampoline.write_call<5>' 'the verified E8 callsite is the sole initial patch'
if ($hook.IndexOf('inspection.accepted()', [System.StringComparison]::Ordinal) -gt
    $hook.IndexOf('trampoline.write_call<5>', [System.StringComparison]::Ordinal)) {
    throw 'Hook validation appears after the patch write.'
}

Require-Text $renderHooks 'predecessor = reinterpret_cast<Function>(status.inspection.currentTarget);' 'each validated predecessor must be retained before patching'
Require-Text $renderHooks 's_primaryRenderGroupOriginal,' 'the outer render hook must retain its dedicated predecessor'
Require-Text $renderHooks '&primaryRenderGroupHook' 'the outer render hook must forward through its dedicated wrapper'
Require-Text $renderHooks 's_primarySceneBodyOriginal,' 'the scene-body hook must retain its dedicated predecessor'
Require-Text $renderHooks '&primarySceneBodyHook' 'the scene-body hook must forward through its dedicated wrapper'
Require-Text $renderHooks 'using RenderProducer = void (*)();' 'blind raw-disassembly verification established parameterless producer ABIs'
for ($index = 0; $index -lt 5; ++$index) {
    Require-Text $renderHooks "s_renderProducerOriginal[$index]," 'every producer hook must retain its own predecessor'
    Require-Text $renderHooks "&renderProducerHook<$index," 'every producer hook must forward through its own wrapper'
}
for ($index = 1; $index -le 5; ++$index) {
    Require-Text $renderHooks "s_producerGroup2ManagerCall${index}Original," 'each verified group-2 manager call must retain its own predecessor'
    Require-Text $renderHooks "&producerGroup2ManagerCall${index}Hook" 'each verified group-2 manager call must forward through its own wrapper'
}
foreach ($phase in @('PageConstruction', 'DirectTraversal', 'AlternateTraversal', 'PriorWorkDrain', 'RecordProcessPublish', 'DirectRecordProcess')) {
    Require-Text $renderHooks "s_producerGroup2ManagerCall4${phase}Original," 'each verified manager-call-4 route boundary must retain its own predecessor'
    Require-Text $renderHooks "&producerGroup2ManagerCall4${phase}Hook" 'each verified manager-call-4 route boundary must forward through its own wrapper'
}
Require-Text $renderHooks 's_producerGroup2OwnedPublishAOriginal,' 'owned publication A must retain its predecessor'
Require-Text $renderHooks '&producerGroup2OwnedPublishAHook' 'owned publication A must forward through its wrapper'
Require-Text $renderHooks 's_producerGroup2OwnedPublishBOriginal,' 'owned publication B must retain its predecessor'
Require-Text $renderHooks '&producerGroup2OwnedPublishBHook' 'owned publication B must forward through its wrapper'
Require-Text $renderHooks 'using ProducerGroup2ManagerCall2 = std::uint8_t (*)(void* context, void* source, std::uint32_t selectionMask);' 'manager call 2 must preserve its AL result and verified three-register ABI'
Require-Text $renderHooks 'using ProducerGroup2ManagerCall4 = void (*)(void* context, void* source, std::uint32_t selectionMask, std::uint8_t mode);' 'manager call 4 must preserve its verified four-register ABI'
Require-Text $renderHooks 'using ProducerGroup2ManagerCall4PageConstruction = void (*)(void* record, void* source);' 'page construction must preserve its verified two-pointer ABI'
Require-Text $renderHooks 'using ProducerGroup2ManagerCall4DirectTraversal = void (*)(void* record);' 'direct traversal must preserve its verified record-pointer ABI'
Require-Text $renderHooks 'using ProducerGroup2ManagerCall4AlternateTraversal = void (*)(std::uint32_t selectionMask);' 'alternate traversal must preserve its verified mask ABI'
Require-Text $renderHooks 'thread_local Manager4TailTracker s_manager4TailTracker{};' 'parent/child pairing must be thread-local and nesting-aware'
Require-Text $renderHooks 's_manager4TailTracker.beginParent(selectionMask, mode)' 'the tracked producer wrapper must capture only its forwarded scalar inputs'
Require-Text $renderHooks 's_manager4TailTracker.completeParent(end)' 'the parent end timestamp must close the aggregate tail interval'
Require-Text $renderHooks 's_manager4TailTracker.beginChild();' 'the existing child wrapper must establish nested child depth'
Require-Text $renderHooks 's_manager4TailTracker.completeChild(tailStart)' 'the extra post-bookkeeping clock read must begin the tail interval'
Require-Text $tailTracker 'MAX_PARENT_DEPTH = 8' 'tail tracking must use a fixed bounded frame stack'
Require-Text $tailTracker 'classifyManager4TailInput' 'the producer-specific mask/mode domain must be explicit and unit-testable'
Require-Text $tailTracker 'std::array<ParentFrame, MAX_PARENT_DEPTH> _frames{};' 'tail tracking must allocate no dynamic frame storage'
Reject-Text $tailTracker 'void*' 'tail tracking must retain no engine pointer'
Reject-Text $tailTracker 'std::vector' 'tail tracking must not allocate or grow in the render path'
Require-Text $renderHooks 'using ProducerGroup2ManagerCall4PriorWorkDrain = void (*)();' 'prior-work drain reloads its global owner and takes no caller argument'
Require-Text $renderHooks 'using ProducerGroup2ManagerCall4RecordProcessPublish = void (*)();' 'record process/publication reloads its global owner and takes no caller argument'
Require-Text $renderHooks 'using ProducerGroup2ManagerCall4DirectRecordProcess = void (*)(void* record, std::uint8_t enabled);' 'direct record processing must preserve its pointer-plus-byte ABI'
Require-Text $renderHooks 'using ProducerGroup2OwnedPublishB = void (*)(void* owner, void* associatedObject, void* mutableSource, std::uint8_t flag);' 'publication B must retain the mutable-source and flag ABI'
Require-Text $renderHooks 's_submissionBarrierOriginal,' 'the barrier hook must retain its dedicated predecessor'
Require-Text $renderHooks '&submissionBarrierHook' 'the barrier hook must forward through its dedicated wrapper'
Require-Text $renderHooks 'status.inspection.accepted()' 'each render timer must reject an unverified callsite'
Require-Text $renderHooks 'write_call<5>' 'render timers must patch only the verified E8 callsites'
Require-Text $addresses 'std::array<std::uint8_t, 3> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_SUFFIX' 'manager-call-4 validation must stop before the separately chainable manager-call-5 instruction'
Require-Text $addresses 'std::array<std::uint8_t, 5> RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RECORD_PROCESS_PUBLISH_SUFFIX' 'record process/publication validation must stop before the separately chainable direct-record route'
Require-Text $addresses 'std::array<std::uint8_t, 8> RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_B_SUFFIX' 'publication-B validation must stop before the adjacent independent call instruction'
Reject-Text $addresses '0x290D451' 'manager call 5 must remain whole-call timed; its child call is per outer slot'
Reject-Text $renderHooks 'RENDER_SUBMISSION_THREAD_GLOBAL' 'the first render timing slice must not retain the engine queue object'
Reject-Text $renderHooks 'submittedCount' 'the first render timing slice must not read queue counters concurrently'
Require-Text $renderProfiler 'primary_render_group_total' 'outer primary-render time must be emitted as a distinct metric'
Require-Text $renderProfiler 'primary_scene_body_total' 'inner scene-body time must be emitted as a distinct metric'
for ($group = 1; $group -le 5; ++$group) {
    Require-Text $renderProfiler "render_producer_group_${group}_total" 'each neutral producer group must be emitted as a distinct metric'
}
Require-Text $renderProfiler 'render_submission_barrier_wait' 'the completion barrier must be emitted as a distinct metric'
for ($index = 1; $index -le 5; ++$index) {
    Require-Text $renderProfiler "render_producer_group_2_manager_call_${index}_total" 'each neutral group-2 manager call must be emitted distinctly'
}
Require-Text $renderProfiler 'render_producer_group_2_owned_publish_a_total' 'owned publication A must be emitted distinctly'
Require-Text $renderProfiler 'render_producer_group_2_owned_publish_b_total' 'owned publication B must be emitted distinctly'
foreach ($metric in @(
    'render_producer_group_2_m4_page_construction_total',
    'render_producer_group_2_m4_direct_traversal_total',
    'render_producer_group_2_m4_alternate_traversal_total',
    'render_producer_group_2_m4_prior_work_drain_total',
    'render_producer_group_2_m4_record_process_publish_total',
    'render_producer_group_2_m4_direct_record_process_total')) {
    Require-Text $renderProfiler $metric 'each route-specific aggregate must be emitted as a distinct metric'
}
foreach ($metric in @(
    'render_producer_group_2_m4_selected_lane_process_tail_total',
    'render_producer_group_2_m4_tail_mask_3_mode_2_total',
    'render_producer_group_2_m4_tail_mask_3_mode_3_total',
    'render_producer_group_2_m4_tail_mask_5_mode_2_total',
    'render_producer_group_2_m4_tail_mask_5_mode_3_total',
    'render_producer_group_2_m4_tail_mask_9_mode_2_total',
    'render_producer_group_2_m4_tail_mask_9_mode_3_total',
    'render_producer_group_2_m4_tail_mask_f_mode_2_total',
    'render_producer_group_2_m4_tail_mask_f_mode_3_total',
    'render_producer_group_2_m4_tail_unexpected_input_total')) {
    Require-Text $renderProfiler $metric 'the aggregate tail and every fixed producer input class must be emitted distinctly'
}
foreach ($counter in @(
    'render_m4_tail_tracker_stack_overflow',
    'render_m4_tail_tracker_child_depth_underflow',
    'render_m4_tail_tracker_multiple_outer_children',
    'render_m4_tail_tracker_frame_mismatch',
    'render_m4_tail_tracker_timestamp_regression')) {
    Require-Text $renderProfiler $counter 'tail-tracker failures must be rate-limited through window counters'
}

Require-Text $addresses '3FF7FF339409CCC335E62811196A1570' 'the exact verified executable identity must remain adjacent to the RVAs'
Require-Text $addresses 'FRAME_BOUNDARY_CALL_RVA = 0x0D8405E' 'frame hook RVA drift requires a fresh binary audit'
Require-Text $addresses 'PRIMARY_RENDER_GROUP_CALL_RVA = 0x0D844BC' 'outer primary-render hook RVA drift requires a fresh binary audit'
Require-Text $addresses 'PRIMARY_SCENE_BODY_CALL_RVA = 0x0D87B52' 'scene-body hook RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_1_CALL_RVA = 0x284EC5F' 'producer-group-1 hook RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_2_CALL_RVA = 0x284EC64' 'producer-group-2 hook RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_2_MANAGER_CALL_1_RVA = 0x2847897' 'group-2 manager-call-1 RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_2_MANAGER_CALL_2_RVA = 0x28478EB' 'group-2 manager-call-2 RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_2_MANAGER_CALL_3_RVA = 0x28478FC' 'group-2 manager-call-3 RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RVA = 0x2847921' 'group-2 manager-call-4 RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PAGE_CONSTRUCTION_RVA = 0x290D7C7' 'manager-call-4 page-construction RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_TRAVERSAL_RVA = 0x290D812' 'manager-call-4 direct-traversal RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_ALTERNATE_TRAVERSAL_RVA = 0x290D966' 'manager-call-4 alternate-traversal RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_PRIOR_WORK_DRAIN_RVA = 0x290DA3E' 'manager-call-4 prior-work-drain RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_RECORD_PROCESS_PUBLISH_RVA = 0x290DAD8' 'manager-call-4 record-process/publication RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_2_MANAGER_CALL_4_DIRECT_RECORD_PROCESS_RVA = 0x290DAE7' 'manager-call-4 direct-record-processing RVA drift requires a fresh binary audit'
foreach ($rejectedTailSite in @('0x290D9B6', '0x290D9C8', '0x290D9DD')) {
    Reject-Text $addresses $rejectedTailSite 'the aggregate tail must not add workload-scaled per-lane engine hooks'
}
Require-Text $addresses 'RENDER_PRODUCER_GROUP_2_MANAGER_CALL_5_RVA = 0x2847929' 'group-2 manager-call-5 RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_A_CALL_RVA = 0x2847CE5' 'group-2 owned-publication-A RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_2_OWNED_PUBLISH_B_CALL_RVA = 0x2847DEE' 'group-2 owned-publication-B RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_3_CALL_RVA = 0x284EC73' 'producer-group-3 hook RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_4_CALL_RVA = 0x284EC82' 'producer-group-4 hook RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_PRODUCER_GROUP_5_CALL_RVA = 0x284EC87' 'producer-group-5 hook RVA drift requires a fresh binary audit'
Require-Text $addresses 'RENDER_SUBMISSION_BARRIER_CALL_RVA = 0x284EC8F' 'submission-barrier hook RVA drift requires a fresh binary audit'
Require-Text $addresses 'D3D11_DEVICE_GLOBAL_RVA = 0x60F3CF0' 'device global drift requires a fresh binary audit'
Require-Text $addresses 'D3D11_IMMEDIATE_CONTEXT_GLOBAL_RVA = 0x60F3D08' 'context global drift requires a fresh binary audit'
Require-Text $plugin 'REL::Module::get().version()' 'the executable file version, not F4SEVR compatibility metadata, must gate exact RVAs'
Require-Text $plugin 'executableVersion != F4SE::RUNTIME_VR_1_2_72' 'the loaded Fallout4VR executable must be version-gated'
Require-Text $plugin 'const auto requiredRuntime = F4SE::RUNTIME_LATEST_VR' 'new plugins must retain the proven ROCK-stack F4SEVR minimum-query contract'
Require-Text $plugin 'f4seCompatibilityVersion < requiredRuntime' 'the loader compatibility check must use the proven minimum form rather than invalid cross-domain equality'
Require-Text $plugin 'F4SE::RUNTIME_1_10_138' 'F4SEVR 0.6.21 reports its legacy compatibility runtime through QueryInterface'
Reject-Text $plugin 'RuntimeVersion() != F4SE::RUNTIME_VR_1_2_72' 'F4SEVR RuntimeVersion is 1.10.138.0 and is not the Fallout4VR.exe file-version domain'
Require-Text $traceRecord 'TRACE_BATCH_CAPACITY = 40' 'one fixed batch must contain every timing and health record in a render window'
Require-Text $renderProfiler 'BOUNDARY_COUNT + COUNTER_COUNT + 1 <= trace::TRACE_BATCH_CAPACITY' 'render-window publication and its prior self-cost record must remain statically bounded'
Require-Text $renderProfiler '_writer.submitBatch(std::move(batch))' 'a render window must use one bounded queue publication'
Require-Text $frameProfiler '_writer.submitBatch(std::move(batch))' 'the frame report must use one bounded queue publication'
Require-Text $renderProfiler 'render_report_publication_overhead' 'render-report batching and enqueue cost must be measured separately from engine work'
Require-Text $frameProfiler 'frame_report_publication_overhead' 'frame-report batching and enqueue cost must be measured separately from frame cadence'
Require-Text $writer 'QUEUE_CAPACITY = 64' 'trace transport must remain bounded in fixed batches'
Require-Text $writer 'OUTPUT_BUFFER_SIZE = 256 * 1024' 'the writer must buffer background output instead of issuing tiny writes'
Require-Text $writer 'FLUSH_INTERVAL = std::chrono::seconds(2)' 'trace durability must use the proven ROCK profiler flush cadence'
Require-Text $writerImpl '_pending.exchange(true, std::memory_order_acq_rel)' 'producer notifications must be coalesced without waiting'
Require-Text $writerImpl 'THREAD_MODE_BACKGROUND_BEGIN' 'the trace worker must request Windows background CPU and I/O scheduling'
Require-Text $writerImpl 'pubsetbuf(_outputBuffer.data()' 'the stream buffer must be installed before runtime trace writes'
Require-Text $writerImpl '_writeFailed.exchange(true, std::memory_order_acq_rel)' 'runtime trace failure must be reported only once'
Require-Text $writerImpl '_failureCallback(operation)' 'the reusable writer must report a runtime stream failure through its non-owning callback'
Require-Text $runtimeImpl 'telemetry disabled for this process' 'a failed trace stream must produce one out-of-band background diagnostic'
Require-Text $runtimeImpl '_writer.start(tracePath, logTraceWriterFailure)' 'the production runtime must connect trace failure to its ordinary logger'
$submitBatchBody = [regex]::Match($writerImpl, '(?s)bool TraceWriter::submitBatch\(TraceBatch batch\) noexcept\s*\{.*?(?=\n\s*void TraceWriter::run)')
if (-not $submitBatchBody.Success) {
    throw 'Could not isolate TraceWriter::submitBatch for failure-policy validation.'
}
Require-Text $submitBatchBody.Value '_writeFailed.load(std::memory_order_acquire)' 'producers must stop queueing and notifying after a runtime trace failure'
$drainBody = [regex]::Match($writerImpl, '(?s)void TraceWriter::drain\(\) noexcept\s*\{.*?(?=\n\s*void TraceWriter::writeRecord)')
if (-not $drainBody.Success) {
    throw 'Could not isolate TraceWriter::drain for flush-policy validation.'
}
Reject-Text $drainBody.Value '_output.flush()' 'queue drains must not force disk synchronization'
Reject-Text $plugin 'spdlog::flush_every' 'the plugin must not install a recurring global one-second flush timer'
Reject-Text $scenarioState 'std::mutex' 'render-report scenario snapshots must never wait on an OS mutex'
Require-Text $scenarioState 'SNAPSHOT_ATTEMPTS = 8' 'scenario publication must use a bounded non-waiting consistency check'
Require-Text $cmake 'set(VERSION 0.1.8)' 'the non-blocking telemetry build must expose plugin field 0x6C without changing the proven F4SEVR query contract'

Write-Output 'FO4VR Accelerator source-boundary tests passed.'
