#!/usr/bin/env python3
"""HoloCubic 固件内存分布图:解析链接器 map,按模块归并,画成方框(treemap)。

用法:
    python tools/mem_map_report.py [--map PATH] [--out PNG]

输出:
    docs/mem_report.png   左侧 flash 占用方框,右侧 RAM 方块
    控制台打印 Top 模块与 Top 单文件
"""
from __future__ import annotations

import argparse
import re
from collections import defaultdict
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_MAP = ROOT / ".pio/build/esp32-s3-devkitc-1-app-ota/firmware.map"
DEFAULT_OUT = ROOT / "docs/mem_report.png"

# 3.25MB app 槽 + 8MB flash 布局(见 ota/FLASH_OTA_8MB.csv)
APP_SLOT = 0x320000
FLASH_TOTAL = 0x800000
RAM_TOTAL = 327680

# ---- map 解析 -------------------------------------------------------------

# map 里每条贡献有两种写法:
#   1) " .literal.foo"
#      "        0x08000000      0x38 C:/.../libdriver.a(ledc.c.obj)"
#   2) " .text 0x0 0x38 path/to/file.o"
NAME_ONLY = re.compile(r"^\s+(\.[\w.\-$]+)\s*$")
ADDR_SIZE_FILE = re.compile(
    r"^\s+0x[0-9a-fA-F]+\s+0x([0-9a-fA-F]+)\s+(\S+)\s*$")
INLINE = re.compile(
    r"^\s+(\.[\w.\-$]+)\s+0x[0-9a-fA-F]+\s+0x([0-9a-fA-F]+)\s+(\S+)\s*$")

# 不进镜像的段(调试信息/符号表/元数据)
SKIP_SEC_PREFIX = (".debug", ".comment", ".xt.", ".rela", ".symtab",
                   ".strtab", ".shstrtab", ".gnu", ".llvm")


def _skip_section(sec: str) -> bool:
    return sec.startswith(SKIP_SEC_PREFIX)


def parse_map(path: Path):
    """返回 [(section, size, obj_path)]。只统计真正进入镜像的部分。"""
    items = []
    pending = None
    in_body = False
    with path.open("r", encoding="utf-8", errors="replace") as fh:
        for line in fh:
            if not in_body:
                if line.startswith("Linker script and memory map"):
                    in_body = True
                continue
            if line.startswith("Discarded input sections"):
                break
            m = NAME_ONLY.match(line)
            if m:
                pending = m.group(1)
                continue
            m = INLINE.match(line)
            if m:
                sec, size, obj = m.group(1), int(m.group(2), 16), m.group(3)
                pending = None
                if size and not _skip_section(sec):
                    items.append((sec, size, obj))
                continue
            m = ADDR_SIZE_FILE.match(line)
            if m and pending:
                size, obj = int(m.group(1), 16), m.group(2)
                if size and not _skip_section(pending):
                    items.append((pending, size, obj))
                pending = None
    return items


# ---- 分类 -----------------------------------------------------------------

def category(section: str, obj: str) -> str:
    o = obj.replace("\\", "/")

    if "ota_service" in o:
        return "OTA 服务"
    if "ota_app" in o:
        return "OTA APP"
    if "app/deepseek/font_zh" in o:
        return "中文字体(zh18/24/40)"
    if "app/deepseek" in o:
        return "DeepSeek APP"
    is_font = ("lv_font_" in o or "font_fmt" in o or "ch_font" in o
               or "msyh" in o or "ibmplex" in o or "font_zh" in o)
    if ("/lib36b/liblvgl" in o or "lvgl-v8.3" in o):
        return "字体位图:LVGL 内置" if is_font else "LVGL 核心/控件"
    if is_font:
        return "字体位图:APP 自带"
    if "framework-arduinoespressif32" in o:
        m = re.search(r"libraries/([^/]+)/", o)
        if m:
            return f"Arduino 库: {m.group(1)}"
        m = re.search(r"sdk/esp32s3/lib/lib([\w]+)\.a", o)
        if m:
            return f"ESP-IDF: {m.group(1)}"
        if "cores/" in o:
            return "Arduino 核心"
        return "Arduino 其他"

    # ESP-IDF 预编译库(协议栈/加密/WiFi)
    idf_keys = {
        "libnet80211": "WiFi 协议栈(net80211)",
        "libpp": "WiFi 协议栈(pp)",
        "libcoexist": "WiFi 共存",
        "libesp_wifi": "WiFi 驱动",
        "libmbedtls": "TLS(mbedTLS)",
        "liblwip": "TCP/IP(lwIP)",
        "libbt": "蓝牙",
        "libc.a": "newlib C",
        "libgcc": "libgcc",
        "libstdc++": "libstdc++",
        "libfreertos": "FreeRTOS",
        "libesp_system": "ESP 系统",
        "libspi_flash": "Flash 驱动",
        "libhal": "HAL",
        "libdriver": "驱动层",
        "libsoc": "SoC 层",
        "libheap": "堆管理",
        "liblog": "日志",
        "libvfs": "VFS",
        "libnvs_flash": "NVS",
        "libesp_ota": "esp_ota",
        "libapp_update": "app_update",
    }
    for key, name in idf_keys.items():
        if key in o:
            return name

    if "/src/app/" in o:
        app = o.split("/src/app/", 1)[1].split("/", 1)[0]
        return f"APP: {app}"
    if "/src/driver/" in o:
        return "驱动(src/driver)"
    if "/src/sys/" in o:
        return "系统框架(src/sys)"
    if "/src/" in o:
        return "主程序(src 其他)"
    if "/lib7fe/" in o or "libFS" in o:
        return "文件系统(SPIFFS/FS)"
    return "其他(工具链/库)"


FLASH_SKIP = (".bss", ".noinit", ".tbss", ".dram0.bss")


def is_flash_section(sec: str) -> bool:
    return not any(sec.startswith(p) for p in FLASH_SKIP)


def is_ram_section(sec: str) -> bool:
    return sec.startswith((".data", ".bss", ".noinit", ".iram", ".dram0",
                           ".rtc"))


# ---- treemap(squarified) --------------------------------------------------

def squarify(items, x, y, w, h):
    """items: [(name, value, color)] -> [(name, value, color, x, y, w, h)]"""
    rects = []
    items = sorted(items, key=lambda t: -t[1])
    total = sum(i[1] for i in items) or 1
    scale = (w * h) / total
    vals = [(n, v * scale, c) for n, v, c in items]

    def worst(row, side):
        s = sum(r[1] for r in row)
        if s <= 0 or side <= 0:
            return float("inf")
        mx, mn = max(r[1] for r in row), min(r[1] for r in row)
        return max(side * side * mx / (s * s), (s * s) / (side * side * mn))

    def layout_row(row, x, y, w, h, horizontal):
        s = sum(r[1] for r in row)
        out = []
        if horizontal:
            rh = s / w if w else 0
            cx = x
            for n, a, c in row:
                rw = a / rh if rh else 0
                out.append((n, a / scale, c, cx, y, rw, rh))
                cx += rw
            return out, x, y + rh, w, h - rh
        rw = s / h if h else 0
        cy = y
        for n, a, c in row:
            rh2 = a / rw if rw else 0
            out.append((n, a / scale, c, x, cy, rw, rh2))
            cy += rh2
        return out, x + rw, y, w - rw, h

    row = []
    while vals:
        horizontal = w >= h
        side = w if horizontal else h
        if not row or worst(row + [vals[0]], side) <= worst(row, side):
            row.append(vals[0])
            vals.pop(0)
            if not vals:
                out, x, y, w, h = layout_row(row, x, y, w, h, horizontal)
                rects.extend(out)
        else:
            out, x, y, w, h = layout_row(row, x, y, w, h, horizontal)
            rects.extend(out)
            row = []
    return rects


# ---- 绘图 -----------------------------------------------------------------

def font(size: int):
    for p in (r"C:\Windows\Fonts\msyh.ttc", r"C:\Windows\Fonts\msyhbd.ttc",
              r"C:\Windows\Fonts\simhei.ttf"):
        try:
            return ImageFont.truetype(p, size)
        except OSError:
            continue
    return ImageFont.load_default()


PALETTE = [
    "#4EA1FF", "#00E5A0", "#FFB020", "#FF6B81", "#B388FF",
    "#38BDF8", "#FB7185", "#34D399", "#FBBF24", "#A78BFA",
    "#22D3EE", "#F472B6", "#84CC16", "#F97316", "#64748B",
    "#94A3B8", "#0EA5E9", "#10B981", "#EAB308", "#EF4444",
]


def draw_treemap(draw, items, box, title, subtitle, total_label):
    x0, y0, w, h = box
    draw.rectangle([x0, y0, x0 + w, y0 + h], outline="#2A3B4D", width=2)
    draw.text((x0 + 10, y0 + 8), title, font=font(22), fill="#E8F1F5")
    draw.text((x0 + 10, y0 + 36), subtitle, font=font(14), fill="#5A6A78")

    top_pad = 62
    rects = squarify([(n, v, PALETTE[i % len(PALETTE)])
                      for i, (n, v) in enumerate(items)],
                     x0 + 6, y0 + top_pad, w - 12, h - top_pad - 26)

    for i, (name, value, color, rx, ry, rw, rh) in enumerate(rects):
        if rw < 2 or rh < 2:
            continue
        draw.rectangle([rx, ry, rx + rw, ry + rh], fill=color,
                       outline="#0B1220", width=1)
        share = value / rects_total(rects) * 100 if rects else 0
        label = f"{name}"
        detail = f"{value/1024:.0f}K  {share:.1f}%"
        if rw > 74 and rh > 30:
            draw.text((rx + 5, ry + 4), label, font=font(13), fill="#08121F")
            draw.text((rx + 5, ry + 19), detail, font=font(12), fill="#123")
        elif rw > 40 and rh > 14:
            draw.text((rx + 3, ry + 2), detail, font=font(11), fill="#08121F")

    draw.text((x0 + 10, y0 + h - 20), total_label, font=font(13), fill="#5A6A78")


def rects_total(rects):
    return sum(r[1] for r in rects) or 1


def draw_top_files(draw, box, files, count=10):
    x0, y0, w, h = box
    draw.rectangle([x0, y0, x0 + w, y0 + h], outline="#2A3B4D", width=2)
    draw.text((x0 + 10, y0 + 6), "Top 单文件(删这些最省空间)",
              font=font(16), fill="#E8F1F5")
    y = y0 + 32
    for name, size in sorted(files.items(), key=lambda kv: -kv[1])[:count]:
        short = name.split("app-ota/")[-1]
        if len(short) > 52:
            short = "…" + short[-50:]
        color = "#FF6B81" if size > 100 * 1024 else "#94A3B8"
        draw.text((x0 + 8, y), f"{size/1024:7.1f}K", font=font(12), fill=color)
        draw.text((x0 + 74, y), short, font=font(12), fill="#C7D2DA")
        y += 19


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--map", default=str(DEFAULT_MAP))
    ap.add_argument("--out", default=str(DEFAULT_OUT))
    args = ap.parse_args()

    map_path = Path(args.map)
    if not map_path.exists():
        raise SystemExit(f"map not found: {map_path}")

    items = parse_map(map_path)
    flash = defaultdict(int)
    ram = defaultdict(int)
    files = defaultdict(int)
    for sec, size, obj in items:
        cat = category(sec, obj)
        if is_flash_section(sec):
            flash[cat] += size
        if is_ram_section(sec):
            ram[cat] += size
        files[obj] += size

    flash_items = [(k, v) for k, v in flash.items() if v > 4096]
    flash_items.sort(key=lambda kv: -kv[1])
    flash_used = sum(flash.values())
    ram_items = [(k, v) for k, v in ram.items() if v > 512]
    ram_items.sort(key=lambda kv: -kv[1])
    ram_used = sum(ram.values())

    # ---- 绘图 ----
    W, H = 1600, 1110
    img = Image.new("RGB", (W, H), "#070B12")
    d = ImageDraw.Draw(img)

    d.text((28, 18), "HoloCubic 固件内存分布",
           font=font(30), fill="#E8F1F5")
    d.text((28, 58),
           f"来源:firmware.map  |  Flash 占用 {flash_used/1024:.0f}K / "
           f"槽 {APP_SLOT/1024:.0f}K ({flash_used*100/APP_SLOT:.1f}%)  |  "
           f"RAM {ram_used/1024:.0f}K / {RAM_TOTAL/1024:.0f}K "
           f"({ram_used*100/RAM_TOTAL:.1f}%)",
           font=font(16), fill="#5A6A78")

    draw_treemap(d, flash_items, (24, 96, 1000, 640),
                 "FLASH 占用分布(整个 app 镜像)",
                 "双槽各 3.25MB,OTA 让可用空间减半 → 这里每一块都翻倍成本",
                 f"合计 {flash_used/1024:.0f}K  占 app 槽 "
                 f"{flash_used*100/APP_SLOT:.1f}%")

    draw_treemap(d, ram_items, (1048, 96, 528, 640),
                 "RAM 占用分布(.data/.bss/IRAM)",
                 "", f"合计 {ram_used/1024:.0f}K / {RAM_TOTAL/1024:.0f}K")

    # 底部:8MB flash 物理布局条
    y = 772
    d.text((28, y - 26), "8MB Flash 物理布局", font=font(18), fill="#E8F1F5")
    parts = [
        ("bootloader", 0x8000, "#334155"),
        ("nvs", 0x5000, "#475569"),
        ("otadata", 0x2000, "#64748B"),
        ("app0 (ota_0)", APP_SLOT, "#4EA1FF"),
        ("app1 (ota_1)", APP_SLOT, "#00E5A0"),
        ("spiffs", 0x170000, "#FFB020"),
    ]
    bx, bw = 28, W - 56
    usable = FLASH_TOTAL - 0x10000
    for name, size, color in parts:
        w = max(2, int(bw * size / usable))
        d.rectangle([bx, y, bx + w, y + 46], fill=color, outline="#070B12")
        if w > 60:
            d.text((bx + 8, y + 6), name, font=font(15), fill="#08121F")
            d.text((bx + 8, y + 26), f"{size/1024:.0f}K",
                   font=font(13), fill="#123")
        bx += w
    draw_top_files(d, (24, 872, 1548, 200), files, 8)
    d.text((28, y + 54),
          "OTA 双槽 = 同一份固件要占两份空间,单槽 6.25MB → 3.25MB,"
          "所以 93% 的占用才是「紧张」的根源", font=font(15), fill="#5A6A78")

    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    img.save(out)

    print(f"flash used {flash_used} B ({flash_used*100/APP_SLOT:.1f}% of slot)")
    print(f"ram used   {ram_used} B ({ram_used*100/RAM_TOTAL:.1f}%)")
    print("\nTop flash 模块:")
    for k, v in flash_items[:12]:
        print(f"  {v/1024:8.1f}K  {v*100/flash_used:5.1f}%  {k}")
    print("\nTop 单文件(全部):")
    for k, v in sorted(files.items(), key=lambda kv: -kv[1])[:15]:
        short = k.split("app-ota/")[-1]
        print(f"  {v/1024:8.1f}K  {short[-64:]}")
    print(f"\nsaved: {out}")


if __name__ == "__main__":
    main()
