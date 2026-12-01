# Project status

Last updated: 2026-12-01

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

## Test evidence and caveats

The milestones above reflect the tests and build outputs recorded during development. A passing smoke test validates only the specific subsystem exercised; it is not evidence that the full game boots.
