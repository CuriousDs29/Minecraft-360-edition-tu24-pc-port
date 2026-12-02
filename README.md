# Minecraft Xbox 360 Edition TU24 — Windows Port

An experimental project exploring a native Windows host/runtime for the Xbox 360 Edition TU24 codebase.

> **Status:** Work in progress. The current Windows executable is a host/runtime scaffold and PE-loading test, not a playable Minecraft port. The game has not yet reached its title screen or gameplay on Windows.

## Current progress

- TU24 PowerPC recompilation and function mapping work has been generated.
- A Windows CMake/NMake build has successfully produced `TU24_Windows_Port.exe` and `TU24_PE_Image_Check.exe`.
- A PE image mapping smoke test has successfully reserved guest address space and reported the image base, image size, entry point, and PPC lookup table.
- Vulkan/SDL2 host integration has been built; the current renderer does not yet translate Xbox 360 Xenos draw commands into Vulkan rendering.
- Early Xbox kernel compatibility work exists for selected file, memory, synchronization, and thread APIs. These are partial host-side approximations, not a complete Xbox 360 kernel.

## Important limitations

The project is not currently playable. Full title startup still requires correct XEX/PE loading and relocations, PPC execution/dispatch, guest memory and thread setup, remaining kernel/XAM imports, asset loading, and graphics/audio/input support.

The generated PE image used by the loader tests is an Xbox PowerPC image, **not** a native Windows game executable. A successful host build or image-mapping test does not mean the game has booted.

See [Project status](docs/PROJECT_STATUS.md) for the current verified milestones and limitations.

## Building

The Windows host project uses CMake, a Visual C++ toolchain, Vulkan headers/library, and SDL2. Build instructions will be expanded as the source tree is consolidated and made reproducible.

## Windows integration build

The repository now has a top-level CMake integration project and a Windows GitHub Actions workflow. The workflow downloads the TU24 source archive from the `zips` release and builds:

- `tu24_generated`: all generated PowerPC-to-C++ title translation units, compiled as Windows object files.
- `tu24_host_runtime.lib`: the existing Xbox kernel compatibility and Xenos command-processing modules.
- `tu24_game_core.lib`: a static archive of the generated TU24 title code.
- `tu24_vulkan_smoke.exe`: the SDL2/Vulkan host-window and presentation smoke test.

Run it from GitHub Actions using **Build and integrate TU24 Windows runtime**. The uploaded artifact is a development integration build, not a playable Minecraft executable. The XEX loader, title startup/import binding, complete kernel behavior, and Xenos shader/vertex/texture/EDRAM translation are still required before gameplay can work.

## Latest runtime progress (Stage 26)

The Stage 25 source archive was built locally with Clang 17: all 164 generated PPC translation units compiled and all 9 runtime/Xenos/XEX-loader CTest checks passed. The user's actual `default.xex` was loaded directly as a flat XEX basefile (base `0x82000000`, span `0x2330000`, entry `0x82341E10`). The repo now includes a standalone XEX loader and synthetic flat-image mapping test. The diagnostic probe now enters `_xstart` and passes the earlier CRT callback-list failure.


The graphics path also has a first capture layer: the Vulkan recorder now retains PM4 draw payloads and normalized Xenos pipeline state in a bounded queue for later translation. This does **not** render Minecraft geometry yet; shader translation, vertex/index fetch, textures, and EDRAM handling remain outstanding.

The next blocker is Xbox XAM/process resource-manager initialization: startup reaches `sub_82288BF8` but receives an invalid resource/service object pointer. The project is not yet playable. Xenos draw packets are still not translated into Vulkan geometry; the current Vulkan app remains a window/presentation smoke test. See [project status](docs/PROJECT_STATUS.md) for exact verified results.

## Direct TU24 startup probe

The Windows integration build now includes `TU24_Startup_Entry_Check.exe`. With a matching, user-owned TU24 `default.xex`, it maps the XEX2 flat payload, installs the generated PPC function table, initializes the minimal CRT/stack/TLS state used by the probe, verifies three observed startup import thunks, and invokes the generated `_xstart` entry point.

This is a diagnostic probe, not the final game launcher. It uses a temporary host-backed process-heap bridge and may stop at a later missing Xbox kernel/XAM service. It writes `tu24_import_trace.log` in its working directory. Do not upload or commit the user's XEX or game assets to this public repository.

## Guest GPU command-ring capture

The startup diagnostic initializes the Vulkan host and connects the guest Xenos ring-buffer path to the Vulkan draw-capture boundary. The current path is:

`CP_RB_WPTR` MMIO write → `GraphicsRuntime` → recursive PM4 command execution → `XenosRenderBridge` → bounded draw capture in `VulkanStartup`.

The bridge begins a Vulkan frame before the first captured draw and presents on a swap callback. When `_xstart` returns, the diagnostic writes captured PM4 draw payloads to `tu24_xenos_draws.txt`. This validates command routing and captures state; it does **not** translate Xenos shaders, vertex fetch, textures, or EDRAM into Vulkan draw calls, so the window is not yet Minecraft rendering.

## Repository contents and legal boundary

This repository is intended for original project source, generated recompilation source that can be shared, build scripts, tests, and documentation.

**Do not commit proprietary Minecraft files or game data**, including `default.xex`, `default.xexp`, extracted assets, title updates, DLC, console binaries, or other copyrighted game content. Users must provide their own legally obtained game files locally. Do not upload private keys, credentials, or personal data.

## Disclaimer

This is an independent, experimental compatibility/recompilation project and is not affiliated with or endorsed by Microsoft or Mojang. Minecraft and Xbox are trademarks of their respective owners.


## Latest uploaded source package

The Stage 22 Windows source archive has been inspected; see [the archive inventory](docs/STAGE22_ARCHIVE_INVENTORY.md). It contains the Windows host project, runtime, tests, reports, third-party headers, and generated PPC source. Local `build/` outputs are excluded from source control. The complete source tree has **not yet been bulk-imported**; the generated PPC sources alone are about 130 MiB. Proprietary `default.xex` and `default.xexp` game files remain excluded from this public repository.
