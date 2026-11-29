# Stage 17 — persistent Xenos register state

The Stage 17 package adds a shared XenosRegisterState to the PM4 processor and
command-stream executor. It tracks register values, monotonically increasing
revision, dirty registers, dirty-range extraction, and coarse register-bank
classification (general, context, ALU constants, fetch constants, boolean
constants, loop constants). The same state object is shared across nested
indirect buffers and subsequent ring-buffer drains.

The implementation and full compatibility tree are in the Stage 17 package
saved in the ChatGPT file library. Stage 16 source overlays are in ../stage16/.

Validation performed locally:
- Stage 14 PM4 parser test passed.
- Stage 15 GPU memory/ring test passed.
- Stage 16 nested indirect-buffer test passed.
- Stage 17 changes are covered by the Stage 14 and Stage 16 tests after
  rebuilding them against the updated PM4 and command-stream source.

Limitations: this is a tracked register file, not hardware-accurate modeling
of every Xenos register side effect, pipeline state, shader execution, texture
sampling, EDRAM, or a complete renderer. It does not yet launch Minecraft or
produce a Windows EXE.
