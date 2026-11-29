# Stage 18 — Xenos pipeline snapshot and Vulkan bridge

This overlay adds a draw-time normalized snapshot of selected Xenos fixed-function state and forwards it, with the original PM4 draw packet, through a Vulkan renderer adapter boundary.

Implemented: primitive/source/index mode and count; depth/stencil enable and compare; color/alpha blend factors and operations; color write mask; alpha test; raw raster and clip controls; viewport transform; shader program/control registers; EDRAM mode register. Unknown semantics remain as raw values.

The Vulkan adapter expects a concrete VulkanCommandRecorder to own VkDevice, command buffers, pipeline/descriptor caches, render targets, and swapchain. The environment used for this stage had no Vulkan SDK, so this is a tested renderer connection interface, not a compiled Vulkan device/pipeline implementation or visible game frame.

The test proves nested indirect-buffer register writes reach the snapshot passed to the Vulkan adapter, and swap reaches presentation. Shader microcode translation, vertex fetch, texture descriptors/sampling, EDRAM emulation, rasterization, and actual Vulkan resource creation remain unfinished. Not a playable Windows EXE.
