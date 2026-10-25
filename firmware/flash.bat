@echo off
setlocal
set PORT=%~1
if "%PORT%"=="" set PORT=COM3
set ESPTOOL=esptool.exe

echo Flashing HoloCubic 25.4mm AIO + Magpie on %PORT%
%ESPTOOL% --chip esp32s3 --port %PORT% --baud 921600 ^
  --before default_reset --after hard_reset ^
  write_flash --flash_size=detect ^
  0x0 bootloader.bin ^
  0x8000 partitions.bin ^
  0x10000 firmware.bin

if errorlevel 1 (
  echo.
  echo Flash failed. Hold BOOT (GPIO0), replug USB, release, then try again.
)
pause
