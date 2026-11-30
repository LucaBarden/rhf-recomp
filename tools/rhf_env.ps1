# Puts the project's portable toolchain (toolchain/: MinGW GCC, Ninja, nodtool) first on PATH and selects
# Rhythm Heaven Fever as the game for the recompiler and CMake. Dot-source it in each new PowerShell:
#
#     . .\tools\rhf_env.ps1
$root = Split-Path -Parent $PSScriptRoot
$toolchain = Join-Path $root 'toolchain'
$paths = @(
    (Join-Path $toolchain 'mingw\MinGW\bin'),
    (Join-Path $toolchain 'ninja'),
    (Join-Path $toolchain 'nodtool')
)
foreach ($path in $paths) {
    if (-not (Test-Path $path)) { Write-Warning "missing $path" }
}
$env:PATH = ($paths -join ';') + ';' + $env:PATH
$env:WP_GAME = 'rhf'
Write-Host "WP_GAME=rhf; g++ $(& g++ -dumpfullversion), ninja $(& ninja --version), $(& nodtool --version)"
