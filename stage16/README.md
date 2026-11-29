Stage 16 — bounded Xenos indirect-buffer execution

This folder contains the Stage 16 command-stream executor source and test script. It builds on the Stage 15 guest GPU memory and Stage 14 PM4 processor files in the compatibility archive already stored in this repository.

The executor supports PM4 INDIRECT_BUFFER (0x3F) and INDIRECT_BUFFER_PFD (0x37), validates the two-dword packet payload and 20-bit dword count, resolves guest addresses through GuestGpuMemory, and limits nesting depth, per-buffer bytes, total bytes, and active-buffer cycles. Callbacks are propagated into nested command buffers.

To run the test, place the Stage 16 files over the Stage 15 source tree and run ./runtime/gpu/test_stage16.sh.

This is CPU-side PM4 command execution only. It is not a GPU renderer and is not connected to Minecraft Vd* imports or Windows game startup.
