# =============================================================================
# 验证 nlohmann/json 已就位：编译并运行 tests/json_smoke_test.cpp
# 用法：
#   powershell -ExecutionPolicy Bypass -File tools\run_json_test.ps1
# =============================================================================

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$header = Join-Path $root "third_party\nlohmann_json\json.hpp"

if (-not (Test-Path $header)) {
  Write-Host "[X ] 还没有 third_party\nlohmann_json\json.hpp" -ForegroundColor Red
  Write-Host "     先运行：powershell -ExecutionPolicy Bypass -File tools\fetch_json.ps1" -ForegroundColor Yellow
  exit 1
}

function Find-VcVars {
  $candidates = @()
  $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
  if (Test-Path $vswhere) {
    $p = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($p) { $candidates += (Join-Path $p "VC\Auxiliary\Build\vcvars64.bat") }
  }
  $candidates += @(
    "${env:ProgramFiles}\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat",
    "${env:ProgramFiles}\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat",
    "${env:ProgramFiles}\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
  )
  foreach ($c in $candidates) { if (Test-Path $c) { return $c } }
  return $null
}

$buildDir = Join-Path $root "build"
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

$vcvars = Find-VcVars
$clInPath = Get-Command cl -ErrorAction SilentlyContinue
$clArgs = "/nologo /std:c++17 /EHsc /W4 /utf-8 /I Classes /I third_party tests\json_smoke_test.cpp /Fo:build\ /Fe:build\json_smoke_test.exe"

if ($clInPath) {
  Push-Location $root
  cmd /c "cl $clArgs"
  $code = $LASTEXITCODE
  Pop-Location
} elseif ($vcvars) {
  $cmd = "call `"$vcvars`" >nul 2>&1 && cd /d `"$root`" && cl $clArgs"
  cmd /c $cmd
  $code = $LASTEXITCODE
} else {
  Write-Host "[X ] 找不到编译器 cl" -ForegroundColor Red
  exit 1
}

if ($code -ne 0) {
  Write-Host "[X ] 编译失败" -ForegroundColor Red
  exit 1
}

Write-Host ""
& (Join-Path $buildDir "json_smoke_test.exe")
$run = $LASTEXITCODE
Write-Host ""
if ($run -eq 0) {
  Write-Host "[OK] JSON 库可用" -ForegroundColor Green
  Write-Host "下一步：git add third_party/nlohmann_json/json.hpp 并提交。"
  exit 0
}
Write-Host "[X ] 测试没通过" -ForegroundColor Red
exit 1
