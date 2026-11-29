# Minecraft TU24 — Xbox 360 Edition PC port

Development repository for the TU24 compatibility and graphics runtime work.

## Development stages
- Existing compatibility archives: Stage 14 PM4 foundation and Stage 15 GPU memory/ring foundation.
- [Stage 16 source overlay](stage16/README.md): bounded PM4 indirect-buffer execution, recursive command lists, guest-memory bounds, nesting/byte/cycle guards, and regression test.
- [Stage 17 notes](stage17/README.md): persistent register file, revision/dirty tracking, and register-bank classification. The complete Stage 17 source package is saved in the ChatGPT file library.

## Important status
This is still a research/runtime foundation, not a playable Windows port. No
Minecraft title startup, hardware-accurate Xenos pipeline, shader translation,
texture/EDRAM path, finished Vulkan/D3D12 renderer, or Windows EXE has been
verified.
