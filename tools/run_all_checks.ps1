# =============================================================================
# 一键跑全部检查：编译 -> 单测 -> 端到端 -> 内容校验
# 用法：
#   powershell -ExecutionPolicy Bypass -File tools\run_all_checks.ps1
#
# 注意：端到端测试目前用 tests/stubs_cards.cpp 代替 B 的牌堆。
#       B 的四个 .cpp 写完后，按 docs/22 第 2 节切换成真实实现。
# =============================================================================

$ErrorActionPreference = 'Continue'
$root = Split-Path -Parent $PSScriptRoot
$script:failed = 0

$checks = @(
  @{ Name = '源码编码';       File = 'check_encoding.ps1' },
  @{ Name = '头文件编译';     File = 'check_headers.ps1' },
  @{ Name = '源文件编译';     File = 'check_sources.ps1' },
  @{ Name = '基础公式冒烟';   File = 'run_smoke.ps1' },
  @{ Name = '战斗逻辑单测';   File = 'run_battle_test.ps1' },
  @{ Name = '端到端战斗';     File = 'run_battle_flow_test.ps1' },
  @{ Name = '全部单元测试';   File = 'run_ctest.ps1' }
)

foreach ($check in $checks) {
  Write-Host ""
  Write-Host "===== $($check.Name) =====" -ForegroundColor Cyan
  & powershell -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot $check.File)
  if ($LASTEXITCODE -ne 0) {
    Write-Host "[X ] $($check.Name) 失败" -ForegroundColor Red
    $script:failed++
  } else {
    Write-Host "[OK] $($check.Name)" -ForegroundColor Green
  }
}

# 内容校验需要 Python；没有就跳过，不判失败。
$python = Get-Command python -ErrorAction SilentlyContinue
if ($python) {
  Write-Host ""
  Write-Host "===== JSON 内容校验 =====" -ForegroundColor Cyan
  & python (Join-Path $PSScriptRoot 'validate_content.py')
  if ($LASTEXITCODE -ne 0) {
    Write-Host "[X ] JSON 内容校验失败" -ForegroundColor Red
    $script:failed++
  } else {
    Write-Host "[OK] JSON 内容校验" -ForegroundColor Green
  }
} else {
  Write-Host ""
  Write-Host "[! ] 没找到 python，跳过 JSON 内容校验" -ForegroundColor Yellow
}

Write-Host ""
if ($script:failed -eq 0) {
  Write-Host "全部检查通过" -ForegroundColor Green
  exit 0
}
Write-Host ("有 {0} 项失败，往上翻看第一条错误" -f $script:failed) -ForegroundColor Red
exit 1
