# HoloCubic OTA 一键升级(本地工具,不入仓库)
#   首次装 OTA(需 USB,写双槽分区):  ota\flash.ps1 -First -Port COM3
#   日常 WiFi 升级:                    ota\flash.ps1 -Target 192.168.1.50
#   只编译不推送:                      ota\flash.ps1 -BuildOnly
#
# 流程:编译 → curl multipart 推送到 :8083/firmware(带 X-OTA-Token)→ 轮询 /ver 核对 tag
param(
    [string]$Port = "",
    [string]$Target = "",
    [switch]$First,
    [switch]$BuildOnly,
    [switch]$Bridge,
    [int]$TimeoutSec = 240
)
$ErrorActionPreference = "Stop"
Set-Location (Join-Path $PSScriptRoot "..")

$conf    = "ota/platformio_ota.ini"
$envName = if ($Bridge) { "esp32-s3-devkitc-1-ota" } else { "esp32-s3-devkitc-1-app-ota" }
$bin     = ".pio/build/$envName/firmware.bin"
$otaPort = 8083

$ini = Get-Content $conf -Raw
$tag = "dev"
$m = [regex]::Match($ini, '-DOTA_BUILD_TAG="([^"]+)"')
if ($m.Success) { $tag = $m.Groups[1].Value }
$token = ""
$mt = [regex]::Match($ini, '-DOTA_TOKEN="([^"]*)"')
if ($mt.Success) { $token = $mt.Groups[1].Value }

function Build-Firmware {
    Write-Output "[1/3] build ($envName) tag=$tag token=$(if($token){'set'}else{'none'})"
    python -m platformio run --project-conf $conf -e $envName | Select-Object -Last 3
    if ($LASTEXITCODE -ne 0) { throw "build failed" }
    $size = (Get-Item $bin).Length
    if ($size -gt 3407872) { throw "firmware $size B exceeds 3.25MB OTA slot" }
    Write-Output ("      firmware {0} bytes ({1:N1}% of slot)" -f $size, ($size * 100.0 / 3276800))
}

function Get-Ver($ip) {
    $c = New-Object Net.Sockets.TcpClient
    try {
        $c.Connect($ip, $otaPort)
        $c.ReceiveTimeout = 6000
        $s = $c.GetStream()
        $hdr = if ($token) { "X-OTA-Token: $token`r`n" } else { "" }
        $req = [Text.Encoding]::ASCII.GetBytes(
            "GET /ver HTTP/1.0`r`nHost: x`r`n$hdr`r`n")
        $s.Write($req, 0, $req.Length)
        $ms = New-Object IO.MemoryStream
        $buf = New-Object byte[] 2048
        while (($n = $s.Read($buf, 0, 2048)) -gt 0) { $ms.Write($buf, 0, $n) }
        return [Text.Encoding]::UTF8.GetString($ms.ToArray())
    } finally { $c.Close() }
}

if ($First) {
    Build-Firmware
    Write-Output "[2/3] USB flash (partition table + firmware)"
    $pioArgs = @("run", "--project-conf", $conf, "-e", $envName, "-t", "upload")
    if ($Port -ne "") { $pioArgs += @("--upload-port", $Port) }
    python -m platformio @pioArgs | Select-Object -Last 4
    if ($LASTEXITCODE -ne 0) { throw "USB upload failed" }
    Write-Output "[3/3] done: dual-slot partition table + firmware written over USB"
    exit 0
}

Build-Firmware
if ($BuildOnly) { exit 0 }

Write-Output "[2/3] push over WiFi -> http://${Target}:$otaPort/firmware"
$sw = [Diagnostics.Stopwatch]::StartNew()
$curlArgs = @("-s", "-S", "--max-time", "$TimeoutSec")
$fwSize = (Get-Item $bin).Length
$curlArgs += @("-H", "X-Firmware-Size: $fwSize")   # 设备据此显示真实进度
$sha = (Get-FileHash $bin -Algorithm SHA256).Hash.ToLower()
$curlArgs += @("-H", "X-Firmware-SHA256: $sha")     # 设备边写边校验,不一致就放弃
if ($token) { $curlArgs += @("-H", "X-OTA-Token: $token") }
$curlArgs += @("-F", "firmware=@$bin", "http://${Target}:$otaPort/firmware")
& curl.exe @curlArgs
if ($LASTEXITCODE -ne 0) { throw "push failed (device offline / port $otaPort / token wrong)" }
Write-Output "      pushed in $([int]$sw.Elapsed.TotalSeconds)s"

Write-Output "[3/3] verify /ver (expect tag=$tag, uptime small)"
for ($i = 1; $i -le 20; $i++) {
    Start-Sleep -Seconds 3
    try {
        $ver = Get-Ver $Target
        if ($ver -match "tag=(\S+)") {
            $got = $Matches[1]
            if ($got -eq $tag) {
                Write-Output $ver
                Write-Output "OK: device is running tag=$tag"
                exit 0
            }
            Write-Output "      waiting... device tag=$got"
        }
    } catch {
        Write-Output "      waiting... device rebooting ($i/20)"
    }
}
throw "verify timeout: device did not report tag=$tag"
