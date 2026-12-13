# =============================================================================
# 编码检查：确认源文件都是 UTF-8，别混进 GBK
# 用法：
#   powershell -ExecutionPolicy Bypass -File tools\check_encoding.ps1
#   powershell -ExecutionPolicy Bypass -File tools\check_encoding.ps1 -Fix
#
# 背景：VS 在中文 Windows 上默认按 GBK 保存。某个 .h 一旦变成 GBK，
#       CMakeLists 里的 /utf-8 会把它读成乱码（C4828），
#       中文注释和中文提示全废。这个脚本就是防止这种情况再发生。
# =============================================================================

param([switch]$Fix)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

$patterns = @('*.h', '*.cpp', '*.ps1', '*.md', '*.txt', '*.json', '*.cmake')
$skip = '\\build\\|\\out\\|\\.vs\\|\\third_party\\|\\.git\\'

$files = Get-ChildItem $root -Recurse -File -Include $patterns -ErrorAction SilentlyContinue |
         Where-Object { $_.FullName -notmatch $skip -and $_.Length -gt 0 }

$gbk = [System.Text.Encoding]::GetEncoding(936)
$utf8Strict = New-Object System.Text.UTF8Encoding($false, $true)
$utf8Bom = New-Object System.Text.UTF8Encoding($true)

$bad = @()
$noBom = @()

foreach ($f in $files) {
  $bytes = [System.IO.File]::ReadAllBytes($f.FullName)
  $hasHigh = $false
  foreach ($b in $bytes) { if ($b -ge 0x80) { $hasHigh = $true; break } }
  if (-not $hasHigh) { continue }

  $isUtf8 = $true
  try { [void]$utf8Strict.GetString($bytes) } catch { $isUtf8 = $false }

  if (-not $isUtf8) {
    $bad += $f
  } else {
    $hasBom = ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF)
    if (-not $hasBom) { $noBom += $f }
  }
}

if ($bad.Count -eq 0) {
  Write-Host ("[OK] 没有 GBK 文件；{0} 个无 BOM 的 UTF-8 文件靠 /utf-8 解析，没问题" -f $noBom.Count) -ForegroundColor Green
  exit 0
}

Write-Host ("[X ] 发现 {0} 个非 UTF-8 文件（大概率是 GBK）：" -f $bad.Count) -ForegroundColor Red
foreach ($f in $bad) { Write-Host ("      " + $f.FullName.Substring($root.Length + 1)) -ForegroundColor Yellow }

if (-not $Fix) {
  Write-Host ''
  Write-Host '修复：加 -Fix 自动转成 UTF-8（带 BOM）' -ForegroundColor Yellow
  Write-Host '      powershell -ExecutionPolicy Bypass -File tools\check_encoding.ps1 -Fix' -ForegroundColor Yellow
  exit 1
}

foreach ($f in $bad) {
  $text = $gbk.GetString([System.IO.File]::ReadAllBytes($f.FullName))
  if ($text.Contains([char]0xFFFD)) {
    Write-Host ("[X ] 跳过（解码出现替换字符，需要人工看）：" + $f.FullName) -ForegroundColor Red
    continue
  }
  $sw = New-Object System.IO.StreamWriter($f.FullName, $false, $utf8Bom)
  try { $sw.Write($text) } finally { $sw.Close() }
  Write-Host ("[ok] 已转换 " + $f.FullName.Substring($root.Length + 1)) -ForegroundColor Green
}

Write-Host ''
Write-Host '转换完成，重新编译确认一下' -ForegroundColor Cyan
exit 0