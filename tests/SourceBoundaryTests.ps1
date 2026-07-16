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
$d3d = Read-ProjectFile 'src/d3d/D3D11CapabilityProbe.cpp'
$addresses = Read-ProjectFile 'src/runtime/VerifiedAddresses.h'
$plugin = Read-ProjectFile 'src/PluginMain.cpp'
$writer = Read-ProjectFile 'src/trace/TraceWriter.h'

foreach ($forbidden in @('logger::', 'std::ofstream', 'filesystem::', 'toJsonLine')) {
    Reject-Text $hook $forbidden 'the per-frame hook must not log, allocate trace strings, or perform file I/O'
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

Require-Text $addresses '3FF7FF339409CCC335E62811196A1570' 'the exact verified executable identity must remain adjacent to the RVAs'
Require-Text $addresses 'FRAME_BOUNDARY_CALL_RVA = 0x0D8405E' 'frame hook RVA drift requires a fresh binary audit'
Require-Text $addresses 'D3D11_DEVICE_GLOBAL_RVA = 0x60F3CF0' 'device global drift requires a fresh binary audit'
Require-Text $addresses 'D3D11_IMMEDIATE_CONTEXT_GLOBAL_RVA = 0x60F3D08' 'context global drift requires a fresh binary audit'
Require-Text $plugin 'REL::Module::get().version()' 'the executable file version, not F4SEVR compatibility metadata, must gate exact RVAs'
Require-Text $plugin 'executableVersion != F4SE::RUNTIME_VR_1_2_72' 'the loaded Fallout4VR executable must be version-gated'
Require-Text $plugin 'const auto requiredRuntime = F4SE::RUNTIME_LATEST_VR' 'new plugins must retain the proven ROCK-stack F4SEVR minimum-query contract'
Require-Text $plugin 'f4seCompatibilityVersion < requiredRuntime' 'the loader compatibility check must use the proven minimum form rather than invalid cross-domain equality'
Require-Text $plugin 'F4SE::RUNTIME_1_10_138' 'F4SEVR 0.6.21 reports its legacy compatibility runtime through QueryInterface'
Reject-Text $plugin 'RuntimeVersion() != F4SE::RUNTIME_VR_1_2_72' 'F4SEVR RuntimeVersion is 1.10.138.0 and is not the Fallout4VR.exe file-version domain'
Require-Text $writer 'QUEUE_CAPACITY = 1024' 'trace transport must remain bounded'

Write-Output 'FO4VR Accelerator source-boundary tests passed.'
