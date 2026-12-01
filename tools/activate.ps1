# 在当前 PowerShell 会话里启用项目自带工具链（不改系统 PATH、不需要管理员）。
#   . .\tools\activate.ps1
# 说明：工具链放在工作区的 .toolchain/（不进 git），由 docs/环境配置与验证.md 记录的步骤生成。
$root = Split-Path -Parent $PSScriptRoot
$ucrt = Join-Path $root '.toolchain\msys64\ucrt64\bin'
$usrbin = Join-Path $root '.toolchain\msys64\usr\bin'

if (Test-Path $ucrt) {
    if ($env:PATH -notlike "*$ucrt*") { $env:PATH = "$ucrt;$env:PATH" }
    Write-Host "[toolchain] 已启用: $ucrt" -ForegroundColor Green
} else {
    Write-Warning "未找到 $ucrt —— 请先按 docs/环境配置与验证.md 生成工具链"
}

# pacman 偶尔要用（装新包）；平时不需要
if ((Test-Path $usrbin) -and ($env:PATH -notlike "*$usrbin*")) { $env:PATH = "$env:PATH;$usrbin" }

# 中文输出不乱码
try { chcp 65001 | Out-Null } catch { }
