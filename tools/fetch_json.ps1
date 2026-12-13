# =============================================================================
# 下载 nlohmann/json 单头文件
#
# 只会产生一个文件：
#   <仓库根目录>\third_party\nlohmann_json\json.hpp
#
# 用法：
#   powershell -ExecutionPolicy Bypass -File tools\fetch_json.ps1
# =============================================================================

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$dir = Join-Path $root "third_party\nlohmann_json"
$dst = Join-Path $dir "json.hpp"

Write-Host "仓库根目录 : $root" -ForegroundColor Cyan
Write-Host "下载目录   : $dir" -ForegroundColor Cyan
Write-Host "目标文件   : $dst" -ForegroundColor Cyan
Write-Host ""

# 已经存在就不重复下载。
if (Test-Path $dst) {
  $kb = [math]::Round((Get-Item $dst).Length / 1KB)
  Write-Host "[OK] 文件已存在，跳过下载：$dst（$kb KB）" -ForegroundColor Green
  Write-Host "     相对路径（git add 用）：third_party/nlohmann_json/json.hpp"
  exit 0
}

New-Item -ItemType Directory -Force -Path $dir | Out-Null

$urls = @(
  "https://raw.githubusercontent.com/nlohmann/json/v3.11.3/single_include/nlohmann/json.hpp",
  "https://github.com/nlohmann/json/releases/download/v3.11.3/json.hpp"
)

try {
  [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
} catch { }

foreach ($url in $urls) {
  Write-Host "尝试下载：$url"
  try {
    Invoke-WebRequest -Uri $url -OutFile $dst -UseBasicParsing -TimeoutSec 120
  } catch {
    Write-Host "[!] 失败：$($_.Exception.Message)" -ForegroundColor Yellow
    continue
  }

  if ((Test-Path $dst) -and ((Get-Item $dst).Length -gt 500000)) {
    $kb = [math]::Round((Get-Item $dst).Length / 1KB)
    Write-Host ""
    Write-Host "[OK] 下载完成" -ForegroundColor Green
    Write-Host "     文件：$dst"
    Write-Host "     大小：$kb KB"
    Write-Host "     相对路径（git add 用）：third_party/nlohmann_json/json.hpp"
    Write-Host ""
    Write-Host "下一步：powershell -ExecutionPolicy Bypass -File tools\run_json_test.ps1"
    exit 0
  }
}

# 下载失败：把绝对路径写清楚，方便手动保存。
Write-Host ""
Write-Host "[X ] 自动下载失败。" -ForegroundColor Red
Write-Host "     请用浏览器打开下面任一地址下载：" -ForegroundColor Yellow
Write-Host "       https://github.com/nlohmann/json/releases/download/v3.11.3/json.hpp"
Write-Host "       https://raw.githubusercontent.com/nlohmann/json/v3.11.3/single_include/nlohmann/json.hpp"
Write-Host ""
Write-Host "     然后保存为（目录不存在就新建）：" -ForegroundColor Yellow
Write-Host "       $dst" -ForegroundColor Yellow
Write-Host ""
Write-Host "     如果浏览器默认存到了 Downloads，用这条命令移过去：" -ForegroundColor Yellow
Write-Host "       New-Item -ItemType Directory -Force -Path `"$dir`" | Out-Null"
Write-Host "       Move-Item `"`$env:USERPROFILE\Downloads\json.hpp`" `"$dst`""
exit 1
