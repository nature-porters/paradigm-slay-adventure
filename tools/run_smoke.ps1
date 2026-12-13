# =============================================================================
# 冒烟测试：编译并运行 tests/smoke_main.cpp
# 作用：验证伤害公式、护盾、中毒、随机数四条基础规则
# 用法：
#   powershell -ExecutionPolicy Bypass -File tools\run_smoke.ps1
# =============================================================================

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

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

$vcvars = Find-VcVars
$clInPath = Get-Command cl -ErrorAction SilentlyContinue
if (-not $clInPath -and -not $vcvars) {
  Write-Host "[X ] 找不到编译器 cl" -ForegroundColor Red
  Write-Host "      -> 安装 VS 2022（勾选 C++ 桌面开发），或用 Developer PowerShell 运行" -ForegroundColor Yellow
  exit 1
}

$buildDir = Join-Path $root "build"
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

if ($clInPath) {
  Push-Location $root
  & cl /nologo /std:c++17 /EHsc /W4 /utf-8 /I Classes /I third_party tests\smoke_main.cpp /Fo:build\ /Fe:build\smoke.exe
  $code = $LASTEXITCODE
  Pop-Location
} else {
  $cmd = "call `"$vcvars`" >nul 2>&1 && cd /d `"$root`" && cl /nologo /std:c++17 /EHsc /W4 /utf-8 /I Classes /I third_party tests\smoke_main.cpp /Fo:build\ /Fe:build\smoke.exe"
  cmd /c $cmd
  $code = $LASTEXITCODE
}

if ($code -ne 0) {
  Write-Host "[X ] 编译失败，把上面的错误完整发给组里" -ForegroundColor Red
  exit 1
}

Write-Host ""
& (Join-Path $buildDir "smoke.exe")
$run = $LASTEXITCODE
Write-Host ""
if ($run -eq 0) {
  Write-Host "[OK] 冒烟测试通过" -ForegroundColor Green
  Write-Host "下一步：建 Git 仓库（见 docs/14-零基础操作手册.md 第 4 节）"
  exit 0
} else {
  Write-Host "[X ] 测试没通过，看上面的 [X] 行" -ForegroundColor Red
  exit 1
}
