# =============================================================================
# 编译检查：把 Classes/ 下所有头文件一起编译一遍
# 作用：确认环境正常、头文件没有语法错误
# 用法：
#   powershell -ExecutionPolicy Bypass -File tools\check_headers.ps1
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

$headers = Get-ChildItem (Join-Path $root "Classes") -Recurse -Filter *.h |
  Where-Object { $_.FullName -notmatch '\\Classes\\(app|scenes|ui|audio)\\' } |
  ForEach-Object { $_.FullName.Substring((Join-Path $root "Classes").Length + 1).Replace('\', '/') }

if ($headers.Count -eq 0) {
  Write-Host "[X ] Classes 下没有头文件" -ForegroundColor Red
  exit 1
}

$checkDir = Join-Path $root "_check"
New-Item -ItemType Directory -Force -Path $checkDir | Out-Null
$tu = Join-Path $checkDir "all_headers.cpp"
$content = ($headers | ForEach-Object { "#include `"$_`"" }) -join "`r`n"
$content += "`r`nint main() { return 0; }`r`n"
[System.IO.File]::WriteAllText($tu, $content, (New-Object System.Text.UTF8Encoding($true)))

$vcvars = Find-VcVars
$clInPath = Get-Command cl -ErrorAction SilentlyContinue

if ($clInPath) {
  Push-Location $root
  & cl /nologo /std:c++17 /EHsc /W4 /utf-8 /Zs /I Classes /I third_party "_check\all_headers.cpp"
  $code = $LASTEXITCODE
  Pop-Location
} elseif ($vcvars) {
  $cmd = "call `"$vcvars`" >nul 2>&1 && cd /d `"$root`" && cl /nologo /std:c++17 /EHsc /W4 /utf-8 /Zs /I Classes /I third_party _check\all_headers.cpp"
  cmd /c $cmd | Out-Null
  $code = $LASTEXITCODE
} else {
  Remove-Item -Recurse -Force $checkDir -ErrorAction SilentlyContinue
  Write-Host "[X ] 找不到编译器 cl" -ForegroundColor Red
  Write-Host "      -> 安装 VS 2022（勾选 C++ 桌面开发），或用 Developer PowerShell 运行本脚本" -ForegroundColor Yellow
  exit 1
}

Remove-Item -Recurse -Force $checkDir -ErrorAction SilentlyContinue

if ($code -eq 0) {
  Write-Host ("[OK] {0} 个头文件编译通过" -f $headers.Count) -ForegroundColor Green
  Write-Host "下一步：powershell -ExecutionPolicy Bypass -File tools\run_smoke.ps1"
  exit 0
} else {
  Write-Host "[X ] 编译失败，把上面的错误信息完整发给组里" -ForegroundColor Red
  exit 1
}
