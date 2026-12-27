# =============================================================================
# 用 CMake + CTest 跑全部测试目标
# 用法：powershell -ExecutionPolicy Bypass -File tools\run_ctest.ps1
# =============================================================================
$ErrorActionPreference = 'Continue'
$root = Split-Path -Parent $PSScriptRoot
Push-Location $root

cmake -S . -B build_ctest -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE -ne 0) { Pop-Location; exit 1 }

cmake --build build_ctest --config Debug
if ($LASTEXITCODE -ne 0) { Pop-Location; exit 1 }

ctest --test-dir build_ctest -C Debug --output-on-failure
$code = $LASTEXITCODE
Pop-Location
exit $code