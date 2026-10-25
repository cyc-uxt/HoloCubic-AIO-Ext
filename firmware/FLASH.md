# 烧录说明

本目录是编译产物：

```
bootloader.bin   15088 bytes
partitions.bin    3072 bytes
firmware.bin   3770112 bytes
```

分区表没有改（没有 OTA），地址：

```
0x000000  bootloader.bin
0x008000  partitions.bin
0x010000  firmware.bin
```

## Windows

把 `esptool.exe` 放到 PATH，或把本目录里的命令改成完整路径，然后：

```bat
flash.bat COM3
```

或者手动：

```bat
esptool.exe --chip esp32s3 --port COM3 --baud 921600 ^
  --before default_reset --after hard_reset ^
  write_flash --flash_size=detect ^
  0x0 bootloader.bin ^
  0x8000 partitions.bin ^
  0x10000 firmware.bin
```

## 进下载模式

如果提示 `Failed to connect`：

1. 按住 BOOT（GPIO0）。
2. 插 USB 或点复位。
3. 松开 BOOT。
4. 重新执行命令。

## 备份

第一次烧之前建议备份 8 MB flash：

```bat
esptool.exe --chip esp32s3 --port COM3 read_flash 0 0x800000 backup.bin
```

## 串口日志

烧录完成后：

```bash
pio device monitor -b 115200
```

或任意串口工具 115200。

启动后会看到：

```
AIO (All in one) version 2.1.10.9
...
Magpie HTTP server listening on 192.168.x.x:8081
```

进入 **Magpie** APP 后，屏幕底部显示 `IP:8081`。







