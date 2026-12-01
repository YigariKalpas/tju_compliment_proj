# 环境自检：一条命令看清"本机能不能构建本项目"。
#   .\tools\check-env.ps1          # 自动启用 .toolchain（若存在）后检查
#   .\tools\check-env.ps1 -Fix     # 兼容旧用法，行为同上（现在总是自动启用）
# 退出码：0 全部就绪；1 有缺失（缺什么会逐条列出）
param([switch]$Fix)

$ErrorActionPreference = 'Continue'
$root = Split-Path -Parent $PSScriptRoot

# 只要本仓库带便携工具链就自动启用 —— 否则用户在干净会话里会看到"全都缺失"的假警报。
$localTc = Join-Path $root '.toolchain\msys64\ucrt64\bin'
if (Test-Path $localTc) { & (Join-Path $PSScriptRoot 'activate.ps1') }

function Show-Version($name, $cmd, $cliArgs) {
    $exe = Get-Command $cmd -ErrorAction SilentlyContinue
    if (-not $exe) {
        Write-Host ("[缺失] {0,-10} —— {1}" -f $name, $cmd) -ForegroundColor Red
        return $false
    }
    $v = (& $cmd @cliArgs 2>&1 | Select-Object -First 1) -join ' '
    Write-Host ("[就绪] {0,-10} {1}" -f $name, $v.Trim()) -ForegroundColor Green
    Write-Host ("       路径: {0}" -f $exe.Source) -ForegroundColor DarkGray
    return $true
}

$ok = $true
$ok = (Show-Version 'cmake' 'cmake' @('--version')) -and $ok
$ok = (Show-Version 'g++'   'g++'   @('--version')) -and $ok
$ok = (Show-Version 'dot'   'dot'   @('-V'))        -and $ok

# 构建器：ninja 或 mingw32-make 有一个即可（CMake 生成器二选一）
$ninja = Get-Command 'ninja' -ErrorAction SilentlyContinue
$make = Get-Command 'mingw32-make' -ErrorAction SilentlyContinue
if ($ninja) {
    Write-Host ("[就绪] ninja      {0}" -f ((& ninja --version) -join ' ')) -ForegroundColor Green
} elseif ($make) {
    Write-Host ("[就绪] make       {0} (mingw32-make)" -f ((& mingw32-make --version | Select-Object -First 1) -join ' ')) -ForegroundColor Green
} else {
    Write-Host "[缺失] 构建器     —— 需要 ninja 或 mingw32-make" -ForegroundColor Red
    $ok = $false
}

if (-not (Get-Command 'ctest' -ErrorAction SilentlyContinue)) {
    Write-Host "[缺失] ctest      —— 随 cmake 一起提供" -ForegroundColor Red
    $ok = $false
}

Write-Host ''
if ($ok) {
    Write-Host '环境就绪：cmake -B build -G <Ninja|MinGW Makefiles> && cmake --build build && ctest --test-dir build' -ForegroundColor Cyan
    exit 0
} else {
    Write-Host '环境不完整：见 docs/环境配置与验证.md（含离线/无管理员方案）' -ForegroundColor Yellow
    exit 1
}
