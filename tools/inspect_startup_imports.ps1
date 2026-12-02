param(
    [Parameter(Mandatory = $true)]
    [string]$SourceRoot
)

$ErrorActionPreference = "Stop"
$targets = @(
    "XexCheckExecutablePrivilege",
    "XGetAVPack",
    "ExGetXConfigSetting"
)

$roots = @(
    (Join-Path $SourceRoot "runtime/kernel"),
    (Join-Path $SourceRoot "generated_cpp"),
    (Join-Path $SourceRoot "headers")
) | Where-Object { Test-Path $_ }

foreach ($root in $roots) {
    Write-Host ""
    Write-Host "========== SEARCH ROOT: $root =========="
    $files = Get-ChildItem -LiteralPath $root -Recurse -File -Include *.cpp,*.h,*.hpp
    foreach ($file in $files) {
        $lines = [System.IO.File]::ReadAllLines($file.FullName)
        for ($i = 0; $i -lt $lines.Length; $i++) {
            foreach ($name in $targets) {
                if ($lines[$i].IndexOf($name, [System.StringComparison]::OrdinalIgnoreCase) -ge 0) {
                    $start = [Math]::Max(0, $i - 40)
                    $end = [Math]::Min($lines.Length - 1, $i + 40)
                    Write-Host ""
                    Write-Host ("--- {0}:{1} [{2}] ---" -f $file.FullName, ($i + 1), $name)
                    for ($j = $start; $j -le $end; $j++) {
                        Write-Host ("{0,6}: {1}" -f ($j + 1), $lines[$j])
                    }
                }
            }
        }
    }
}
