# HoloCubic：DeepSeek / OpenCode Go 用量屏 + WiFi OTA 升级

给 [HoloCubic_AIO](https://github.com/ClimbSnail/HoloCubic_AIO)（ESP32-S3 · 240×240 · 8MB flash）
写的**扩展包**：一块桌面小屏实时显示 DeepSeek / OpenCode Go 的用量，并且支持整机
固件通过 WiFi 升级（不再插 USB）。

> 本仓库**只包含自研部分**（DeepSeek APP、OTA 服务、PC 模拟器、脚本、文档），
> **不包含上游 HoloCubic_AIO 的源码/资源**。接入方法见 [`integration/README.md`](integration/README.md)。

## 功能

### 1. DeepSeek APP（6 页，左/右倾斜翻页）

| 页 | 内容 |
|---|---|
| 1 | 余额、赠送/充值、今日消费、请求数、当前模型 |
| 2 | 今日消费、用量、请求、近七天柱状图 |
| 3 | 缓存命中率 + 进度条、缓存读取/输入/输出/推理 token |
| 4 | 计费时段：高峰/空闲、下次切换倒计时、当前单价 |
| 5 | **OpenCode Go 套餐**：5h 窗口用量（大字+进度条）、重置倒计时、近 3 次平均输出速度、周/月用量，标题显示黑色 `opencode` |
| 6 | **Go 模型用量**：按真实用量降序 Top 5 |

![DeepSeek Go 页](docs/pcsim/page4.png)

### 2. 系统级 OTA（整机固件 WiFi 升级）

- 开机即连 WiFi 并监听 `:8083`，**不管当前在哪个 APP / 主菜单**都能升级
- 双 app 分区交替写入（ota_0 / ota_1），升级中旧固件完好，断电可回滚
- **token 鉴权**（`X-OTA-Token` 头或 `?t=` 查询参数），ArduinoOTA 通道同样加密
- 端点：`GET /`、`GET /ver`（build/tag/uptime/slot）、`GET /update`（浏览器上传页）、`POST /firmware`
- PC 一键脚本：`ota/flash.ps1 -Target <IP>`（编译 → 推送 → 自动核对 tag）

```powershell
# 日常升级:一条命令,约 25 秒,不用插线
ota\flash.ps1 -Target 192.168.1.4
```

## 数据来源与安全

```
~/.dsh/storages/cost-meter/ledger.json      DSH cost-meter 账本(仅数字)
        │ ①
tools/deepseek_bridge.py                    电脑端:解析账本 + 近3次输出速度
        │ ②  直连官方额度接口
https://opencode.ai/zen/go/v1/usage         5h/weekly/monthly 百分比 + 重置时间
        │ ③  局域网 HTTP,每 10 秒
HoloCubic :8082/api/deepseek                设备只收数字,无任何密钥
```

- 设备端**没有**任何 API Key / 登录态；
- OpenCode Go 的 Key 只在电脑端由桥读取（DSH 凭据库），不入仓库、不上设备；
- OTA 端口带 token 校验，但仍是 HTTP 明文，公网使用建议套 VPN。

## 仓库结构（只含自研部分）

```
src/app/deepseek/     DeepSeek APP(6 页 UI、数据解析、中文字体子集)
src/app/ota_app/      OTA 状态面板 APP
src/app/ota_service/  系统级 OTA 服务(开机常驻)
integration/          接入上游的完整改动说明(必读)
ota/                  分区表、OTA 桥固件入口、一键升级脚本
pcsim/                LVGL 8.3 + SDL2 的 PC 模拟器(不插设备调 UI)
tools/                数据桥、内存分布报告、字体生成、串口/调试脚本
docs/                 截图与内存分布图
OTA方案.md            OTA 设计、分区、踩坑与 SOP
问题原因与改版.md       调试时间线(含历史问题记录)
README_DEEPSEEK.md    DeepSeek APP 详细字段说明
```

## PC 模拟器（不插设备调 UI）

```powershell
cd pcsim
.\build.ps1                        # CMake + MinGW
.\build\pcsim.exe ..\docs\pcsim    # 批量生成 6 页截图
.\build\pcsim.exe ..\docs\pcsim --interactive   # 开窗交互
# ← → 翻页,↑ ↓ 小球,1~6 跳页,Esc 退出
```

## 内存占用

用 `tools/mem_map_report.py` 解析链接器 map，生成方框分布图：

![内存分布](docs/mem_report.png)

当前瘦身版：**2,224,960 B / 3.25MB 槽 = 67.9%**（关闭纪念日/旧天气/番茄钟/示例模板后）。

## 许可与致谢

- 本仓库代码基于 **HoloCubic_AIO 2.1.10.9** 的 APP 框架开发，仅发布自研扩展部分；
  上游工程的版权归其原作者（ClimbSnail）所有，请遵守上游许可证。
- 依赖的第三方库（LVGL、ArduinoJson、TFT_eSPI 等）各有其许可证，未包含在本仓库中。
- 使用本仓库前请自备符合许可要求的上游工程副本。
