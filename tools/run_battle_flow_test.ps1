# =============================================================================
# 编译并运行 A 的端到端战斗测试
# 用 tests/stubs_cards.cpp 代替 B 的 DeckManager / CardManager，
# 不依赖 B 的实现就能跑完整一局。
#
# 用法：
#   powershell -ExecutionPolicy Bypass -File tools\run_battle_flow_test.ps1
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

$sources = @(
  "Classes\common\Types.cpp",
  "Classes\battle\BattleLog.cpp",
  "Classes\battle\Player.cpp",
  "Classes\battle\Enemy.cpp",
  "Classes\battle\EnemyAI.cpp",
  "Classes\battle\StatusEffect.cpp",
  "Classes\battle\Intent.cpp",
  "Classes\battle\TurnManager.cpp",
  "Classes\battle\BattleManager.cpp",
  "Classes\cards\Card.cpp",
  "Classes\cards\CardEffect.cpp",
"Classes\cards\DeckManager.cpp",
"Classes\cards\CardManager.cpp",
"Classes\cards\CardFactory.cpp",
"Classes\cards\Character.cpp",
"Classes\adventure\RelicManager.cpp",
"tests\battle_flow_test.cpp"
)

$buildDir = Join-Path $root "build"
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

$vcvars = Find-VcVars
$clInPath = Get-Command cl -ErrorAction SilentlyContinue
$argList = ($sources | ForEach-Object { "`"$_`"" }) -join " "

if ($clInPath) {
  Push-Location $root
  cmd /c "cl /nologo /std:c++17 /EHsc /W4 /utf-8 /I Classes /I third_party $argList /Fo:build\ /Fe:build\battle_flow_test.exe"
  $code = $LASTEXITCODE
  Pop-Location
} elseif ($vcvars) {
  $cmd = "call `"$vcvars`" >nul 2>&1 && cd /d `"$root`" && cl /nologo /std:c++17 /EHsc /W4 /utf-8 /I Classes /I third_party $argList /Fo:build\ /Fe:build\battle_flow_test.exe"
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
Push-Location $root
& (Join-Path $buildDir "battle_flow_test.exe")
$run = $LASTEXITCODE
Pop-Location
Write-Host ""
if ($run -eq 0) {
  Write-Host "[OK] 端到端战斗测试通过" -ForegroundColor Green
  exit 0
}
Write-Host "[X ] 有测试没通过" -ForegroundColor Red
exit 1
