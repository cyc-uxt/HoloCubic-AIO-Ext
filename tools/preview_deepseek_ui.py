#!/usr/bin/env python3
"""Approximate 240x240 DeepSeek UI preview (Arial, not exact LVGL)."""
from PIL import Image, ImageDraw, ImageFont

W = H = 240
BG = (0x07, 0x0B, 0x12)
TEXT = (0xE8, 0xF1, 0xF5)
DIM = (0x5A, 0x6A, 0x78)
ACCENT = (0x4E, 0xA1, 0xFF)
GREEN = (0x00, 0xE5, 0xA0)
AMBER = (0xFF, 0xB0, 0x20)
LINE = (0x17, 0x22, 0x33)
BAR = (0x1A, 0x35, 0x50)


def font(size, bold=False):
    path = r"C:\Windows\Fonts\arialbd.ttf" if bold else r"C:\Windows\Fonts\arial.ttf"
    return ImageFont.truetype(path, size)


F14 = font(14)
F20 = font(20, True)
F40 = font(40, True)
F48 = font(48, True)


def text(d, xy, s, f, color=TEXT):
    d.text(xy, s, font=f, fill=color)


def chrome(d, page="1/4"):
    text(d, (10, 5), "DEEPSEEK", F20)
    text(d, (130, 8), "LIVE", F14, GREEN)
    d.line((12, 29, 228, 29), fill=LINE)
    d.line((12, 216, 228, 216), fill=LINE)
    text(d, (10, 220), page, F14, DIM)
    text(d, (50, 220), "192.168.1.50:8082", F14, DIM)


def page0():
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    text(d, (12, 30), "BALANCE", F14, DIM)
    text(d, (10, 44), "14.28", F48)
    text(d, (170, 48), "CNY", F20, ACCENT)
    text(d, (12, 104), "GRANTED 2.50  TOPPED 11.78", F14, DIM)
    text(d, (12, 128), "TODAY", F14, DIM)
    text(d, (12, 144), "2.32", F20)
    text(d, (124, 128), "CALLS", F14, DIM)
    text(d, (124, 144), "143", F20)
    text(d, (12, 198), "deepseek-flash", F14, ACCENT)
    chrome(d, "1/4")
    return im


def page1():
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    text(d, (12, 30), "TODAY COST", F14, DIM)
    text(d, (10, 44), "2.32", F48)
    text(d, (170, 48), "CNY", F20, ACCENT)
    text(d, (12, 106), "TOKENS", F14, DIM)
    text(d, (12, 122), "68.4M", F20)
    text(d, (124, 106), "CALLS", F14, DIM)
    text(d, (124, 122), "143", F20)
    text(d, (12, 140), "CACHE HIT", F14, DIM)
    text(d, (12, 156), "99.6%", F20, GREEN)
    text(d, (124, 140), "OUTPUT", F14, DIM)
    text(d, (124, 156), "179.4K", F20)
    # two recorded days
    for i, h in enumerate([25, 17]):
        x = 12 + i * 30
        d.rounded_rectangle((x, 212 - h, x + 24, 212), radius=2, fill=ACCENT if i == 1 else BAR)
    for i in range(2, 7):
        x = 12 + i * 30
        d.rounded_rectangle((x, 209, x + 24, 212), radius=2, fill=BAR)
    chrome(d, "2/4")
    return im


def page2():
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    text(d, (12, 30), "CACHE HIT", F14, DIM)
    text(d, (10, 44), "99.6%", F48, GREEN)
    d.rounded_rectangle((12, 104, 228, 112), radius=4, fill=BAR)
    d.rounded_rectangle((12, 104, 12 + int(216 * 0.996), 112), radius=4, fill=GREEN)
    text(d, (12, 120), "CACHE READ", F14, DIM)
    text(d, (12, 136), "68.0M", F20)
    text(d, (124, 120), "INPUT", F14, DIM)
    text(d, (124, 136), "241.3K", F20)
    text(d, (12, 154), "OUTPUT", F14, DIM)
    text(d, (12, 170), "179.4K", F20)
    text(d, (124, 154), "REASONING", F14, DIM)
    text(d, (124, 170), "0", F20)
    text(d, (12, 198), "TOTAL 68.4M TOKENS", F14, ACCENT)
    chrome(d, "3/4")
    return im


def page3():
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    text(d, (12, 30), "PRICING", F14, DIM)
    text(d, (10, 48), "OFF-PEAK", F40, GREEN)
    text(d, (12, 104), "NEXT 0m46s", F20)
    text(d, (12, 132), "HIT 0.02  MISS 1  OUT 4", F14)
    text(d, (12, 150), "CNY / 1M TOKENS", F14, DIM)
    text(d, (12, 182), "MON-FRI 09-12 14-18", F14, DIM)
    text(d, (12, 198), "HOLIDAYS OFF-PEAK", F14, DIM)
    chrome(d, "4/4")
    return im


out = Image.new("RGB", (W * 4 + 30, H + 20), (20, 20, 20))
for i, im in enumerate([page0(), page1(), page2(), page3()]):
    out.paste(im, (10 + i * (W + 5), 10))
out = out.resize((out.width * 2, out.height * 2), Image.NEAREST)
out.save(r"E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\docs\deepseek_ui_preview.png")
print("saved", out.size)
