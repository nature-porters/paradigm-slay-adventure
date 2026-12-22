# =============================================================================
# 编译检查：把 Classes/ 下所有 .cpp 编译一遍（只编译，不链接）
# 作用：你写完一个函数，跑一下就知道有没有语法错误
# 用法：
#   powershell -ExecutionPolicy Bypass -File tools\check_sources.ps1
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

$sources = Get-ChildItem (Join-Path $root "Classes") -Recurse -Filter *.cpp |
  Where-Object { $_.FullName -notmatch '\\Classes\\(app|scenes|ui|audio)\\' }
if ($sources.Count -eq 0) {
  Write-Host "[! ] Classes 下还没有 .cpp（正常，第一天就是让你新建第一个）" -ForegroundColor Yellow
  exit 0
}

$objDir = Join-Path $root "build\obj"
New-Item -ItemType Directory -Force -Path $objDir | Out-Null

# 用相对路径传给 cl，避免中文/空格路径问题
$relative = $sources | ForEach-Object { $_.FullName.Substring($root.Length + 1) }

$vcvars = Find-VcVars
$clInPath = Get-Command cl -ErrorAction SilentlyContinue

if ($clInPath) {
  Push-Location $root
  & cl /nologo /std:c++17 /EHsc /W4 /utf-8 /I Classes /I third_party /c $relative /Fo:build\obj\
  $code = $LASTEXITCODE
  Pop-Location
} elseif ($vcvars) {
  $args = ($relative | ForEach-Object { "`"$_`"" }) -join " "
  $cmd = "call `"$vcvars`" >nul 2>&1 && cd /d `"$root`" && cl /nologo /std:c++17 /EHsc /W4 /utf-8 /I Classes /I third_party /c $args /Fo:build\obj\"
  cmd /c $cmd
  $code = $LASTEXITCODE
} else {
  Write-Host "[X ] 找不到编译器 cl" -ForegroundColor Red
  Write-Host "      -> 用 Developer PowerShell for VS 2022 运行，或安装 VS 2022" -ForegroundColor Yellow
  exit 1
}

Write-Host ""
if ($code -eq 0) {
  Write-Host ("[OK] {0} 个源文件编译通过" -f $sources.Count) -ForegroundColor Green
  Write-Host "下一步：git add / commit / push（见 docs/15-第一周任务书.md 第 2 节）"
  exit 0
} else {
  Write-Host "[X ] 有编译错误，看上面第一条 error" -ForegroundColor Red
  Write-Host "      -> 常见原因：少分号、函数签名和 .h 不一致、没 include 对应头文件" -ForegroundColor Yellow
  exit 1
}
