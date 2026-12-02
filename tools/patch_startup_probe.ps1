$ErrorActionPreference = "Stop"
if (-not $env:TU24_SOURCE_ROOT) { throw "TU24_SOURCE_ROOT is not set." }

# In the generated PPC source this helper is emitted as a weak alias on ELF.
# clang-cl targets COFF/MSVC, where PPC_WEAK_FUNC expands to an ordinary
# function and would collide with the probe's deliberate strong override.
$generated = Join-Path $env:TU24_SOURCE_ROOT "generated_cpp/ppc_recomp.29.cpp"
if (-not (Test-Path $generated)) { throw "Expected generated PPC source was not found: $generated" }
$source = [System.IO.File]::ReadAllText($generated)
$pattern = '(?m)^__attribute__\(\(alias\("__imp__sub_82346048"\)\)\)\s*PPC_WEAK_FUNC\(sub_82346048\);\r?\n'
if ($source -match $pattern) {
    $source = [System.Text.RegularExpressions.Regex]::Replace($source, $pattern, "", 1)
    [System.IO.File]::WriteAllText($generated, $source, [System.Text.UTF8Encoding]::new($false))
    Write-Host "Removed the generated weak alias so the startup probe can supply the process-heap bridge."
} elseif ($source.Contains("PPC_WEAK_FUNC(sub_82346048)")) {
    throw "The generated heap alias exists but its expected source pattern changed."
} else {
    Write-Host "Generated heap alias already absent; no patch required."
}
