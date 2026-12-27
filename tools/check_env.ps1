# =============================================================================
# 环境自检：检查 VS、Git、CMake、Cocos、端口
# 用法（在 Developer PowerShell 或普通 PowerShell 里都行）：
#   powershell -ExecutionPolicy Bypass -File tools\check_env.ps1
# =============================================================================

$ErrorActionPreference = 'Continue'
$script:okCount = 0
$script:badCount = 0

function Pass($msg) {
  Write-Host "[OK] $msg" -ForegroundColor Green
  $script:okCount++
}
function Fail($msg, $hint) {
  Write-Host "[X ] $msg" -ForegroundColor Red
  if ($hint) { Write-Host "      -> $hint" -ForegroundColor Yellow }
  $script:badCount++
}
function Warn($msg, $hint) {
  Write-Host "[! ] $msg" -ForegroundColor Yellow
  if ($hint) { Write-Host "      -> $hint" -ForegroundColor DarkYellow }
}

Write-Host "===== paradigm-slay-adventure 环境自检 =====" -ForegroundColor Cyan
Write-Host ""

# 1. 系统（有些精简系统禁用了 CIM，取不到就用版本号兜底）
$osName = "Windows"
try {
  $osName = (Get-CimInstance Win32_OperatingSystem -ErrorAction Stop).Caption
} catch {
  try { $osName = [System.Environment]::OSVersion.VersionString } catch { }
}
Pass ("系统：{0}" -f $osName)

# 2. 编译器 cl
$cl = Get-Command cl -ErrorAction SilentlyContinue
if ($cl) {
  $ver = (& cl 2>&1 | Select-Object -First 1)
  Pass ("编译器：{0}" -f $ver)
} else {
  $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
  if (Test-Path $vswhere) {
    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($vsPath) {
      Warn ("找到 Visual Studio：{0}，但当前窗口没有 cl" -f $vsPath) "请用开始菜单里的 Developer PowerShell for VS 2022 打开"
    } else {
      Fail "没有找到 Visual Studio 的 C++ 工具" "安装 VS 2022 并勾选'使用 C++ 的桌面开发'"
    }
  } else {
    Fail "没有找到 Visual Studio" "https://visualstudio.microsoft.com/zh-hans/downloads/"
  }
}

# 3. Git
$git = Get-Command git -ErrorAction SilentlyContinue
if ($git) {
  Pass ("Git：{0}" -f (& git --version))
  $name = & git config --global user.name
  $mail = & git config --global user.email
  if (-not $name -or -not $mail) {
    Warn "Git 还没设置用户名/邮箱" 'git config --global user.name "你的名字"；git config --global user.email "你的邮箱"'
  } else {
    Pass ("Git 身份：{0} <{1}>" -f $name, $mail)
  }
} else {
  Fail "没有找到 Git" "https://git-scm.com/download/win"
}

# 4. CMake
$cmake = Get-Command cmake -ErrorAction SilentlyContinue
if ($cmake) {
  Pass ("CMake：{0}" -f ((& cmake --version) | Select-Object -First 1))
} else {
  Warn "没有找到 CMake（前两周可以不用，脚本直接用 cl 编译）" "https://cmake.org/download/ 安装时勾选 Add to PATH"
}

# 5. Cocos2d-x（第三周才需要）
$cocos = $env:COCOS2DX_ROOT
if (-not $cocos) {
  foreach ($p in @("D:\cocos2d-x-3.17.2", "C:\cocos2d-x-3.17.2", "D:\cocos2d-x")) {
    if (Test-Path $p) { $cocos = $p; break }
  }
}
if ($cocos -and (Test-Path $cocos)) {
  Pass ("Cocos2d-x：{0}" -f $cocos)
} else {
  Warn "还没装 Cocos2d-x（第三周做界面时再装）" "下载 3.17.2，解压到 D:\cocos2d-x-3.17.2，路径不要有中文"
}

# 6. 联机端口
$port = 47777
$busy = $false
try {
  $conn = Get-NetTCPConnection -LocalPort $port -ErrorAction SilentlyContinue
  if ($conn) { $busy = $true }
} catch { }
if ($busy) {
  Warn ("端口 {0} 已被占用" -f $port) ("netstat -ano | findstr {0}，找到 PID 后结束进程" -f $port)
} else {
  Pass ("联机端口 {0} 可用" -f $port)
}

# 7. 工程目录
$root = Split-Path -Parent $PSScriptRoot
if (Test-Path (Join-Path $root "Classes\battle\BattleManager.h")) {
  Pass ("工程目录：{0}" -f $root)
} else {
  Fail "工程目录不完整（找不到 Classes\battle\BattleManager.h）" "确认解压到了正确位置"
}

Write-Host ""
if ($script:badCount -eq 0) {
  Write-Host ("全部通过（{0} 项 OK）" -f $script:okCount) -ForegroundColor Green
  Write-Host "下一步：powershell -ExecutionPolicy Bypass -File tools\check_headers.ps1"
  exit 0
} else {
  Write-Host ("有 {0} 项没通过，按上面的提示处理后再跑一次" -f $script:badCount) -ForegroundColor Red
  exit 1
}
