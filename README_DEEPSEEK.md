# HoloCubic 25.4mm AIO — DeepSeek 余额/用量 APP

在 240×240 / ESP32-S3 的 HoloCubic 上新增一个 **DeepSeek** APP，显示：

- 余额（CNY/USD）、赠送余额、充值余额、可用状态
- 今日消费、今日 token、调用次数、输出 token
- 缓存命中率、缓存读取 / 输入 / 输出 / 推理 token
- 峰谷时段（当前 高峰 / 空闲、下次切换倒计时、对应单价）
- 最近 7 天消费柱状图（按 cost-meter 已记录的日期）

![DeepSeek 中文 UI 预览](docs/deepseek_ui_preview_zh.png)

![小鲸鱼图标](docs/deepseek_icon_preview.png)

## 1. 数据来源与安全

**设备端没有 API Key，也没有 platform userToken。**

数据来自本机 DSH 的 `dsh-cost-meter` 插件维护的账本：

```text
~/.dsh/storages/cost-meter/ledger.json
        │  本地文件，只有余额/用量/价格，不含密钥
        ▼
tools/deepseek_bridge.py
        │  局域网 HTTP，只发数字
        ▼
HoloCubic :8082/api/deepseek
```

- `dsh-cost-meter` 已经在本机安装并在更新账本。
- 账本里有 `balanceRef`、`days`、`input/output/cacheRead/cacheWrite/reasoning`、`calls`、`costCny`、`peakWindows`、`peakHolidays`。
- 我们的 bridge **只读这个本地 JSON**，不调用 DeepSeek 平台私有接口，不需要 `DEEPSEEK_USER_TOKEN`，也不需要 `DEEPSEEK_API_KEY`。
- 设备只收到余额/用量数字；即使设备被拿走，也拿不到 Key 或登录态。

> 为什么不把 Key 放设备：ESP32-S3 flash 未加密，USB 可整片读出；设备 HTTP 也没有强鉴权。Key 放 Mac 的 DSH 凭据里是最安全的。

## 2. 编译与烧录

```bash
cd S3-25.4mm_AIO_1.0
pio run -e esp32-s3-devkitc-1
```

本次编译结果：

```
RAM:   36.1% (118224 / 327680 bytes)
Flash: 57.5% (3769749 / 6553600 bytes)
firmware.bin: 3,770,112 bytes
```

烧录（没有 OTA，分区表不变）：

```bat
cd firmware
flash.bat COM3
```

USB 不稳定时用分块烧录：

```bash
python tools/flash_chunks.py
```

## 3. 使用

1. 在 HoloCubic 主菜单找到 **DeepSeek** APP，进入。
2. 屏幕底部显示 IP，例如 `192.168.1.50:8082`。
   - 没有 WiFi 时自动开热点 `HoloCubic_AIO`，地址 `192.168.4.2:8082`。
3. 电脑上运行：

```bash
python tools/deepseek_bridge.py --device http://192.168.1.50:8082 --interval 10
```

先测一次：

```bash
python tools/deepseek_bridge.py --once
python tools/deepseek_bridge.py --device http://192.168.1.50:8082 --once
```

4. 如果想开机直接进 DeepSeek：在 HoloCubic 的 WebServer 配置页把
   **“开机自启的 APP 名字”** 填成 `DeepSeek`。

## 4. 手势

| 手势 | 行为 |
|---|---|
| 左倾 / 右倾 | 上一页 / 下一页；底部横条出现，小球水平滑到端点再回中 |
| 上倾 / 前倾 | 横条隐藏，小球原地放大，模拟向前 |
| 下倾 / 后仰 | 横条隐藏，小球原地缩小，模拟向后；按住约 1.6 s 退出 APP |
| 摇晃 | 立即刷新 UI |
| 30 秒无操作 | 关背光，手势唤醒 |

### 防抖和底部指示条

- 一次倾斜只允许一个动作：方向撤销 **600 ms** 后才重新上膛；
- 两次动作至少间隔 **1000 ms**；
- 左倾加 **260 mg ≈ 15°** 死区，避免轻微晃动触发；
- 左右翻页：横条 + 小球水平滑动（300 ms 到端点，停 100 ms，300 ms 回中）；
- 前后运动：横条隐藏，小球原地放大/缩小（同样 300/100/300 ms），**不缩放页面内容**；
- 底部指示条默认隐藏，动作后约 900 ms 自动隐藏；
- 小球/横条位置和尺寸在 `src/app/deepseek/deepseek_gui.c` 里调整；
- 防抖参数在 `src/app/deepseek/deepseek.cpp` 顶部：

```c
#define DEEPSEEK_GESTURE_REARM_MS 600UL
#define DEEPSEEK_GESTURE_COOLDOWN_MS 1000UL
#define DEEPSEEK_RETURN_HOLD_MS 1600UL
#define DEEPSEEK_LEFT_DEADZONE_MG 260
```

四页：

1. **余额**：余额、CNY/USD、赠送/充值、今日消费、请求数、当前模型
2. **今日消费**：今日消费、用量、请求、近七天柱状图
3. **缓存命中**：命中率、进度条、缓存读取/输入/输出/推理
4. **计费时段**：高峰 / 空闲、下次切换倒计时、当前单价、峰谷规则

## 5. 统计口径

- 余额：`balanceRef.total / granted / topped`（cost-meter 从 DeepSeek 余额接口更新）
- 今日：`days[today]` 的 `input/output/cacheRead/cacheWrite/reasoning/calls/costCny`
- 缓存命中率：`cacheRead / (cacheRead + input)`
- token：`input + output + cacheRead + cacheWrite + reasoning`
- 峰谷：读 cost-meter 的 `peakWindows`（UTC 小时，1–4、6–10）和 `peakHolidays`；
  即北京时间周一至周五 09:00–12:00、14:00–18:00 为高峰，节假日/周末为空闲。
- 单价（CNY / 1M tokens，官方当前价）：

| 模型 | 时段 | 缓存命中 | 缓存未命中 | 输出 |
|---|---|---:|---:|---:|
| deepseek-flash | 空闲 | 0.02 | 1 | 4 |
| deepseek-flash | 高峰 | 0.04 | 2 | 8 |
| deepseek-v4-pro | 空闲 | 0.15 | 4.5 | 13.5 |
| deepseek-v4-pro | 高峰 | 0.30 | 9 | 27 |

## 6. 限制

- 账本只保留 cost-meter 实际记录的日期（当前只有最近 2 天），7 天柱状图会补齐空位；
  月份统计是“账本内本月已记录”的合计，不是平台账单。
- 余额来自 `balanceRef`，如果 cost-meter 很久没刷新，会显示 `STALE`。
- 设备 HTTP `:8082` 目前无鉴权，只建议在可信局域网使用。
- 数据不包含 DeepSeek 平台侧未在本机产生的消费（例如其他机器/网页直接用 API）。
- 如果以后要在没有 DSH 的机器上用，可以给 bridge 加“直连 `/user/balance`”模式，
  但那样需要 API Key；默认不使用。

## 7. 中文 UI 与图标

- 中文字体由 `SimHei` 用 `lv_font_conv` 生成子集：
  - `font_zh18.c`：18px 正文
  - `font_zh24.c`：24px 标题/状态
  - `font_zh40.c`：40px 峰谷状态
- 数字仍用 LVGL 自带 Montserrat 48/20，避免中文数字比例不协调。
- APP 图标使用本机 `dsh-whale-widget` 的小鲸鱼插件图标（128×128 RGB565），
  见 `docs/deepseek_icon_preview.png` 和 `src/app/deepseek/deepseek_ico.c`。

## 8. UI 参考

240×240 的卡片式布局参考了：

- LVGL 官方 `lv_demo_widgets` 的卡片/仪表盘组织方式
- SquareLine Studio 的暗色 dashboard 示例
- DSH DeepSeek 插件的字段分组（余额 / 今日 / 缓存 / 峰谷）

所有控件用 LVGL 8.3 原生 `lv_obj`/`lv_label` 重画，没有直接复制第三方 UI 资源。

## 9. 文件

- `src/app/deepseek/`：APP、JSON 解析、240×240 UI、图标
- `tools/deepseek_bridge.py`：账本 → 设备
- `tools/flash_chunks.py`：USB 不稳时的分块烧录
- `firmware/`：最终固件






