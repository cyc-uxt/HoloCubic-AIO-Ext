# HoloCubic 25.4mm AIO + Magpie Usage Display

在 **25.4mm / ESP32-S3 / 8 MB Flash / 8 MB PSRAM / ST7789 240×240** 的 HoloCubic 上，
把 [peterroe/magpie-usage-display](https://github.com/peterroe/magpie-usage-display)
的用量看板移植成 AIO 的一个 APP。

- 基础工程：`S3-25.4mm【AIO固件源代码】` 2.1.10.9
- 新增 APP：`src/app/magpie/`
- 传输：WiFi HTTP（不使用 BLE）
- 显示：LVGL 8.3，240×240 四页
- 输入：QMI8658 手势（左右倾斜翻页）
- **没有加 OTA**，仍然用 USB 烧录；分区表保持原样（app 6.25 MB）
- 另外新增了 **DeepSeek** APP（余额/缓存/峰谷），见 [README_DEEPSEEK.md](README_DEEPSEEK.md)

## UI 预览（近似图，Arial 字体，实际为 LVGL Montserrat）

![Magpie UI 四页预览](docs/magpie_ui_preview.png)

---

## 1. 目录结构

```
S3-25.4mm_AIO_1.0/
├── platformio.ini
├── src/
│   ├── HoloCubic_AIO.cpp          # 注册 magpie_app
│   ├── app/
│   │   ├── app_conf.h             # APP_MAGPIE_USE
│   │   └── magpie/
│   │       ├── magpie.h
│   │       ├── magpie.cpp         # APP_OBJ + WiFi + HTTP :8081
│   │       ├── magpie_gui.c/h     # 240×240 四页 UI
│   │       ├── magpie_state.h     # BLE v4 JSON 对应的数据结构
│   │       └── magpie_ico.c       # 128×128 APP 图标
│   └── ...
├── tools/
│   ├── test_http.py               # 假数据，验证屏幕
│   ├── magpie_http_bridge.py      # 复用 magpie companion 的 HTTP 桥
│   └── preview_ui.py              # 生成近似 UI 预览
├── docs/
│   └── magpie_ui_preview.png      # 四页近似预览
├── firmware/
│   ├── bootloader.bin
│   ├── partitions.bin
│   ├── firmware.bin
│   ├── flash.bat
│   └── FLASH.md
└── README_MAGPIE.md
```

---

## 2. 编译

需要 PlatformIO（VS Code 插件或 CLI）。

```bash
cd S3-25.4mm_AIO_1.0
pio run -e esp32-s3-devkitc-1
```

产物：

```
.pio/build/esp32-s3-devkitc-1/firmware.bin
```

本次在 Windows + PlatformIO 6.1.19 + espressif32 6.4.0 + Arduino 2.0.11 下已编译通过：

```
RAM:   36.1% (118224 / 327680 bytes)
Flash: 57.5% (3769749 / 6553600 bytes)
firmware.bin: 3,770,112 bytes
```

编译产物也已复制到 `firmware/`：

```
firmware/bootloader.bin
firmware/partitions.bin
firmware/firmware.bin
firmware/flash.bat
firmware/FLASH.md
```

> 编译时出现的 `SPI_PORT redefined`、`TOUCH_CS pin not defined`、`No hardware SPI pins defined`
> 都是 AIO 原工程的已知警告，不影响生成固件。


---

## 3. 烧录（USB，没有 OTA）

分区表没有改，仍然是：

```
0x000000  bootloader.bin
0x008000  partitions.bin
0x010000  firmware.bin
```

手动烧录：

```bat
esptool.exe --chip esp32s3 --port COMx --baud 921600 ^
  --before default_reset --after hard_reset ^
  write_flash --flash_size=detect ^
  0x0 bootloader.bin ^
  0x8000 partitions.bin ^
  0x10000 firmware.bin
```

或：

```bash
pio run -t upload --upload-port COMx
```

如果连不上：按住 BOOT（GPIO0）再插 USB，或点复位后重试。

---

## 4. 配网

### 方式 A：已有 WiFi（推荐）

1. 在 HoloCubic 上进入 **WebServer** APP，按提示配网（AIO 原有流程）。
2. 配好后进入 **Magpie** APP。
3. 屏幕底部会显示 `192.168.x.x:8081`。

### 方式 B：没有配网

如果 `ssid_0` 为空，Magpie APP 会自动开热点：

- SSID：`HoloCubic_AIO`
- 设备地址：`192.168.4.2:8081`
- 电脑连这个热点后，用 `http://192.168.4.2:8081/api/magpie` 推送

---

## 5. 测试屏幕

不接 Magpie，先发假数据：

```bash
python3 tools/test_http.py --device http://192.168.1.50:8081 --interval 5
```

屏幕应显示 `ONLINE`，四页数据会随测试数据更新。

也可以先 ping：

```bash
curl http://192.168.1.50:8081/api/ping
# pong

curl http://192.168.1.50:8081/api/magpie
# 当前状态的简版 JSON
```

---

## 6. 接真实 Magpie（HTTP 桥）

`magpie-usage-display` 自带 macOS Companion，原本走 BLE。这里复用它的数据采集模块，
只把传输换成 HTTP。

```bash
git clone https://github.com/peterroe/magpie-usage-display.git
cd magpie-usage-display

PYTHONPATH="$PWD/companion" \
python3 /path/to/S3-25.4mm_AIO_1.0/tools/magpie_http_bridge.py \
  --device http://192.168.1.50:8081 \
  --interval 15
```

桥接脚本调用：

- `codex_display.magpie_client.MagpieClient`
- `codex_display.metrics.collect_snapshot`
- `codex_display.protocol.encode_snapshot`

所以 JSON 字段与 BLE v4 完全一致，不需要改固件解析。

要求：

- macOS 上 Magpie 正在运行（默认 `http://127.0.0.1:3425`）
- HoloCubic 和 Mac 在同一局域网（或 Mac 连 HoloCubic 的 AP）
- Python 3.9+；桥接脚本只用标准库

---

## 7. 协议

`POST /api/magpie`，`Content-Type: application/json`：

```json
{"v":4,"s":42,"t":1792426620,"o":480,"r":93,"d":27233,
 "f":65,"z":4,"y":938,"l":1200,"m":"gpt-5.6-sol",
 "h":200,"n":9684,"b":0,
 "x":[42,938,6140000,5532000,26356000,3535000,710000,856,
      "trae/gpt-5.6-sol",571]}
```

字段含义与 [BLE_PROTOCOL.md](https://github.com/peterroe/magpie-usage-display/blob/main/docs/BLE_PROTOCOL.md) 一致：

- `r` 剩余额度百分比，`u` 限额窗口分钟，`q` 重置秒数
- `d` 今日 token，`f` 今日调用，`z` 今日错误，`y` 成功率（千分比），`l` 平均 TTFT
- `m` 最近模型，`h` HTTP 状态，`n` 延迟，`b` 是否失败
- `x` 30 天：会话数、调用数、input、output、cache、reasoning、费用（micro USD）、缓存命中（千分比）、Top 模型、Top 模型调用数

超过 60 秒没有新数据，屏幕显示 `STALE`；没有 WiFi 显示 `OFFLINE`。

---

## 8. 操作

| 动作 | 行为 |
|---|---|
| 左倾 / 右倾 | 上一页 / 下一页 |
| 前倾（GO_FORWORD） | 下一页 |
| 上倾 / 下倾 | 亮度 +10 / -10 |
| 摇晃（SHAKE） | 立即刷新 UI |
| 后仰（RETURN） | 退出 APP |
| 30 秒无操作 | 背光关闭；任意手势唤醒 |

四页：

1. **Overview**：剩余额度、窗口/重置、调用/错误/成功率/今日 token、最近模型
2. **Requests**：今日调用、成功率、错误、平均 TTFT、今日 token、最近请求
3. **Sessions**：30 天会话、调用、token、估算费用、Top 模型
4. **Context**：缓存命中、input/output/cache/reasoning、总 token

---

## 9. 内存与限制

- 只用 WiFi，没有加 BLE；内部 DRAM 余量约 50–70 KB（估算），比 BLE 方案安全。
- LVGL 使用 AIO 默认的 `malloc`（内部堆），四页共约 30 个 label；如果后续加图/动画导致 OOM，
  可把 `LV_MEM_CUSTOM_ALLOC` 换成 PSRAM 分配器，或减少常驻页面。
- 没有 OTA；更新需要 USB 烧录。
- 240×240 是重新排版，不是把 480×480 缩小；如果觉得字小，可改
  `magpie_gui.c` 里的坐标和字号（`lv_font_montserrat_20/48`）。
- 没有触摸；翻页依赖 QMI8658 手势，延迟约 200–400 ms。
- HTTP 端口固定 8081；AIO 的 WebServer 仍占用 80，不冲突。
- 没有做 HTTPS/鉴权；只建议在可信局域网使用。需要的话可以加 `X-Magpie-Token` 校验
  （当前 `tools` 已支持发送，固件端尚未强制校验）。

---

## 10. 已知待办

- Companion 的 HTTP 桥目前是独立脚本；也可以直接把 `magpie-usage-display/companion/codex_display/ble.py`
  替换成 HTTP sender，做成 launch agent。
- 如果要长期后台运行，参考原项目的 `install_launch_agent.py`，把 `magpie_http_bridge.py`
  包一层 LaunchAgent。
- 如果要加 BLE 而不是 HTTP，参考前面的技术分析：优先 NimBLE，并把 LVGL 对象放 PSRAM。





