# OTA 升级文件(S3-25.4mm_AIO_2.0)

本目录是 **WiFi OTA 无线升级**所需的全部文件,与主工程源码解耦存放,
可整套复制到任意 HoloCubic AIO 工程根目录下使用。

```
ota/
├─ FLASH_OTA_8MB.csv        双 app 分区表(ota_0/ota_1 各 3.25MB + spiffs 1.5MB)
├─ platformio_ota.ini       阶段一构建环境:主工程源码 + OTA 桥入口(独立 env)
├─ src/main_ota.cpp         阶段一桥固件入口:WiFi + ArduinoOTA + :8083 上传通道
├─ flash.ps1                统一烧录脚本:首次 USB / 以后 WiFi
├─ stage2/
│  ├─ deepseek_ota.cpp      阶段二成品:DeepSeek 6 页 app + 内嵌 OTA 的 deepseek.cpp
│  └─ apply_stage2.ps1      把上面文件放进 src/app/deepseek/(自动备份原文件)
└─ README.md                本文件
```

## 两种用法

### A. 只验证 OTA 链路(阶段一桥固件)

不需要改动主工程任何源码,直接:

```powershell
# 在工程根目录(与 src/ 同级)执行,确保 platformio.ini 存在
ota\flash.ps1 -Port COM3 -First     # 首次:USB 刷双槽分区 + 桥固件
ota\flash.ps1 -Target 192.168.1.50   # 之后:WiFi 推送
```

桥固件**不初始化屏幕**(黑屏属正常),只提供:
- `http://<ip>:8083/` 说明页
- `POST http://<ip>:8083/firmware`(raw bin)
- `GET/POST http://<ip>:8083/update`(表单页,浏览器可拖)

### B. 正式使用(阶段二:DeepSeek app + 后台 OTA)

```powershell
ota\stage2\apply_stage2.ps1        # 备份并替换 src/app/deepseek/deepseek.cpp
# 然后按 A 的方式烧录(首次仍需 USB,因为分区表变了)
```

合体固件在 DeepSeek app 的会话流程里挂了 `ArduinoOTA.handle()` 和
`POST :8082/firmware` 原始上传,屏幕 UI 正常显示 6 页,升级无需插线。

## 容量红线

| 项 | 值 |
|---|---|
| 单槽(app0/app1) | 3.25 MB (`0x320000`) |
| 合体固件体积 | 约 3.08 MB |
| 余量 | 约 180 KB ⚠ 偏紧 |

固件再涨就要裁剪:关掉 `src/app/app_conf.h` 里更多上游 APP、子集化字体资源。

## 注意

- **分区表变更必须 USB 一次**(分区表不能被运行中的系统重写);
- 从单槽固件 OTA 升级无效(没有第二个槽),必须先 `-First`;
- `flash.ps1` 的 WiFi 分支失败会自动回落 `pio upload --upload-port <IP>`(ArduinoOTA);
- 串口被占用时脚本的 auto-detect 可能报 `FileNotFoundError` —— 关掉占端口的程序
  (串口监视器 / 其他 python 服务)再烧。
