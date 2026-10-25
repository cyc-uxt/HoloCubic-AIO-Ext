# 阶段二:把 OTA 合体版 deepseek.cpp 装进工程(自动备份原文件)
# 用法:在工程根目录执行  ota\stage2\apply_stage2.ps1
param(
    [string]$Target = "src\app\deepseek\deepseek.cpp"
)
$ErrorActionPreference = "Stop"
Set-Location (Join-Path $PSScriptRoot "..\..")

if (-not (Test-Path $Target)) {
    throw "找不到目标文件 $Target ——请在 HoloCubic AIO 工程根目录执行本脚本"
}
if (-not (Test-Path "src\app\deepseek")) {
    throw "src\app\deepseek 不存在:该工程可能还没有 DeepSeek app"
}

$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$backup = "$Target.bak-$stamp"
Copy-Item $Target $backup -Force
Copy-Item (Join-Path $PSScriptRoot "deepseek_ota.cpp") $Target -Force

Write-Output "已替换: $Target"
Write-Output "原文件备份: $backup"
Write-Output "下一步: ota\flash.ps1 -Port COM3 -First  (首次必须 USB 刷分区表)"
