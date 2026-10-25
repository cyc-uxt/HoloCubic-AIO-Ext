# 集成说明(如何把这套扩展接进上游 HoloCubic_AIO)

本仓库**不包含**上游 HoloCubic_AIO 的源码(系统框架、驱动、其他 APP、LVGL 等),
只提供 DeepSeek APP / OTA 升级 这两部分扩展,以及接入上游所需的全部改动。

## 前置条件

- 上游工程:**HoloCubic_AIO**(AIO 2.1.10.9,ESP32-S3 / 240×240 / 8MB flash)
- 平台:PlatformIO + Arduino 框架(`espressif32@~6.4.0`)

## 一、复制目录

把本仓库的这两个目录,原样复制到上游工程的 `src/app/` 下:

```
src/app/deepseek/      DeepSeek APP(6 页 UI + 数据解析)
src/app/ota_app/       OTA 状态面板 APP
src/app/ota_service/   系统级 OTA 服务(开机常驻)
```

## 二、打开 APP 开关

编辑上游的 `src/app/app_conf.h`,在文件末尾(`#endif` 之前)加入:

```c
// DeepSeek 余额/用量 APP（WiFi HTTP :8082，数据来自 DSH cost-meter）
#define APP_DEEPSEEK_USE 1
#if APP_DEEPSEEK_USE
#include "app/deepseek/deepseek.h"
#endif

// OTA 无线升级 APP（WiFi HTTP :8083，整机固件升级）
#define APP_OTA_USE 1
#if APP_OTA_USE
#include "app/ota_app/ota_app.h"
#endif
```

## 三、注册 APP 并启动系统级 OTA 服务

编辑上游的 `src/HoloCubic_AIO.cpp`:

### 1) 顶部 include(在 `#include "app/app_conf.h"` 之后)

```c
#if APP_OTA_USE
#include "app/ota_service/ota_service.h"
#endif
```

### 2) `setup()` 里读取配置之后

```c
    app_controller->read_config(&app_controller->sys_cfg);
    app_controller->read_config(&app_controller->mpu_cfg);
    app_controller->read_config(&app_controller->rgb_cfg);

#if APP_OTA_USE
    /* 系统级 OTA:开机即连 WiFi 并监听 :8083,与当前 APP 无关 */
    ota_service_init(&app_controller->sys_cfg);
#endif
```

### 3) 注册 APP(和其他 `app_install` 放一起)

```c
#if APP_DEEPSEEK_USE
    app_controller->app_install(&deepseek_app);
#endif
#if APP_OTA_USE
    app_controller->app_install(&ota_app);
#endif
```

### 4) `loop()` 末尾

```c
    app_controller->main_process(act_info);
#if APP_OTA_USE
    ota_service_loop();
#endif
```

## 四、分区表(启用 OTA 必做)

当前上游默认是**单 app 槽**(`FLASH_8MB.csv`,app0 6.25MB),OTA 无处写入。
使用本仓库 `ota/FLASH_OTA_8MB.csv` 替换,并在 `platformio.ini` 指向它:

```ini
board_build.partitions = ota/FLASH_OTA_8MB.csv
```

分区结构(8MB flash):

| 分区 | 偏移 | 大小 |
|---|---|---|
| nvs | 0x9000 | 20K |
| otadata | 0xE000 | 8K |
| app0 (ota_0) | 0x10000 | 3.25M |
| app1 (ota_1) | 0x340000 | 3.25M |
| spiffs | 0x670000 | 1.5M |

> 改分区表后**必须用 USB 重新烧录一次**;之后升级都可以 WiFi 完成。

## 五、编译与烧录

```bash
# 编译
python -m platformio run -e esp32-s3-devkitc-1

# 首次 USB(写分区表)
python -m platformio run -e esp32-s3-devkitc-1 -t upload --upload-port COM3

# 之后走 WiFi(需要 ota/platformio_ota.ini,见 ota/README.md)
ota\flash.ps1 -Target <设备IP>
```

## 六、字体

DeepSeek APP 使用子集中文字体 `src/app/deepseek/font_zh18/24/40.c`,
如需新增中文,运行 `tools/regen_font_zh18.py` 重新生成(需要 `lv_font_conv`)。

## 七、说明

- 本仓库代码基于 HoloCubic_AIO 的 APP 框架开发,但**不包含**其源码与资源;
- 上游工程的版权归原作者所有,请遵守其许可证;
- 本仓库仅包含 `src/app/deepseek`、`src/app/ota_app`、`src/app/ota_service`、
  `pcsim`(PC 模拟器)、`tools`(脚本)、`ota`(升级工具与分区表)等自研部分。
