$ErrorActionPreference = "Stop"
if (-not $env:TU24_SOURCE_ROOT) { throw "TU24_SOURCE_ROOT is not set." }

$kernel = Join-Path $env:TU24_SOURCE_ROOT "runtime/kernel/xbox360_kernel_runtime.cpp"
if (-not (Test-Path $kernel)) { throw "Kernel runtime source was not found: $kernel" }

$source = [System.IO.File]::ReadAllText($kernel)
if (-not $source.Contains("#include <chrono>")) {
    $source = $source.Replace("#include <algorithm>", "#include <algorithm>`r`n#include <chrono>")
}

$old = "const auto system_time = std::filesystem::file_time_type::clock::to_sys(value);"
$new = "const auto system_time = std::chrono::time_point_cast<std::chrono::system_clock::duration>(std::chrono::system_clock::now() + (value - std::filesystem::file_time_type::clock::now()));"

if ($source.Contains($old)) {
    $source = $source.Replace($old, $new)
} elseif (-not $source.Contains($new)) {
    throw "Could not find the known file_time_type::clock::to_sys call to patch."
}

[System.IO.File]::WriteAllText($kernel, $source, [System.Text.UTF8Encoding]::new($false))
Write-Host "Applied Windows Clang/MSVC STL compatibility patch to xbox360_kernel_runtime.cpp."
