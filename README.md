# HoloCubic：DeepSeek / OpenCode Go 用量屏 + WiFi OTA 升级

给 [HoloCubic_AIO](https://github.com/ClimbSnail/HoloCubic_AIO)（ESP32-S3 · 240×240 · 8MB flash）
写的**扩展包**：一块桌面小屏实时显示 DeepSeek / OpenCode Go 用量，靠**倾斜手势**翻页，
并且支持**整机固件 WiFi 升级**（不用插 USB）。

> 本仓库只包含自研部分（DeepSeek APP、OTA 服务、PC 模拟器、脚本、文档），
> **不含上游 HoloCubic_AIO 源码与第三方库**。接入方法见 [`integration/README.md`](integration/README.md)。
>
> **原版 HoloCubic 用户请注意**：接入指南里分了两条路径——
> **路径 A** 只装 APP，不用改分区表（最简单）；
> **路径 B** 要开 WiFi OTA，则必须先换成双槽分区表（每槽 3.13MB）、做一次 USB 刷机，
> 并且固件要瘦身到 3.1MB 以内（原版全量约 3.6MB 放不下）。
>
> 📦 **最新版本**：见 [Releases](../../releases/latest)，提供 97 KB 的
> `holocubic-minimal-ext.zip`（只有 DeepSeek + SysInfo 两个目录，解压拖进 `src/app/` 即可用）。

---

## 界面预览（6 页，倾斜翻页）

| ① 余额 | ② 今日消费 | ③ 缓存命中 |
|---|---|---|
| ![page0](docs/pcsim/page0.png) | ![page1](docs/pcsim/page1.png) | ![page2](docs/pcsim/page2.png) |

| ④ 计费时段 | ⑤ OpenCode Go 套餐 | ⑥ Go 模型用量 |
|---|---|---|
| ![page3](docs/pcsim/page3.png) | ![page4](docs/pcsim/page4.png) | ![page5](docs/pcsim/page5.png) |

- 第 5 / 6 页顶部标题会从蓝色 `deepseek` 切换为黑色 `opencode`
- 截图由 `pcsim`（LVGL 8.3 + SDL2 的 PC 模拟器）直接渲染**固件真实 GUI 源码**产出，不是设计稿

另外还带一个**系统信息 / 内存分布**应用（`SysInfo` APP，实时读取芯片 API）：

| SysInfo ① 实时状态 | SysInfo ② 内存分布图 |
|---|---|
| ![sysinfo](docs/pcsim/sysinfo.png) | ![sysinfo_map](docs/pcsim/sysinfo_map.png) |

- ① 内存/闪存占用条、运行时长、WiFi 信号、**芯片温度**、PSRAM、最小堆、主频
- ② **8MB Flash 物理分区图**（BL/NVS/OTA/APP0/APP1/FS 按真实比例着色）
  + 固件 / DRAM / PSRAM 三条占用条 + 最大可分配块（碎片化指标）
- 左右倾斜切换两页，底部小球沿横条滑动指示

---

## 一、DeepSeek APP

| 页 | 内容 |
|---|---|
| 1 余额 | 余额（CNY/USD）、赠送/充值、今日消费、请求数、当前模型 |
| 2 今日消费 | 今日消费、用量、请求数、近七天消费柱状图 |
| 3 缓存命中 | 命中率大字 + 进度条、缓存读取 / 输入 / 输出 / 推理 token |
| 4 计费时段 | 高峰 / 空闲、下次切换倒计时、当前单价、峰谷规则 |
| 5 OpenCode Go | 5h 滚动窗口用量（大字 + 进度条，绿/黄/红三档）、重置倒计时、**近 3 次平均输出速度**、周用量、月用量 |
| 6 Go 模型用量 | 套餐支持模型按**真实用量降序** Top 5 |

### 数据来源：DSH 的 `dsh-cost-meter` 插件

屏幕上的数字**不是**设备去查 DeepSeek 接口得来的，而是来自电脑上
**DSH（DeepSeek Harness）** 的费用统计插件 `dsh-cost-meter`。

这个插件做的事：

- 拦截/记录每一次模型调用（provider、model、输入/输出/缓存 tokens、费用）
- 汇总成按天、按模型、按会话的账本，落盘到
  `~/.dsh/storages/cost-meter/ledger.json`
- 维护余额快照（`balanceRef`）、峰谷时段配置（`peakWindows` / `peakHolidays`）
- 可选开启 **OpenCode Go 订阅额度**：自动从 DSH 凭据库读取 `opencode-go` 的 Key，
  调官方 `https://opencode.ai/zen/go/v1/usage`，拿到 5h / 周 / 月的用量百分比与重置时间

我们用到的账本字段：

| 字段 | 用途 |
|---|---|
| `days[].byProviderModel` | 按天×按模型的 tokens/费用（第 6 页模型排行） |
| `balanceRef` | 余额、赠送、充值（第 1 页） |
| `config.peakWindows` / `peakHolidays` | 峰谷时段与节假日（第 4 页） |
| `config.goQuota` | Go 额度开关与显示设置（第 5 页） |

数据链路：

```
~/.dsh/storages/cost-meter/ledger.json      dsh-cost-meter 维护的账本(只有数字)
        │ ① 本地文件,无密钥
tools/deepseek_bridge.py                    电脑端:解析账本 + 算近3次输出速度
        │ ② 仅在开启 Go 额度时,直连官方
https://opencode.ai/zen/go/v1/usage         5h/weekly/monthly 百分比 + 重置时间
        │ ③ 局域网 HTTP,每 10 秒一次
HoloCubic :8082/api/deepseek                设备只收数字,没有任何 Key
```

- 设备端**没有** API Key / 登录态；即使设备被拿走也拿不到凭据
- OpenCode Go 的 Key 由插件/桥在电脑端读取，不入仓库、不上设备
- 想显示 Go 额度：DSH 里进入「设置 → 费用 → 额度 → OpenCode Go」启用即可
- 不想用 Go 额度：关掉该开关，桥会跳过这一步，其它 4 页照常工作
- 「平均传输速度」= 最近 3 次模型调用的输出速度均值
  （输出 tokens ÷ 相邻调用完成间隔，间隔 >180s 的样本剔除）

---

## 二、手势与小球滑动动画

翻页/反馈全部靠**倾斜设备**，不需要按键。屏幕底部有一条细横条（120×4px）和一颗 10px 小球，
每次动作都会先播一段动画再翻页，让"动作被识别到了"这件事有即时反馈。

这套交互同时用在两个应用上：

| 应用 | 页数 | 小球作用 |
|---|---|---|
| DeepSeek | 6 页 | 左右滑 = 翻页；放大/缩小 = 前后倾反馈 |
| SysInfo | 2 页 | 左右滑 = 在"实时状态 / 内存分布图"之间切换 |

| 手势 | 小球动画 | 页面行为 |
|---|---|---|
| **左倾** | 小球沿横条**向左滑到端点**，暂停 100ms，再滑回中间 | 上一页 |
| **右倾** | 小球沿横条**向右滑到端点**，暂停 100ms，再滑回中间 | 下一页 |
| **上倾 / 前倾** | 横条隐藏，小球**原地放大**（10px → 20px，再缩回） | 无（纯反馈） |
| **下倾 / 后仰** | 横条隐藏，小球原地缩小，随后 | **直接退出 APP** |
| **摇晃** | — | 立即刷新 UI |

动画曲线：`ease_out`，去程 300ms → 停顿 100ms → 回程 300ms。
横条 + 小球默认隐藏，动作后显示约 900ms 自动隐藏。

### 实现方式（LVGL 原生动画，不依赖图片资源）

```c
// 小球是普通 lv_obj(10x10 圆角=LV_RADIUS_CIRCLE),横条是 120x4 的细条
lv_anim_init(&anim);
lv_anim_set_var(&anim, gui.ball);
lv_anim_set_exec_cb(&anim, (lv_anim_exec_xcb_t)lv_obj_set_x);
lv_anim_set_values(&anim, 115, target);   // 中间 x=115 → 端点 x=60/170
lv_anim_set_time(&anim, 300);             // 去程
lv_anim_set_playback_time(&anim, 300);    // 回程
lv_anim_set_playback_delay(&anim, 100);   // 端点停顿
lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
lv_anim_start(&anim);
```

上下倾的小球缩放则用自定义 `exec_cb` 改 `lv_obj_set_size()` + 位置补偿（保持圆心不动），
所以不需要任何 GIF/序列帧，整套动画**零图片资源**、只占几百字节代码。

### 防抖（一次倾斜只算一个动作）

| 参数 | 值 | 作用 |
|---|---|---|
| `*_GESTURE_REARM_MS` | 300 ms | 方向撤销 300ms 后才"重新上膛"，避免一次倾斜连翻多页 |
| `*_GESTURE_COOLDOWN_MS` | 700 ms | 两次动作最小间隔 |
| `*_IDLE_DIM_MS` | 30 s | 无操作关背光，任意手势唤醒（DeepSeek） |
| `*_UI_REFRESH_MS` | 1 s | 数据刷新频率 |

参数位置：`src/app/deepseek/deepseek.cpp`、`src/app/sysinfo/sysinfo_app.cpp` 顶部；
小球尺寸/位置/动画在各自的 `*_gui.c`。

---

## 三、系统级 WiFi OTA（整机固件升级）

**核心特点：不用进任何 APP，也不用插 USB。**

开机时 `setup()` 就把 WiFi 连上并监听 `:8083`，与当前停在哪个 APP/主菜单无关，
所以随时可以推送整机固件。

```
setup():  read_config → ota_service_init()   // 连 WiFi + 起 :8083
loop():   app_controller->main_process() → ota_service_loop()
                                              └─ WebServer / ArduinoOTA 轮询
```

### 升级流程（双 app 分区交替）

```
设备运行 app0 ──写新固件到──> app1(此时 app0 完好,可回滚)
     │                          │
     └── 改 otadata ────────────┘
                    │
              重启 → bootloader 启动 app1 = 新整机固件
```

| 分区 | 偏移 | 大小 |
|---|---|---|
| nvs | 0x9000 | 20K（WiFi/配置，升级不动） |
| otadata | 0xE000 | 8K |
| app0 (ota_0) | 0x10000 | 3.25M |
| app1 (ota_1) | 0x340000 | 3.25M |
| spiffs | 0x670000 | 1.5M（文件系统，升级不动） |

### 端点

| 方法 | 路径 | 说明 |
|---|---|---|
| GET | `/` | 服务信息 |
| GET | `/ver` | `build` / `tag` / `uptime_s` / `slot`，用于确认是否真的换槽重启 |
| GET | `/update` | 浏览器上传页（选择 bin 直接刷） |
| POST | `/firmware` | 固件上传（multipart，需 token） |
| — | ArduinoOTA | `pio run -t upload --upload-port <IP>` |

### 安全

- **token 鉴权**：`X-OTA-Token: <token>` 请求头，或 `?t=<token>` 查询参数
- 未通过 → `401`，上传流直接丢弃，不进入 `Update`
- ArduinoOTA 使用同一 token 作为密码
- token 与 WiFi 密码只存在于本地 `ota/platformio_ota.ini`（已 gitignore），仓库只放 `.example`

### 首次使用：填你自己的 WiFi / token（仓库里没有任何人的凭据）

本仓库**不含**任何 WiFi 名称、密码、token 或固定 IP，全部需要你自己填：

**① WiFi（二选一）**

- **设备配网（推荐）**：设备首次无 WiFi 时会开热点 `HoloCubic_AIO`，
  手机/电脑连上后打开 `http://192.168.4.2` 填 SSID/密码，或在上游的
  「设置 → WiFi」里配置；
- **编译期兜底**（仅调试）：把 `ota/platformio_ota.ini.example` 复制成
  `ota/platformio_ota.ini`，填自己的 SSID/密码到
  `OTA_PROVISION_SSID` / `OTA_PROVISION_PASS`。

**② OTA token（自己生成一个）**

```powershell
# 生成一个随机 token(任选其一)
python -c "import secrets;print(secrets.token_hex(8))"
```

把它填到本地 `ota/platformio_ota.ini` 的 `-DOTA_TOKEN="..."`，
然后重新编译烧录（token 是编译进固件的）。

**③ 设备 IP**

不写死在代码里，升级时用参数指定：

```powershell
ota\flash.ps1 -Target 192.168.1.50   # 换成你设备实际 IP
```

设备 IP 会显示在 DeepSeek APP 底部（如 `192.168.1.50:8082`）。

> ⚠️ `ota/platformio_ota.ini` 含明文 WiFi 密码与 token，**不要提交**。
> 它已在 `.gitignore` 中；仓库里只有 `platformio_ota.ini.example` 模板。

### 一键升级

```powershell
# 编译 → 推送 → 自动核对 tag(约 25 秒)
ota\flash.ps1 -Target 192.168.1.50

# 首次安装(USB,写双槽分区表)
ota\flash.ps1 -First -Port COM3
```

手动等价写法：

```powershell
python -m platformio run --project-conf ota/platformio_ota.ini -e esp32-s3-devkitc-1-app-ota
curl.exe -F "firmware=@.pio/build/esp32-s3-devkitc-1-app-ota/firmware.bin" `
         -H "X-OTA-Token: <token>" http://192.168.1.50:8083/firmware
curl.exe -H "X-OTA-Token: <token>" http://192.168.1.50:8083/ver
```

### 网络范围

推送模式：**电脑要能路由到设备 IP 的 8083 端口**，不要求同一个 WiFi。

| 场景 | 能否升级 |
|---|---|
| 同一局域网 | ✅ |
| 跨子网/另一 AP，但内网互通 | ✅（用 IP，mDNS 跨子网无效） |
| 设备在 NAT 后（异地） | ❌ 需要端口转发 / VPN |
| 设备有公网 IP | ⚠️ 能，但必须先开 token，否则等于公开烧录口 |

---

## 四、仓库结构（单仓库，含三个 APP）

三个 APP 共用同一套固件框架与中文字体，因此放在**同一个仓库**里：
ESP32 一次烧录的是整包固件，若拆成三个仓库，任何一份单独拿出来都编译不出来。

| APP | 目录 | 说明 |
|---|---|---|
| **DeepSeek** | `src/app/deepseek/` | 6 页用量 UI + `:8082` 接收电脑推送的数据 |
| **OTA** | `src/app/ota_app/` + `src/app/ota_service/` | 状态面板 + 系统级升级服务（`:8083`，开机常驻） |
| **SysInfo** | `src/app/sysinfo/` | 2 页系统信息 + 内存分布图 |

```
src/app/deepseek/     DeepSeek APP(6 页 UI、数据解析、中文字体子集)
src/app/ota_app/      OTA 状态面板 APP(显示地址/状态/进度)
src/app/ota_service/  系统级 OTA 服务(开机常驻,:8083)
src/app/sysinfo/      系统信息 APP(RAM/Flash/PSRAM 实时占用 + 内存分布图)
integration/          接入上游的完整改动说明(必读)
ota/                  分区表、OTA 桥固件入口、一键升级脚本
pcsim/                LVGL 8.3 + SDL2 的 PC 模拟器(不插设备调 UI)
tools/                数据桥、内存分布报告、字体生成、调试脚本
docs/                 截图与内存分布图
```

## 五、PC 模拟器（不插设备调 UI）

用 LVGL 8.3 + SDL2 直接编译**固件里的 GUI 源码**，渲染结果就是真机效果：

```powershell
cd pcsim
.\build.ps1                                     # CMake + MinGW 构建
.\build\pcsim.exe ..\docs\pcsim                 # 批量生成 6 页截图
.\build\pcsim.exe ..\docs\pcsim --interactive   # 开窗调试
# ← → 翻页,↑ ↓ 小球,1~6 跳页,Esc 退出
```

## 六、内存占用

`tools/mem_map_report.py` 解析链接器 map，生成方框分布图（含 Flash/RAM/物理分区/Top 单文件）：

![内存分布](docs/mem_report.png)

当前瘦身版：**2,224,960 B / 3.25MB 槽 = 67.9%**
（关闭纪念日/旧版天气/番茄钟/示例模板后，省下约 806KB）

```powershell
python tools/mem_map_report.py     # 每次编译后重跑
```

## 许可与致谢

- 本项目基于 **HoloCubic_AIO 2.1.10.9**（作者 ClimbSnail）的 APP 框架开发，
  仅发布自研扩展部分；上游工程版权归原作者，使用前请自备符合其许可的副本。
- 依赖的第三方库（LVGL、ArduinoJson、TFT_eSPI 等）各有自己的许可证，均未包含在本仓库。
