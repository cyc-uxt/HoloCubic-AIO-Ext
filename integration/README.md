# 接入指南：把扩展装进原版 HoloCubic

面向"手上是原版 HoloCubic（官方/上游固件），想加上 DeepSeek / SysInfo / OTA"的人。

> 本仓库**不含**上游 HoloCubic_AIO 源码，请自备与其许可证相符的工程副本。

---

## 0. 先确认三件事

| 检查项 | 怎么查 | 影响 |
|---|---|---|
| **Flash 大小**：8MB 还是 16MB | 上游 `platformio.ini` 里的 `board_upload.flash_size`，或看模块型号（N8R8 = 8MB） | 决定用哪张分区表、能不能开双槽 OTA |
| **上游版本** | 2.1.10.9（本项目验证过的版本） | 版本差异过大时 `app_conf.h` / `HoloCubic_AIO.cpp` 结构可能不同 |
| **能否接受一次 USB 刷机** | — | 改分区表必须 USB；不改分区表也需要 USB 首次安装 |

**关键差异：原版只有一个 app 分区（6.25MB）。**
OTA 升级需要两个槽交替写入，所以一旦开 OTA，单槽就变成 **3.13MB / 槽**。
原版全量固件约 3.6MB，**放不进双槽**，必须先瘦身。

---

## 路径 A：只装 APP，不开 OTA（最简单，推荐先做）

适合：只想看 DeepSeek 数据、看内存；升级仍用 USB。

- 分区表：**不用改**（沿用上游 `FLASH_8MB.csv`，单槽 6.25MB）
- 改动量：复制 2 个目录 + 注册 2 行
- 首次仍然要 USB 烧一次（因为加进了新代码）

**最快的做法**：直接下载 [`holocubic-minimal-ext.zip`](holocubic-minimal-ext.zip)（97 KB），
解压得到 `deepseek/` + `sysinfo/` + 一份三步说明，拖进 `src/app/` 即可。
（zip 由 `tools/make_minimal_pkg.py` 生成，源码更新后可重新打包。）

不想用 zip 就按下面「三、通用步骤」手工做，然后跳过第四节。

---

## 路径 B：连 OTA 一起装（免线升级）

适合：希望以后改完代码直接 WiFi 推送。代价是分区表要换、固件要瘦身。

### B1. 空间预算（必须先算）

| 项 | 大小 |
|---|---|
| 单槽（原版） | 6.25 MB |
| 双槽每槽（8MB flash） | **3.13 MB** |
| 双槽每槽（16MB flash） | **7.00 MB** |
| 本项目瘦身后固件 | 2.16 MB ✅ |
| 上游全量固件（未裁剪） | ≈3.6 MB ❌ 放不进 8MB 双槽 |

结论：**8MB 机器必须先裁剪 APP**，把固件压到 3.1MB 以下（本项目关掉了
纪念日/旧版天气/番茄钟/示例模板等，省了约 800KB）。

### B2. 选择分区表

| Flash | 用哪张 | 布局 |
|---|---|---|
| 8MB | `ota/FLASH_OTA_8MB.csv` | app0 3.13M + app1 3.13M + spiffs 1.5M |
| 16MB | `ota/FLASH_OTA_16MB.csv` | app0 7M + app1 7M + spiffs 1.94M |

在 `platformio.ini` 里指向它：

```ini
board_build.partitions = ota/FLASH_OTA_8MB.csv
board_upload.flash_size = 8MB
```

### B3. 首次必须 USB 刷机（一次性）

分区表运行时无法自改，所以第一次只能插线：

```bash
python -m platformio run -e esp32-s3-devkitc-1 -t upload --upload-port COM3
```

**这次刷机会带来三个副作用，务必提前知道：**

1. **SPIFFS 分区位置/大小变了**（0x650000/1.5M → 0x670000/1.47M），
   原文件系统会被判为无效并**自动格式化**——如果里面有图片/配置，先备份；
2. **WiFi 配置需要重新填**（nvs 一般保留，但换了分区表后建议重进设置页确认）；
3. 原来的"开机自启 APP"设置可能失效，需要重新指定。

### B4. 刷完之后的升级流程

```powershell
# 改完代码 → 编译 → WiFi 推送 → 自动核对版本
ota\flash.ps1 -Target <设备IP>
```

设备会把自己的 IP 显示在 DeepSeek APP 底部（`:8082`）；OTA 服务监听 `:8083`，
**开机即在**，不需要进任何 APP。

---

## 三、通用步骤（两条路径都要做）

### 1. 复制目录到上游的 `src/app/`

```
src/app/deepseek/     DeepSeek APP（6 页）
src/app/sysinfo/      SysInfo APP（2 页：实时状态 + 内存分布图）
src/app/ota_app/      OTA 状态面板（开 OTA 才需要）
src/app/ota_service/  系统级 OTA 服务（开 OTA 才需要）
```

### 2. 打开开关：`src/app/app_conf.h`（末尾 `#endif` 之前）

```c
#define APP_DEEPSEEK_USE 1
#if APP_DEEPSEEK_USE
#include "app/deepseek/deepseek.h"
#endif

#define APP_SYSINFO_USE 1
#if APP_SYSINFO_USE
#include "app/sysinfo/sysinfo.h"
#endif

#define APP_OTA_USE 1          // 路径 A 不需要
#if APP_OTA_USE
#include "app/ota_app/ota_app.h"
#endif
```

### 3. 注册 APP + 启动系统级 OTA：`src/HoloCubic_AIO.cpp`

```c
// 顶部
#include "app/ota_service/ota_service.h"   // 仅路径 B

// setup()：读完配置之后
ota_service_init(app_controller);            // 仅路径 B(传 controller,不是 sys_cfg)

// 注册 APP（和其它 app_install 放一起）
app_controller->app_install(&deepseek_app);
app_controller->app_install(&sysinfo_app);
app_controller->app_install(&ota_app);        // 仅路径 B

// loop() 末尾
ota_service_loop();                            // 仅路径 B
```

### 4. 编译

```bash
python -m platformio run -e esp32-s3-devkitc-1
```

看输出的 `Flash: [====   ] xx.x%`：路径 B 要求 **≤ 3.1MB**（8MB 机器）。

---

## 四、DeepSeek 数据从哪来（必须电脑端配合）

设备本身不联网查 DeepSeek，数字由电脑上的桥推送：

```
DSH 的 dsh-cost-meter 账本  →  tools/deepseek_bridge.py  →  设备 :8082
```

1. 电脑需安装 **DSH（DeepSeek Harness）+ `dsh-cost-meter` 插件**（它负责记账）；
2. 进入 DeepSeek APP，屏幕底部会显示设备 IP；
3. 电脑运行：

```bash
python tools/deepseek_bridge.py --device http://<设备IP>:8082 --interval 10
```

- 没有 DSH 也没关系：设备只会显示 `无数据`，**SysInfo / OTA 完全不受影响**；
- 想显示 OpenCode Go 额度：在 DSH 里开启「设置 → 费用 → 额度 → OpenCode Go」。

---

## 五、常见问题

| 现象 | 原因 / 解决 |
|---|---|
| 编译报 `multiple definition of setup()` | 用的是 OTA 桥环境（它排除了 `main.cpp`/`HoloCubic_AIO.cpp`），正常固件别用那个 env |
| 烧完开机黑屏 | 可能刷成了 `ota/src/main_ota.cpp` 那套**桥固件**（它不点屏，只做 OTA） |
| `Flash` 超 100% / 链接失败 | 双槽放不下：关掉不用的 APP（`app_conf.h` 里置 0），或改用 16MB 分区表 |
| OTA 推送返回 401 | 固件里的 token 与脚本不一致；token 编译进固件，改完要重新烧 |
| OTA 推送返回 200 但版本没变 | 必须用 `curl -F`（multipart）；`application/octet-stream` 原始体不会被当作上传处理 |
| 升级后设备失联 | 系统级 OTA 服务会开机自连；若没连上，检查 WiFi 配置是否还在 |
| 屏幕中文变方块 | 字体是子集，新增中文文案需用 `tools/regen_font_zh18.py` 重新生成 |
