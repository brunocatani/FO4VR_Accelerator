# AGENTS.md — FO4VR_Accelerator

FO4VR_Accelerator does measurement-first FO4VR frame and render profiling with guarded timing hooks and nonblocking trace telemetry.

- No configured remote; never attempt push or pull. Deploys to `F4SE\Plugins` under the mod folder set by `COPY_PLUGIN_BASE_PATH` in `CMakeUserPresets.json`.
- Measure before optimizing. Never claim a performance improvement without controlled measurements and regression checks.
- Profiling and tracing stay nonblocking and bounded in runtime hot paths.
