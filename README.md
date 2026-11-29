# Minecraft TU24 — Xbox 360 Edition PC port

Development repository for the TU24 compatibility and graphics runtime work.

## Development stages
- Stage 14: PM4 parser foundation.
- Stage 15: guest GPU memory and ring-buffer foundation.
- [Stage 16 source overlay](stage16/README.md): bounded PM4 indirect-buffer execution, recursive command lists, guest-memory bounds, nesting/byte/cycle guards.
- [Stage 17 notes](stage17/README.md): persistent Xenos register file, revision/dirty tracking, and register-bank classification. Complete source archive is in the ChatGPT file library.
- [Stage 18 Vulkan bridge](stage18/README.md): selected fixed-function pipeline snapshot and draw/swap forwarding to a Vulkan renderer adapter. Complete source archive is in the ChatGPT file library.

## Important status
This remains a research/runtime foundation, not a playable Windows port. The
Stage 18 Vulkan adapter is an integration boundary tested with a fake recorder;
no concrete VkDevice/VkPipeline, shader translation, texture sampling, EDRAM
emulation, Minecraft startup, or Windows EXE has been verified.
