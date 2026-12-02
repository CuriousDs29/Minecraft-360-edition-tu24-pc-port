$ErrorActionPreference = "Stop"
if (-not $env:TU24_SOURCE_ROOT) { throw "TU24_SOURCE_ROOT is not set." }

function Read-Text([string]$path) {
    if (-not (Test-Path $path)) { throw "Required TU24 source file not found: $path" }
    return [System.IO.File]::ReadAllText($path).Replace("`r`n", "`n")
}
function Write-Text([string]$path, [string]$text) {
    [System.IO.File]::WriteAllText($path, $text, [System.Text.UTF8Encoding]::new($false))
}

# Pass the Xenos PM4 callbacks through the guest command-ring runtime.
$gpuHeader = Join-Path $env:TU24_SOURCE_ROOT "runtime/gpu/xenos_graphics_runtime.h"
$gpuSource = Join-Path $env:TU24_SOURCE_ROOT "runtime/gpu/xenos_graphics_runtime.cpp"
$h = Read-Text $gpuHeader
$old = "uint32_t size_log2) noexcept;"
$new = "uint32_t size_log2, Pm4Processor::Callbacks callbacks = {}) noexcept;"
if ($h.Contains($old)) { $h = $h.Replace($old, $new) }
elseif (-not $h.Contains("Pm4Processor::Callbacks callbacks")) { throw "GraphicsRuntime Initialize declaration changed." }
Write-Text $gpuHeader $h

$s = Read-Text $gpuSource
$old = "uint32_t size_log2) noexcept {"
$new = "uint32_t size_log2, Pm4Processor::Callbacks callbacks) noexcept {"
if ($s.Contains($old)) { $s = $s.Replace($old, $new) }
elseif (-not $s.Contains("Pm4Processor::Callbacks callbacks")) { throw "GraphicsRuntime Initialize definition changed." }
$s = $s.Replace("#include <limits>", "#include <limits>`n#include <utility>")
$s = $s.Replace("executor_ = std::make_unique<CommandStreamExecutor>(memory_);",
                "executor_ = std::make_unique<CommandStreamExecutor>(memory_, std::move(callbacks));")
Write-Text $gpuSource $s

# Expose one host-side callback setter to the title's VdInitializeRingBuffer path.
$kernelHeader = Join-Path $env:TU24_SOURCE_ROOT "runtime/kernel/xbox360_kernel_runtime.h"
$kernelSource = Join-Path $env:TU24_SOURCE_ROOT "runtime/kernel/xbox360_kernel_runtime.cpp"
$kh = Read-Text $kernelHeader
if (-not $kh.Contains('#include "xenos_pm4_processor.h"')) {
    $includeAnchor = "#include <cstddef>"
    if (-not $kh.Contains($includeAnchor)) { throw "Kernel runtime include anchor changed." }
    $kh = $kh.Replace($includeAnchor, $includeAnchor + "`n#include ""xenos_pm4_processor.h""")
}
$declAnchor = "void record_unimplemented_import(const char* name) noexcept;"
if (-not $kh.Contains($declAnchor)) {
    $declAnchor = "void record_unimplemented_import(const char* name, const ::PPCContext& ctx) noexcept;"
}
$decl = $declAnchor + "`nvoid set_graphics_callbacks(xenos::Pm4Processor::Callbacks callbacks);"
if (-not $kh.Contains("set_graphics_callbacks(")) {
    if (-not $kh.Contains($declAnchor)) { throw "Kernel runtime declaration anchor changed." }
    $kh = $kh.Replace($declAnchor, $decl)
}
Write-Text $kernelHeader $kh

$ks = Read-Text $kernelSource
$globalAnchor = "xenos::GraphicsRuntime g_graphics_runtime;"
if (-not $ks.Contains("xenos::Pm4Processor::Callbacks g_graphics_callbacks;")) {
    if (-not $ks.Contains($globalAnchor)) { throw "Kernel graphics runtime global anchor changed." }
    $ks = $ks.Replace($globalAnchor, $globalAnchor + "`nxenos::Pm4Processor::Callbacks g_graphics_callbacks;")
}
$setterAnchor = "bool g_display_engines_initialized = false;`n}"
$setter = $setterAnchor + @"

void set_graphics_callbacks(xenos::Pm4Processor::Callbacks callbacks) {
    std::lock_guard<std::mutex> lock(g_display_mutex);
    g_graphics_callbacks = std::move(callbacks);
}
"@
if (-not $ks.Contains("void set_graphics_callbacks(")) {
    if (-not $ks.Contains($setterAnchor)) { throw "Kernel graphics callback setter anchor changed." }
    $ks = $ks.Replace($setterAnchor, $setter)
}
$oldRing = @"
void __imp__VdInitializeRingBuffer(PPCContext& ctx, uint8_t* base) {
    // XDK ABI: r3 = guest physical ring address, r4 = log2(size) - 3.
    (void)g_graphics_runtime.Initialize(base, ctx.r3.u32, ctx.r4.u32);
}
"@
$newRing = @"
void __imp__VdInitializeRingBuffer(PPCContext& ctx, uint8_t* base) {
    // XDK ABI: r3 = guest physical ring address, r4 = log2(size) - 3.
    xenos::Pm4Processor::Callbacks callbacks;
    {
        std::lock_guard<std::mutex> lock(g_display_mutex);
        callbacks = g_graphics_callbacks;
    }
    (void)g_graphics_runtime.Initialize(base, ctx.r3.u32, ctx.r4.u32, std::move(callbacks));
}
"@
if ($ks.Contains($oldRing)) { $ks = $ks.Replace($oldRing, $newRing) }
elseif (-not $ks.Contains("g_graphics_runtime.Initialize(base, ctx.r3.u32, ctx.r4.u32, std::move(callbacks))")) {
    throw "VdInitializeRingBuffer implementation anchor changed."
}
$oldSwap = @"
void __imp__VdSwap(PPCContext& ctx, uint8_t*) {
    // Stage 19 observes the title's swap boundary. Actual front-buffer fetch
    // decoding and swap-packet construction remain a later graphics stage.
    std::lock_guard<std::mutex> lock(g_display_mutex);
    ++g_present_count;
    ctx.r3.u32 = STATUS_SUCCESS;
}
"@
$newSwap = @"
void __imp__VdSwap(PPCContext& ctx, uint8_t*) {
    xenos::Pm4Processor::Callbacks callbacks;
    {
        std::lock_guard<std::mutex> lock(g_display_mutex);
        ++g_present_count;
        callbacks = g_graphics_callbacks;
    }
    if (callbacks.swap && !callbacks.swap()) {
        ctx.r3.u32 = STATUS_NOT_SUPPORTED;
        return;
    }
    ctx.r3.u32 = STATUS_SUCCESS;
}
"@
if ($ks.Contains($oldSwap)) { $ks = $ks.Replace($oldSwap, $newSwap) }
elseif (-not $ks.Contains("callbacks.swap && !callbacks.swap()")) { throw "VdSwap implementation anchor changed." }
$ks = $ks.Replace("#include <thread>", "#include <thread>`n#include <utility>")
Write-Text $kernelSource $ks

# Start a Vulkan frame lazily before the first Xenos draw and present on swap.
$renderHeader = Join-Path $env:TU24_SOURCE_ROOT "runtime/gpu/xenos_render_backend.h"
$renderSource = Join-Path $env:TU24_SOURCE_ROOT "runtime/gpu/xenos_render_backend.cpp"
$rh = Read-Text $renderHeader
$oldBegin = "  bool BeginFrame() { return backend_.BeginFrame(); }"
$newBegin = "  bool BeginFrame();"
if ($rh.Contains($oldBegin)) { $rh = $rh.Replace($oldBegin, $newBegin) }
$memberAnchor = "  std::shared_ptr<XenosRegisterState> registers_;"
if (-not $rh.Contains("bool frame_started_")) {
    if (-not $rh.Contains($memberAnchor)) { throw "XenosRenderBridge member anchor changed." }
    $rh = $rh.Replace($memberAnchor, $memberAnchor + "`n  bool frame_started_ = false;")
}
Write-Text $renderHeader $rh

$rs = Read-Text $renderSource
$oldCallbacks = @"
Pm4Processor::Callbacks XenosRenderBridge::MakeCallbacks() {
  Pm4Processor::Callbacks callbacks;
  callbacks.draw = [this](uint32_t opcode,
                          std::span<const uint32_t> payload) {
    const XenosPipelineState state = XenosPipelineState::Capture(*registers_);
    return backend_.Draw(state, XenosDrawPacket{opcode, payload});
  };
  callbacks.swap = [this]() { return backend_.Present(); };
  return callbacks;
}
"@
$newCallbacks = @"
bool XenosRenderBridge::BeginFrame() {
  if (frame_started_) return true;
  frame_started_ = backend_.BeginFrame();
  return frame_started_;
}

Pm4Processor::Callbacks XenosRenderBridge::MakeCallbacks() {
  Pm4Processor::Callbacks callbacks;
  callbacks.draw = [this](uint32_t opcode,
                          std::span<const uint32_t> payload) {
    if (!BeginFrame()) return false;
    const XenosPipelineState state = XenosPipelineState::Capture(*registers_);
    return backend_.Draw(state, XenosDrawPacket{opcode, payload});
  };
  callbacks.swap = [this]() {
    if (!BeginFrame()) return false;
    const bool presented = backend_.Present();
    frame_started_ = false;
    return presented;
  };
  return callbacks;
}
"@
if ($rs.Contains($oldCallbacks)) { $rs = $rs.Replace($oldCallbacks, $newCallbacks) }
elseif (-not $rs.Contains("bool XenosRenderBridge::BeginFrame()")) { throw "XenosRenderBridge callback implementation changed." }
Write-Text $renderSource $rs

Write-Host "Connected the guest PM4 ring to the Vulkan draw-capture callbacks."
