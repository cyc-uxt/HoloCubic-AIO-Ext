# HOLOCUBIC_AIO_deepseek

基于 **[HoloCubic_AIO](https://github.com/.../HoloCubic_AIO)(AIO 2.1.10.9)** 全能小实物项目的二次开发仓库。
在上游 25.4mm / ESP32-S3 / 240×240 固件基础上,保留了整机框架(系统控制、WiFi 控制、LVGL 8.3、
IMU 手势、屏幕驱动等),并为工程项目新增/改造了以下 APP 扩展:

## ✨ DeepSeek APP(本项目主线)

在 240×240 的 HoloCubic 上新增一个 **DeepSeek** 应用,把本机 DeepSeek/OpenCode 的
用量情况搬上桌面小屏。共 **6 个页面**(左/右倾斜翻页):

| # | 页面 | 内容 |
|---|------|------|
| 1 | 余额 | CNY/USD 余额、赠送/充值、今日消费、请求数、当前模型 |
| 2 | 今日消费 | 今日消费金额、用量、请求、近七天消费柱状图 |
| 3 | 缓存命中 | 缓存命中率大数字 + 进度条、缓存读取/输入/输出/推理 token |
| 4 | 计费时段 | 高峰/空闲状态、下次切换倒计时、当前单价、峰谷规则 |
| 5 | **OpenCode Go 套餐** | 5h 滚动窗口用量大数字 + 进度条(绿/黄/红三档)、重置倒计时、平均速度(近 3 次真实流式输出)、周用量、月用量,标题显示黑色 `opencode` |
| 6 | **Go 模型用量** | 套餐支持模型按真实用量降序 Top 5(名称 + token 用量) |

![DeepSeek 中文 UI 预览](docs/pcsim/page4.png)

### 数据来源与安全

**设备端没有 API Key,也没有 platform userToken。**

```text
~/.dsh/storages/cost-meter/ledger.json        DSH cost-meter 账本(仅数字,无密钥)
        │  ①
tools/deepseek_bridge.py                      电脑端桥:解析账本 + 近3次输出速度
        │  ②  直连官方额度接口(仅 Go 订阅额度)
https://opencode.ai/zen/go/v1/usage           5h / weekly / monthly 百分比 + resetsAt
        │  ③  局域网 HTTP,每 10 秒一次
HoloCubic :8082/api/deepseek                  设备只收数字,无密钥
```

- DeepSeek 部分和 OpenCode Go 部分都**不需要任何 Key 放到设备上**;
- OpenCode Go 的 API Key 只在电脑端由桥从 `~/.dsh/.credentials.yaml` 读取
  (DSH 费用面板用的是同一个),不会进仓库、不会上设备;
- 设备 HTTP 无强鉴权,只建议在可信局域网使用。

### 电脑端 Python 桥 `tools/deepseek_bridge.py`

在电脑上常驻运行,是设备的唯一数据源:

- 解析 DSH `dsh-cost-meter` 账本(余额 / 今日 / 峰谷价格 / 模型统计);
- 「平均传输速度」按**近 3 次模型调用**的真实输出速度取平均
  (输出 tokens ÷ 相邻调用完成时刻间隔,>180 s 有工具等待的样本剔除);
- OpenCode Go 部分直接调用官方 `zen/go/v1/usage` 端点;
- 打包成一条 JSON 每 10 秒 POST 到 `http://<设备IP>:8082/api/deepseek`。

```bash
# 常驻推送
python tools/deepseek_bridge.py --device http://192.168.1.4:8082 --interval 10
# 只看一包 JSON(打印不发送)
python tools/deepseek_bridge.py --once
```

### 手势与防抖(上游 AIO 中的 IMU 框架 + 本仓库参数化)

| 手势 | 行为 |
|---|---|
| 左倾 / 右倾 | 上一页 / 下一页;底部横条出现,小球水平滑到端点再回中 |
| 上倾 / 前倾 | 小球原地放大(前进感) |
| 下倾 / 后仰 | 小球原地缩小;**直接退出 APP**(快速返回) |
| 摇晃 | 立即刷新 UI |
| 30 s 无操作 | 关背光,任意手势唤醒 |

防抖设计在 `src/app/deepseek/deepseek.cpp` 顶部可调:

- 一次倾斜只触发一个动作,方向撤销 **300 ms** 后才重新上膛;
- 两个动作至少间隔 **700 ms**;
- 底部小球/横条只在动作期间显示约 900 ms,自动隐藏;
- 所有尺寸/位置在 `src/app/deepseek/deepseek_gui.c`。

### PC 端模拟器 `pcsim/`(开发必备)

不插设备也能调 UI:用 LVGL 8.3 + SDL2 逐张渲染**固件的真实 GUI 源码**,
一键生成 `docs/pcsim/page0..5.png` 六页截图;也可以 `--interactive` 开窗交互:

```bash
& .\pcsim\build.ps1                    # CMake + MinGW 构建
& .\pcsim\build\pcsim.exe docs\pcsim   # 无头批量截图
& .\pcsim\build\pcsim.exe docs\pcsim --interactive   # 开窗调试
                                       # ← → 翻页,↑ ↓ 小球,1-6 跳页,Esc 退出
```

## 🗂 仓库结构

```
src/app/deepseek/     DeepSeek APP(6 页 UI + HTTP server + JSON 解析)
tools/deepseek_bridge.py  电脑端数据桥(账本 + Go 官方额度 → 设备)
pcsim/                LVGL8.3 + SDL2 PC 模拟器(CMake/MinGW)
firmware/             参考烧录固件 + 分区表
src/… /lib/…          其余为上游 HoloCubic_AIO 原有框架与驱动(未动)
问题原因与改版.md        完整的调试时间线 / 踩坑记录
README_DEEPSEEK.md    DeepSeek APP 详细说明(数据字段、编译烧录、安全)
README_MAGPIE.md      前身 Magpie 用量看板说明
```

## 🚀 编译烧录

```bash
python -m platformio run -e esp32-s3-devkitc-1
python -m platformio run -t upload --upload-port COM3    # USB 烧录
# USB 不稳时:python tools/flash_chunks.py
```

> 固件会禁用上游少量_UNUSED 工程 APP(2048/贪吃蛇/心跳等,见
> `src/app/app_conf.h` 以宏关闭)以腾出 flash(固件约 3.07 MB / 6.25 MB app 分区)。
> WiFi OTA 升级(双 app 分区)正在本地开发,未并入仓库。

## 🔒 安全底线

- 任何 API Key / userToken **都不进仓库、不进设备**;
- 账本读取仅限余额与用量等统计字段;
- 若你要 fork,先检查 `docs/` 截图与 `问题原因与改版.md` 是否含你的账号信息。
