# Project status

Last updated: 2026-12-02

## Verified milestones

- The Windows CMake/NMake project compiled successfully and produced:
  - `build/TU24_Windows_Port.exe`
  - `build/TU24_PE_Image_Check.exe`
- The PE image checker successfully mapped the extracted Xbox PowerPC image into a reserved 4 GiB guest address space. It reported:
  - Image base: `0x82000000`
  - Image size: `0x00B44400`
  - Entry point: `0x82341E10`
  - PPC lookup table installed.
- The Windows Vulkan/SDL2 host window starts and remains open. At present it displays a black/empty window; this is a host-loop test, not Minecraft rendering.
- The current Vulkan renderer does not implement Xbox 360 Xenos command processing or draw-packet translation.

## Not yet achieved

- Executing the TU24 PowerPC entry point as a working game.
- Complete XEX/PE section loading, relocations, and import resolution.
- Complete Xbox 360 kernel and XAM compatibility.
- Full guest thread startup, TLS, scheduler, and runtime initialization.
- Asset loading from the user's own game data.
- Xenos GPU rendering, audio, and controller/input support.
- Minecraft title screen or playable gameplay on Windows.

## Important file distinction

The file named `default.exe` produced by the XexTool base-image operation is an extracted Xbox PowerPC PE image with a misleading Windows-style extension. It is **not** a native Windows executable. The host-side `TU24_Windows_Port.exe` is a Windows executable, but currently only runs the scaffold/host integration.

## Next engineering priorities

1. Consolidate the current Stage22 Windows project source and its build instructions into this repository.
2. Add repeatable automated tests for the PE loader and PPC dispatch/memory layer.
3. Complete and validate the XEX image loader, relocation handling, and import binding.
4. Establish a safe guest startup path before attempting the game's entry point.
5. Implement and test the required kernel/runtime APIs incrementally.
6. Add Xenos graphics translation and asset/audio/input support.


## Stage 26 — direct XEX startup probe (2026-12-02)

The Stage 25 source in the user's Library was built locally with Clang 17 on Linux x86-64. All 164 generated PPC translation units compiled, and all 9 CTest checks passed (five Xenos tests, startup-import test, Stage 24 runtime test, generated CRT callback-list test, and synthetic XEX flat-image loader test).

The user's actual `default.xex` was inspected and loaded directly. Its XEX2 metadata matches the generated build: image base `0x82000000`, image span `0x2330000`, and entry point `0x82341E10`. The XEX payload is a flat basefile image beginning at data offset `0x5000`; loading it as a conventional PE using section raw-file offsets corrupts guest data. A new `GuestImage::LoadXexImage()` validates the XEX metadata and maps the flat payload correctly.

The startup probe now enters `_xstart` and passes the previous CRT callback-list failure. A probe-only heap allocation shim and a minimal shared page at `0x67000000` let it proceed further. The next observed failure is an invalid resource/service object pointer (`0x111F0DFE`) in `sub_82288BF8`, after `sub_8228AF60`. This points to missing Xbox XAM/process resource-manager initialization; it is not a playable boot.


A further local-only diagnostic experiment supplied a synthetic resource object for `sub_8228AF60` (not committed to the repository). That allowed the probe to pass `sub_82288BF8` and reach `sub_8242C518`. It then faulted while dereferencing guest address `0x0061005C`, read from a title global that appears to be a module/resource registration list supplied or initialized by the Xbox process environment. This confirms that more than the basic heap and CRT state is needed before normal title startup.

The Stage 26 source handoff is available in the conversation as `TU24_Stage26_XEX_Startup_Probe.zip`. It does not include the user's XEX or any game assets. The repository now also contains `runtime/loader/xbox360_pe_loader.cpp`, a Windows XEX metadata checker, and a synthetic XEX loader CTest target.


## Stage 27 — Xenos draw-packet capture foundation

The Windows build overlay now adds a bounded, thread-safe capture queue at the Vulkan recorder boundary. Each captured entry preserves the normalized `XenosPipelineState`, PM4 opcode, and raw draw-packet payload; the queue exposes snapshots and reports dropped entries when its fixed capacity is exceeded. `VulkanStartup::RecordXenosDraw` records packets instead of discarding their payload, while still reporting them as not rendered. A unit test verifies payload ownership, sequence ordering, and bounded-queue eviction. The full local CTest suite now passes 10/10.

This is a graphics instrumentation milestone only. It does not translate Xenos shaders, vertex/index fetch, textures, EDRAM, or submit Minecraft geometry to Vulkan. The Windows CI workflow applies the overlay to the downloaded Stage 20 source before compiling.

## Current graphics status

The Xenos ring/PM4/register-state tests pass, and `VulkanStartup::RecordXenosDraw()` now preserves PM4 payloads and normalized state in a bounded capture queue. Draw packets are still not rendered. Xenos shader microcode, vertex fetch, textures, EDRAM targets/resolves, and actual Minecraft geometry submission are still unimplemented. The Vulkan window remains a smoke test.

## Test evidence and caveats

The milestones above reflect the tests and build outputs recorded during development. A passing smoke test validates only the specific subsystem exercised; it is not evidence that the full game boots.

## Stage 20 source audit — 2026-12-02

The Stage 20 release archive is the source of the current Windows integration workflow. Its own reports say the generated title contains 164 `ppc_recomp.N.cpp` units plus `ppc_func_mapping.cpp`; the Linux Clang compilation report says these compiled, but leaves 310 distinct external symbols unresolved after a relocatable link. The report explicitly says this is not a final executable.

The same archive's Stage 19 notes describe a bounded guest ring buffer and PM4/register-state parser. The Stage 20 notes explicitly say the Vulkan recorder currently counts and ignores Xenos draw packets. Therefore, current work must not treat the PM4 parser as a working renderer.

The archive's `headers/ppc_config.h` sets `PPC_IMAGE_BASE=0x82000000` and `PPC_IMAGE_SIZE=0x2330000`. The user's previously inspected XEX/PE image check reported a mapped image size of `0x00B44400`. These are different reported extents and must be reconciled against the exact XEX image and generated mapping before executing the generated title code. The image size may represent a broader generated guest allocation, so this is an audit item—not yet proof of a wrong game build.

## Current Windows integration attempt

- Added top-level CMake integration to compile generated title code, the existing kernel compatibility sources, Xenos PM4/runtime sources, and the Vulkan startup target.
- Added a Windows GitHub Actions workflow that downloads the Stage 20 source release and builds the integration targets.
- Workflow run: https://github.com/CuriousDs29/Minecraft-360-edition-tu24-pc-port/actions/runs/46835781624
- Do not mark the integration build complete until the Windows job succeeds and the artifact is present.

## XEX BSS zero-fill correction — 2026-12-02

A local startup probe using the user's actual `default.xex` exposed a loader issue: after mapping the XEX flat payload by guest RVA, bytes in the embedded PE `.data` section's `VirtualSize - SizeOfRawData` tail were being copied as if initialized. Those bytes included unrelated payload data where zero-initialized global pointers/counters are expected. The loader now keeps the flat-RVA mapping but zero-fills each section's uninitialized tail using the embedded PE section table. The synthetic XEX CTest now plants nonzero bytes in a BSS tail and verifies that the loader clears them while preserving initialized bytes.

With this correction in the local Stage 25 startup probe, the previous fault at guest address `0x0061005C` no longer occurs and startup proceeds into additional title heap constructors. The next blocker is incomplete Xbox heap/free-list initialization in the probe shim; the later heap experiments are local diagnostics only and are not treated as a completed kernel implementation. No title screen or playable game has been reached.


## Stage 28 — Windows startup probe integration

- Added `runtime/loader/startup_entry_smoke_test.cpp`, a direct XEX2 flat-image startup probe based on the Stage 26 diagnostic harness.
- Added `TU24_Startup_Entry_Check.exe` to the top-level CMake integration and Windows artifact checks.
- The probe initializes only the observed CRT callback-list sentinel, a minimal critical-section structure, guest stack/TLS, and a temporary host-backed process-heap bridge; it verifies the three known startup thunk mappings before invoking the generated `_xstart`.
- The probe is diagnostic only. The known Stage 26 run proceeds into title startup but stops on incomplete Xbox XAM/process resource-manager initialization. This work does not claim successful game boot.
- A Windows-safe source patch removes the generated PPC weak alias for `sub_82346048` so the probe's process-heap override does not collide under the MSVC/COFF ABI.
- The Vulkan startup target now exports its GPU include path so the smoke executable can compile the draw-capture interface.
- Windows CI runs and verifies the startup-probe executable as part of the integration artifact. Awaiting the latest Windows run before marking the milestone built.



## Windows CI verification — 2026-12-02

The Windows runner compiled the TU24 generated title objects, host runtime, XEX loader, and XEX loader test executable. The `tu24_xex_loader_flat_image` CTest passed, including the new BSS zero-fill regression check. The overall job then stopped because the patched Vulkan startup header included the draw-capture header without its `../gpu/` relative path; the patch script now uses the correct relative include and the workflow now stops immediately on build/test failures. A fresh Windows CI run is pending. The Xenos draw-capture CTest did not run in the failed attempt because the Vulkan target failed before the test executable was linked.


## Stage 29 — XEX BSS pointer audit

A direct audit of the Stage 26 handoff archive found that its bundled `LoadXexImage()` copied the flat XEX payload but did not contain the BSS-tail zero-fill described in its handoff notes. The current repository loader does contain that correction. Testing the current zero-fill rule against the user's `default.xex` showed that guest address `0x829D56CC` contains `0x111F0DFE` in the raw flat payload but becomes `0x00000000` after mapping, because it lies in the embedded PE `.data` section's `VirtualSize - SizeOfRawData` tail. The earlier startup fault reported the same `0x111F0DFE` value after `sub_8228AF60`.


The same BSS-tail audit also inspected `sub_82164DF0`: it treats the nearby guest address `0x82980974` as a zero-initialized object field and assigns it a counter value when the field is zero. The UTF-16-looking bytes present there in the raw flat payload are therefore not reliable initialized string data. This independently supports zeroing the section's BSS tail rather than preserving every trailing payload byte.

This makes the prior “missing resource-manager object” diagnosis premature: the invalid pointer may have been stale bytes from an uninitialized BSS region. The direct startup probe must be rerun with the repository's corrected loader before selecting further XAM/process APIs. The synthetic loader test already verifies BSS-tail zero-fill; no successful full `_xstart` run is claimed yet.


## Stage 30 — guest GPU ring to Vulkan capture wiring

- Added callback injection to `GraphicsRuntime`, allowing the title's PM4 ring to forward draw and swap packets to a host renderer.
- Added a kernel callback setter; `VdInitializeRingBuffer` passes the callbacks into the command-stream executor, and `VdSwap` reaches the renderer's swap callback.
- Updated `XenosRenderBridge` to begin frames lazily before the first draw and to reset frame state after presentation.
- The startup diagnostic now initializes `VulkanStartup`, attaches the bridge before invoking `_xstart`, and writes captured draw opcodes/payloads to `tu24_xenos_draws.txt` if the entry point returns.
- Added a bridge lifecycle test covering begin/draw/present ordering.
- Added Windows Clang ABI helpers for `roundevenf`, `__truncsfhf2`, and `__extendhfsf2`, plus tests for ties-to-even and IEEE-754 half conversion. The Windows link previously failed on the first two symbols.
- These changes establish command routing and diagnostics only. No Xenos-to-Vulkan shader, vertex, texture, or EDRAM translation is implemented, and the title has not yet been demonstrated rendering on Windows.
- Latest Windows CI run is pending; mark this stage validated only after its compile and tests pass.

