# 一键构建 + 测试（本机/CI 通用）。
#   .\tools\build.ps1                # 配置 + 构建 + ctest + 自检
#   .\tools\build.ps1 -Clean         # 先删 build/ 再来一遍
#   .\tools\build.ps1 -Generator "Ninja"      # 团队机器上可用 Ninja；本机沙箱下 Ninja 会挂，默认 MinGW Makefiles
# 退出码：0 全绿；非 0 说明构建或测试失败（CI 直接据此判断）
param(
    [switch]$Clean,
    [string]$Generator = "MinGW Makefiles",
    [string]$BuildDir = "build"
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

# 1) 工具链
& (Join-Path $PSScriptRoot 'activate.ps1')

# 2) 可选清理（只删本仓库下的 build 目录）
if ($Clean -and (Test-Path $BuildDir)) {
    Write-Host "[build] 清理 $BuildDir" -ForegroundColor DarkGray
    Remove-Item (Join-Path $root $BuildDir) -Recurse -Force
}

# 3) 配置（只在没有缓存时配置；改了 CMakeLists 会自动重新生成）
if (-not (Test-Path (Join-Path $BuildDir 'CMakeCache.txt'))) {
    Write-Host "[build] 配置 (generator: $Generator)" -ForegroundColor Cyan
    & cmake -B $BuildDir -G "$Generator" -DCMAKE_BUILD_TYPE=Release
    if ($LASTEXITCODE -ne 0) { Write-Host '配置失败' -ForegroundColor Red; exit $LASTEXITCODE }
}

# 4) 构建
Write-Host '[build] 编译' -ForegroundColor Cyan
& cmake --build $BuildDir -j 4
if ($LASTEXITCODE -ne 0) { Write-Host '编译失败' -ForegroundColor Red; exit $LASTEXITCODE }

# 5) 测试
Write-Host '[build] ctest' -ForegroundColor Cyan
& ctest --test-dir $BuildDir --output-on-failure
if ($LASTEXITCODE -ne 0) { Write-Host '测试失败' -ForegroundColor Red; exit $LASTEXITCODE }

# 6) 自检（不需要文件、不联网）
$exe = Get-ChildItem $BuildDir -Filter 'mc.exe' -Recurse | Select-Object -First 1
if ($exe) {
    Write-Host '[build] mc --selftest' -ForegroundColor Cyan
    & $exe.FullName --selftest
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

Write-Host "`n全部通过。" -ForegroundColor Green
exit 0
