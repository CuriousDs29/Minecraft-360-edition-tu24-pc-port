$ErrorActionPreference = "Stop"
if (-not $env:TU24_SOURCE_ROOT) { throw "TU24_SOURCE_ROOT is not set." }

$headerPath = Join-Path $env:TU24_SOURCE_ROOT "runtime/vulkan/vulkan_startup.h"
$sourcePath = Join-Path $env:TU24_SOURCE_ROOT "runtime/vulkan/vulkan_startup.cpp"
if (-not (Test-Path $headerPath) -or -not (Test-Path $sourcePath)) {
    throw "VulkanStartup header/source not found in TU24 source archive."
}

$header = [System.IO.File]::ReadAllText($headerPath).Replace("`r`n", "`n")
if (-not $header.Contains('#include "../gpu/xenos_draw_capture.h"')) {
    $includeAnchor = '#include "../gpu/xenos_render_backend.h"'
    if (-not $header.Contains($includeAnchor)) { throw "VulkanStartup header include anchor changed." }
    $header = $header.Replace($includeAnchor, $includeAnchor + "`r`n#include `"../gpu/xenos_draw_capture.h`"")
}
$declAnchor = "  uint64_t IgnoredXenosDrawCount() const noexcept;"
$decls = @"
  uint64_t CapturedXenosDrawCount() const noexcept;
  uint64_t DroppedXenosDrawCount() const noexcept;
  std::vector<CapturedXenosDraw> CapturedXenosDraws() const;
"@
$decls = $decls.Replace("`r`n", "`n")
if (-not $header.Contains("CapturedXenosDrawCount()")) {
    if (-not $header.Contains($declAnchor)) { throw "VulkanStartup draw-count declaration anchor changed." }
    $header = $header.Replace($declAnchor, $declAnchor + "`n" + $decls.TrimEnd())
}
[System.IO.File]::WriteAllText($headerPath, $header, [System.Text.UTF8Encoding]::new($false))

$source = [System.IO.File]::ReadAllText($sourcePath).Replace("`r`n", "`n")
if (-not $source.Contains("std::unique_ptr<XenosDrawCapture> draw_capture")) {
    $fieldAnchor = "  uint64_t ignored_draws = 0;"
    if (-not $source.Contains($fieldAnchor)) { throw "VulkanStartup Impl draw counter anchor changed." }
    $source = $source.Replace($fieldAnchor, $fieldAnchor + "`n  std::unique_ptr<XenosDrawCapture> draw_capture = std::make_unique<XenosDrawCapture>(1024);")
}

$oldDraw = @"
bool VulkanStartup::RecordXenosDraw(const XenosPipelineState&, const XenosDrawPacket&) {
  // Deliberately a safe placeholder: Xenos microcode, vertex fetch, textures,
  // and EDRAM have not yet been translated into Vulkan draw commands.
  ++impl_->ignored_draws;
  return impl_->frame_started;
}
"@
$oldDraw = $oldDraw.Replace("`r`n", "`n")
$newDraw = @"
bool VulkanStartup::RecordXenosDraw(const XenosPipelineState& state, const XenosDrawPacket& draw) {
  // Preserve raw PM4 payload and normalized state for the next translation
  // stage. This is capture only; it does not submit Vulkan draw commands.
  impl_->draw_capture->Record(state, draw);
  ++impl_->ignored_draws;
  return impl_->frame_started;
}
"@
$newDraw = $newDraw.Replace("`r`n", "`n")
if ($source.Contains($oldDraw)) {
    $source = $source.Replace($oldDraw, $newDraw)
} elseif (-not $source.Contains("impl_->draw_capture->Record(state, draw)")) {
    throw "VulkanStartup RecordXenosDraw body changed."
}

$getter = "uint64_t VulkanStartup::IgnoredXenosDrawCount() const noexcept { return impl_->ignored_draws; }"
$extra = @"
uint64_t VulkanStartup::CapturedXenosDrawCount() const noexcept { return impl_->draw_capture->Size(); }
uint64_t VulkanStartup::DroppedXenosDrawCount() const noexcept { return impl_->draw_capture->DroppedCount(); }
std::vector<CapturedXenosDraw> VulkanStartup::CapturedXenosDraws() const { return impl_->draw_capture->Snapshot(); }
"@
$extra = $extra.Replace("`r`n", "`n")
if (-not $source.Contains("CapturedXenosDrawCount()")) {
    if (-not $source.Contains($getter)) { throw "VulkanStartup draw-count implementation anchor changed." }
    $source = $source.Replace($getter, $getter + "`n" + $extra.TrimEnd())
}
[System.IO.File]::WriteAllText($sourcePath, $source, [System.Text.UTF8Encoding]::new($false))
Write-Host "Integrated bounded Xenos draw capture into VulkanStartup."
