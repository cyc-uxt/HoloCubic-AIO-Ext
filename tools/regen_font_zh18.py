#!/usr/bin/env python3
"""Regenerate the zh18 glyph subset after the UI adds new Chinese strings.

Reuses the exact lv_font_conv options recorded in the font file header and
merges in the project's known symbol set + the Go page additions.
"""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CONV = ROOT / "tools" / "lvfont" / "node_modules" / "lv_font_conv" / "lv_font_conv.js"
if not CONV.exists():
    # 2.0 工程未复制 node_modules 时,回落到同级 1.0 工程里的同一份工具链
    CONV = ROOT.parent / "S3-25.4mm_AIO_1.0" / "tools" / "lvfont" / \
        "node_modules" / "lv_font_conv" / "lv_font_conv.js"
FONT = r"C:\Windows\Fonts\simhei.ttf"

OLD_SYMBOLS = ("深度求索余额赠送充值今日请求模型消费缓存命中输出推理总计费"
               "时段高峰空闲下次切换未节假日周一至五在线陈旧无数据离近七天"
               "价格当前等待用量记录读取入元百万")
# Go 套餐页(page 4)新增字符:套餐小时重置平均传输速度月剩余空额度订阅
# OTA APP 新增字符:升级接收写入完失败重启固件网络上传进度确认
NEW = "套餐小时重置平均传输速度月剩余空额度订阅升级接收写入完失败重启固件网络上传进度确认识别系统信息内存闪运行时间信号最已堆片温度可用合计主频分布块大区剩余量固件"
symbols = "".join(dict.fromkeys(OLD_SYMBOLS + NEW))  # 去重保序

cmd = [
    "node", str(CONV),
    "--font", FONT, "--size", "18", "--bpp", "4", "--format", "lvgl",
    "--no-compress", "-r", "0x20-0x7F", "--symbols", symbols,
    "--lv-include", "lvgl.h", "--lv-font-name", "font_zh18",
    "-o", "src/app/deepseek/font_zh18.c",
]
print(" ".join(cmd)[:120], "...")
rc = subprocess.run(cmd, cwd=str(ROOT)).returncode
sys.exit(rc)
