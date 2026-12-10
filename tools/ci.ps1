# 本地 CI：推送前跑一遍与 GitHub Actions 相同的检查（单机构建那部分）。
#   .\tools\ci.ps1          # 增量构建 + ctest + 自检 + 格式检查
#   .\tools\ci.ps1 -Clean   # 先清空 build/ 再来
#   .\tools\ci.ps1 -Fix     # 先用 clang-format 修正格式再检查
# 退出码：0 全绿；非 0 为构建/测试/格式失败。
param(
    [switch]$Clean,
    [switch]$Fix
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
& (Join-Path $PSScriptRoot 'activate.ps1')

# 1) 构建 + 单元测试 + mc --selftest（复用 build.ps1，避免两套逻辑）
$buildArgs = @{}
if ($Clean) { $buildArgs['Clean'] = $true }
& (Join-Path $PSScriptRoot 'build.ps1') @buildArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# 2) 生成器冒烟：只验参数与版本，不验尚未实现的生成流程
$mcgen = Get-ChildItem (Join-Path $root 'build') -Filter 'mc-gen.exe' -Recurse -ErrorAction SilentlyContinue |
    Select-Object -First 1
if ($mcgen) {
    & $mcgen.FullName --version
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

# 3) 格式检查（与 CI 同版本；找不到就跳过并提示，CI 仍会拦截）
$clangFormat = (Get-Command 'clang-format' -ErrorAction SilentlyContinue).Source
if (-not $clangFormat) {
    $candidate = Join-Path $root '.toolchain\tools\cf\clang_format\data\bin\clang-format.exe'
    if (Test-Path $candidate) { $clangFormat = $candidate }
}
if (-not $clangFormat) {
    Write-Host '[ci] 未找到 clang-format，跳过格式检查（CI 仍会执行；可安装 23.1.5）' -ForegroundColor Yellow
    exit 0
}

$files = @(
    (Get-ChildItem (Join-Path $root 'src') -Recurse -Include '*.cpp', '*.h' -File)
    (Get-ChildItem (Join-Path $root 'tests') -Recurse -Include '*.cpp', '*.h' -File)
) | ForEach-Object { $_.FullName }

if ($Fix) {
    & $clangFormat -i @files
}

$formatOut = & $clangFormat --dry-run --Werror @files 2>&1
if ($LASTEXITCODE -ne 0) {
    $formatOut | Select-Object -First 20
    Write-Host '[ci] 格式检查失败：运行 .\tools\ci.ps1 -Fix 修复' -ForegroundColor Red
    exit 1
}

Write-Host '[ci] 全部通过：构建 + 测试 + 自检 + 格式' -ForegroundColor Green
exit 0
