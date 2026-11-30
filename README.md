# FO4VR Accelerator

> **Very experimental:** FO4VR Accelerator installs timing hooks in the Fallout 4 VR frame and render loop. It may crash the game or conflict with other plugins. Keep a working mod profile available while testing.

FO4VR Accelerator is a native Fallout 4 VR plugin that measures where a frame's time goes. It hooks the frame boundary and the main render stages, accumulates timings per scenario, and writes them as trace records from a bounded queue so the measurement does not stall the game. It changes no rendering: it is the measuring half of a renderer acceleration project whose optimizations were never built.

**FO4VR Accelerator is a personal mod.** The author will not release it on Nexus Mods, so do not expect it there: what is in this repository is all that is provided. It has no packaged release and no support, and you build and use it at your own risk. You may use its code in your own mods. You may not release it, or bundle it into your own mod, mod list or pack, without the author's explicit permission. See [License](#license).

## Layout

| Folder | Contents |
| --- | --- |
| `src/hooks` | Frame boundary and render timing hooks, with validation of the bytes they patch |
| `src/profiler` | Frame and render profilers, metric accumulation and scenario state |
| `src/trace` | Trace records, their JSON form and the writer thread |
| `src/d3d` | Direct3D 11 capability probe |
| `src/runtime` | Start-up, verified addresses and module memory checks |

## Requirements

- Fallout 4 VR `1.2.72.0`.
- F4SEVR `0.6.21`.

## Building from source

There is no packaged release. The build needs Visual Studio 2022, CMake, vcpkg with `VCPKG_ROOT` set, and a CommonLibF4VR checkout whose path is passed as `COMMON_LIB_F4VR_PATH`.

```powershell
cmake --preset fast -DCOMMON_LIB_F4VR_PATH=<path to CommonLibF4VR>
cmake --build build-fast --config Release
```

To copy the plugin into a mod folder after each build, also set `POST_BUILD_COPY_PLUGIN=ON` and `COPY_PLUGIN_BASE_PATH=<mod folder>`. The tests are outside the default build:

```powershell
cmake --build build-fast --config Release --target build_tests
ctest --test-dir build-fast -C Release --output-on-failure
```

## Credits

- The **F4SE team** and the **CommonLibF4 and CommonLibF4VR maintainers**.
- The authors of spdlog, xbyak, cpptrace, nlohmann/json, SimpleIni, args, FileWatch, rapidcsv and rsm-mmio.

## License

[Personal Mod License](LICENSE): the GNU GPL v3's terms with two added rules. In short:

- You may read, build, run and change FO4VR Accelerator for yourself.
- You may copy parts of its code into a different mod of your own. Those parts are then under the GNU GPL v3.
- You may not release FO4VR Accelerator, a build of it or a renamed or repackaged version of it, on Nexus Mods or any other mod site, mod list, collection or pack, without the author's explicit permission.
- You may not bundle it into your own mod, mod list or pack without that permission. Name it as a requirement and link to this repository.

The license text decides; this summary does not replace it.
