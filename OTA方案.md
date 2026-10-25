# HoloCubic WiFi OTA 升级方案(开发中)

记录给 HoloCubic 25.4mm AIO 增加 WiFi 无线烧录的设计与试验过程。
代码目前全部在 `ota/` 目录(不入仓库),验证通过后按需并入主工程目录提交。

配套文件:

- `ota/FLASH_OTA_8MB.csv` 双 app 分区表
- `ota/platformio_ota.ini` OTA 专用构建环境
- `ota/src/main_ota.cpp` OTA 桥试验固件(阶段一)
- `ota/flash.ps1` 统一烧录入口

## 1. 原理

"WiFi 烧录"就是 ESP32 的 OTA 升级:

1. flash 里要保持**两个 app 分区**(`ota_0` / `ota_1`),系统从其中一个启动;
2. 收到新固件后,写入**另一个分区**;
3. `otadata` 标记指向新分区,复位后 bootloader 引导新固件;
4. 新固件跑起来确认可用后,自行把标记翻回更新位;失败可回滚旧分区。

分区表本身不能被运行中的系统重写,所以**从单槽切到双槽只能 USB 烧一次**,
之后任何升级(包括再次修改代码)都可以完全脱离 USB 线。

## 2. 分区表调整(FLASH_OTA_8MB.csv)

原 `FLASH_8MB.csv` 只有一个 6.25MB app 槽,OTA 无处落新固件。改为:

| 分区 | 偏移 | 大小 | 说明 |
|---|---|---|---|
| nvs | 0x9000 | 20 KB | 配置存储(不变) |
| otadata | 0xe000 | 8 KB | OTA 启动标记(不变) |
| app0 | 0x10000 | 3.25 MB | slot A(ota_0) |
| app1 | 0x340000 | 3.25 MB | slot B(ota_1,新增) |
| spiffs | 0x670000 | 1.5 MB | 文件系统(由 1.56MB 略缩) |

容量核算:当前固件 3,068,480 B < 3.25 MB,余量约 180 KB,**偏紧**:
后续 UI/字体增长需同时裁剪(再关上游无用 APP、子集化资源),
双槽叠好后闪存余量才能稳定支撑 OTA。8 MB flash 无法再让出更多。

## 3. 两阶段落地

### 阶段一:OTA 桥试验固件(本轮内容)

- `ota/platformio_ota.ini`:复用主工程整棵 src 树,但用 build_src_filter
  去掉 `main.cpp` / `HoloCubic_AIO.cpp` 两个入口,替换为 `ota/src/main_ota.cpp`;
- 试验固件只做三件事:连 WiFi(SSID `<your-ssid>`)、提供
  **ArduinoOTA**(可用 `pio upload --upload-port <IP>` 直接网络烧)和
  **HTTP 上传通道**:
  - `GET :8083/` 说明页
  - `POST :8083/firmware`(raw bin,PC 脚本用)
  - `GET/POST :8083/update`(HTTPUpdateServer 标准表单页,浏览器可拖)
- 收到 bin 后走 `Update.begin/write/end` 写入**活动分区之外的另一个槽**,
  成功即自动重启切换。

坑记录:

- PlatformIO 在中文 Windows 上用 GBK 读分区 CSV,中文注释直接 `UnicodeDecodeError`
  ——分区表文件必须纯 ASCII;
- build_src_filter 需同时排除两个入口文件,否则链接 `multiple definition of setup()/loop()`。

### 阶段二:并入主固件(待验证后)

把 OTA 处理器挂进 DeepSeek app 的常驻流程:

1. `deepseek.cpp` 的 WiFi 判活处顺带 `ArduinoOTA.handle()` +
   `HTTPUpdateServer`(与 `:8082` 共用或新增端口);
2. 只在 app 前台闲置(30 s 无操作灭屏)时执行大块写入,避免拖慢 LVGL 帧;
3. `ota/flash.ps1` 成为主力升级脚本:先 `pio run` 出 bin,再 POST 到设备;
4. 以下事项确认后手工移入主工程目录提交仓库:
   - `FLASH_OTA_8MB.csv` 替换/并列 `FLASH_8MB.csv`
   - `platformio.ini` 增加 `ota` 相关可选项
   - OTA 入口/挂钩代码并入 `src/`

## 4. 使用

```powershell
# 首次(仅一次,USB):重刷分区表 + 阶段一 OTA 桥固件
ota\flash.ps1 -Port COM3 -First

# 之后每次升级(WiFi):
#   1) 修改 src 正常开发           (固件真正合流后进入主 env 构建)
#   2) ota\flash.ps1 -Host 192.168.1.4
#      脚本自动编译 → POST 到 :8083/firmware → 设备自动重启跑新固件
```

升级期间设备屏上无特殊 UI(阶段一),靠 PC 端返回 `200/OK` 判断;
`ota/flash.ps1` 失败时回落 `pio upload --upload-port <IP>`(ArduinoOTA 通道)。

## 5. 约束与风险

- USB 串口芯片不支持 ESP32-S3 的 ROM 下载自动进 BOOT 时,USB 烧录本身
  需要手动按 BOOT;OTA 则**完全不依赖 BOOT 键**;
- 双固件槽下,允许"升级失败自动回滚",但本试验固件未接回滚校验
  (阶段二并入 main 后,建议校验 bin 的 SHA-256 或版本号);
- 8 MB flash 的余量紧张,大改动前先 `python -m platformio run` 看百分比,
  超过 3.25 MB 就得裁剪;
- 升级断电/断网风险:写入中途断电时旧分区仍完好,重启后仍是旧固件,安全。

---

## 6. OTA 到底"升级了什么":整机 vs 单个 APP

这一节是常被误解的地方,单独讲清楚,顺带给出日常升级的标准操作流程(SOP)。

### 6.1 概念:两个"app"完全不同

ESP32 语境里 "app" 有两个含义,混用就会得出错误结论:

| 说法 | 含义 | 边界 |
|---|---|---|
| **app 分区**(OTA 层面) | flash 里装"整个程序镜像"的槽(ota_0/ota_1) | 一个 bin 装下 bootloader 之后的一切:系统控制、WiFi、LVGL、屏幕驱动、**全部内置 APP** |
| **APP 应用**(HoloCubic 层面) | 主菜单里的一个个功能(DeepSeek / 天气 / 设置 …) | 全部**编译进同一个 bin**,不存在独立安装包 |

结论:**ESP32 的 OTA 永远是整机固件替换,不存在"只升级 DeepSeek 这个 APP"。**
`firmware.bin`(约 3.08 MB)里同时包含整个系统与 6 页 DeepSeek UI;
刷它等于把整台设备的程序整体换成新编译的那份。
之所以看起来"只有 DeepSeek 在变",是因为这轮改动集中在它身上。

### 6.2 写入过程:双槽交替,不碰配置区

```
0x0000   bootloader          不参与 OTA(仅在刷写时更新)
0x9000   nvs        20 KB   ← WiFi 配置、APP 设置;OTA 完全不碰,升级后配置保留
0xE000   otadata     8 KB   ← "这次从哪个槽启动"的指针
0x10000  app0(ota_0) 3.25 MB ┐ 两个槽互为备份
0x340000 app1(ota_1) 3.25 MB ┘ 每次写"正在运行的那个之外"的另一个
0x670000 spiffs      1.5 MB ← 文件系统(截图/资源等);OTA 也不碰
```

一次升级的完整时序:

1. 设备运行 app0 → 新固件**整体写入 app1**(此刻 app0 原样保留);
2. 写完后改写 `otadata` 指向 app1;
3. 重启 → bootloader 依据 otadata 启动 app1 = **新整机固件**;
4. 下次升级再写回 app0,如此交替,旧槽永远是"上一版可用固件"。

因此:

- 升级**不会**清空 WiFi/APP 配置(它们在 nvs);
- 升级**不会**动 spiffs 里的文件;
- 断电/断网中断时,otadata 尚未切换,重启仍是旧固件(安全);
- 想回退时,理论上再刷一次旧 bin 即可(走同一通道)。

### 6.3 三条上传通道(本质是同一个 Update API)

| 通道 | 载体固件 | 端点 | 状态 |
|---|---|---|---|
| 阶段一 原始上传 | OTA 桥固件(不点屏,黑屏正常) | `POST /firmware` @ :8083 | 已实测通过 |
| 阶段一 表单页 | 同上 | `GET/POST /update` @ :8083 | 浏览器可拖 bin |
| 阶段二 合体固件 | **6 页 DeepSeek UI + 后台 OTA** | `POST /firmware` @ :8082 + ArduinoOTA | 代码已备好(`ota/stage2/`) |

三者都是:`Update.begin(UPDATE_SIZE_UNKNOWN)` → `Update.write(chunk)` →
`Update.end(true)`,把 bin 分块写进非活动槽。`ota/flash.ps1` 只是把
"编译 + POST + 失败回落 ArduinoOTA"串成一条命令,本身不参与写 flash。

### 6.4 以后升级怎么做(SOP)

日常升级固件(免插线):

```powershell
cd E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_2.0
# 改完代码后:
ota\flash.ps1 -Target 192.168.1.4
# 等价手动方式(合体固件,端口 8082):
#   python -m platformio run
#   Invoke-WebRequest "http://192.168.1.4:8082/firmware" -Method POST `
#       -InFile .pio\build\esp32-s3-devkitc-1\firmware.bin `
#       -ContentType application/octet-stream
# 阶段一桥固件另可用浏览器打开 http://<ip>:8083/update 拖 bin
```

脚本行为:`pio run` 编译 → POST 到设备 → 设备写入另一槽 → 自动重启 →
运行新整机固件,全程 20~40 秒。

必须用 USB 的场景(仅这几种):

1. **第一次安装 OTA**:分区表从单槽改为双槽(已做过一次);
2. 以后再改分区表 / bootloader 配置;
3. 设备彻底变砖(OTA 端口都起不来)。

升级时注意:

- 别断电(即使断了,旧槽完好,重启仍能用);
- bin **不能超过 3.25 MB**(当前 3.08 MB,余量仅约 180 KB,再加功能要先裁剪);
- 从未装过 OTA 的单槽设备无法 OTA,必须先 USB `-First`;
- 升级完成后建议 `Invoke-WebRequest http://<ip>:8082/api/ping` 或进 APP 看屏幕确认。

### 6.5 现状与下一步

- `S3-25.4mm_AIO_2.0/src/app/deepseek/deepseek.cpp` 当前仍是**未合体 OTA 的版本**,
  便于先单独验证链路;
- 转正式版只需两条命令:

```powershell
ota\stage2\apply_stage2.ps1        # 备份并替换为 6 页 UI + 后台 OTA 版本
ota\flash.ps1 -Port COM3 -First    # USB 刷一次(分区表 + 合体固件)
```

## 7. 网络范围、安全与一键升级

### 7.1 升级是"推送"还是"拉取"

当前实现是**推送(push)**:电脑主动连设备的 `IP:8083`。
所以判据不是"同一个 WiFi",而是**能不能路由到设备 IP 的 8083 端口**。

| 场景 | 能否升级 | 说明 |
|---|---|---|
| 设备与电脑同局域网 | ✅ | 日常开发用法 |
| 设备在另一个 WiFi / 另一个 AP,但内网互通 | ✅ | 用 IP;mDNS `holocubic.local` 跨子网无法解析 |
| 设备在 NAT 后(异地、别人家网络) | ❌ | 需端口转发 / VPN(Tailscale、WireGuard)/ 内网穿透 |
| 设备有公网 IP(公共网络) | ⚠️ | 能升级,但必须先开鉴权(见 7.2),否则等于公开烧录口 |

**拉取(pull)式未实现**:设备定时请求 `latest.json`(含版本/URL/SHA256)→ 自己下载 →
写另一槽 → 重启。它只要求设备能**出网**,不需要电脑同网、也不需要公网 IP,
适合设备放异地/公共网络的长期部署。要做需要:版本号方案 + 一个托管 bin 的地方
(VPS / GitHub Release / 对象存储)+ 下载与校验逻辑。

### 7.2 安全:token 鉴权(已实现)

- token 通过**编译宏**注入,只写在本地 `ota/platformio_ota.ini`(已被 `.gitignore` 排除,
  不进仓库):`'-DOTA_TOKEN="<your-token>"'`
- 校验方式二选一:
  - 请求头 `X-OTA-Token: <token>`
  - 查询参数 `?t=<token>`(浏览器上传页用这个,方便直接点)
- 未通过 → `401 unauthorized`,上传流直接丢弃,不进入 `Update`
- `ArduinoOTA` 同步设置同一 token 作为密码
- 已验证:无 token `401`,带 header `200`

坑记录:**ESP32 WebServer 必须先 `collectHeaders()`** 注册自定义头,
否则 `header("X-OTA-Token")` 永远读不到值(表现就是"带 token 也 401")。

限制:仍是 **HTTP 明文**,token 会在局域网内明文传输;公网使用建议套 VPN 或换 HTTPS。

### 7.3 一键升级(推荐用法)

```powershell
# 日常:编译 → 推送 → 自动核对 tag
ota\flash.ps1 -Target 192.168.1.4

# 只编译
ota\flash.ps1 -BuildOnly

# 首次安装 OTA(需要 USB,写双槽分区表)
ota\flash.ps1 -First -Port COM3
```

脚本内部:读 `ota/platformio_ota.ini` 里的 `OTA_BUILD_TAG` 与 `OTA_TOKEN` →
`platformio run` → `curl -F` 推送到 `:8083/firmware`(带 token)→ 轮询 `/ver`
直到设备回报相同 tag,才判定成功。

`/ver` 返回四行,用于确认"真的换槽重启过":

```
build=Oct 25 2026 15:37:01
tag=secure-ota2          ← 每次发布改 ini 里的 tag
uptime_s=9               ← 很小 = 刚重启
slot=ota
```
