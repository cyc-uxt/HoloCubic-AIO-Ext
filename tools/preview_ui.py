#!/usr/bin/env python3
"""Approximate 240x240 UI preview (Arial metrics, not exact LVGL)."""
from PIL import Image, ImageDraw, ImageFont

W = H = 240
BG = (0x0B, 0x0F, 0x14)
TEXT = (0xE8, 0xF1, 0xF5)
DIM = (0x5A, 0x6A, 0x78)
ACCENT = (0x00, 0xE5, 0xA0)
AMBER = (0xFF, 0xB0, 0x20)
LINE = (0x1E, 0x2A, 0x36)


def font(size, bold=False):
    path = r"C:\Windows\Fonts\arialbd.ttf" if bold else r"C:\Windows\Fonts\arial.ttf"
    return ImageFont.truetype(path, size)


F14 = font(14)
F14B = font(14, True)
F20 = font(20, True)
F48 = font(48, True)


def text(d, xy, s, f, color=TEXT):
    d.text(xy, s, font=f, fill=color)


def chrome(d):
    text(d, (10, 5), "MAGPIE", F20)
    text(d, (120, 8), "ONLINE", F14, ACCENT)
    d.line((12, 29, 228, 29), fill=LINE)
    d.line((12, 216, 228, 216), fill=LINE)
    text(d, (10, 220), "1/4", F14, DIM)
    text(d, (50, 220), "192.168.1.50:8081", F14, DIM)


def page0():
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    text(d, (12, 30), "REMAINING", F14, DIM)
    text(d, (10, 44), "93%", F48)
    text(d, (12, 106), "5h WINDOW  RESET 2h00m", F14, DIM)
    text(d, (12, 126), "CALLS", F14, DIM)
    text(d, (12, 142), "65", F20)
    text(d, (124, 126), "ERRORS", F14, DIM)
    text(d, (124, 142), "4", F20)
    text(d, (12, 168), "SUCCESS", F14, DIM)
    text(d, (12, 184), "93.8%", F20)
    text(d, (124, 168), "TOKENS", F14, DIM)
    text(d, (124, 184), "27.2K", F20)
    chrome(d)
    return im


def page1():
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    text(d, (12, 30), "CALLS TODAY", F14, DIM)
    text(d, (10, 44), "65", F48)
    text(d, (12, 112), "SUCCESS", F14, DIM)
    text(d, (12, 128), "93.8%", F20)
    text(d, (124, 112), "ERRORS", F14, DIM)
    text(d, (124, 128), "4", F20)
    text(d, (12, 154), "AVG TTFT", F14, DIM)
    text(d, (12, 170), "1.2s", F20)
    text(d, (124, 154), "TOKENS", F14, DIM)
    text(d, (124, 170), "27.2K", F20)
    text(d, (12, 198), "gpt-5.6-sol  OK  9.7s", F14, ACCENT)
    chrome(d)
    return im


def page2():
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    text(d, (12, 30), "SESSIONS 30D", F14, DIM)
    text(d, (10, 44), "42", F48)
    text(d, (12, 112), "CALLS 30D", F14, DIM)
    text(d, (12, 128), "938", F20)
    text(d, (124, 112), "TOKENS 30D", F14, DIM)
    text(d, (124, 128), "11.6M", F20)
    text(d, (12, 154), "EST. COST", F14, DIM)
    text(d, (12, 170), "$0.71", F20)
    text(d, (124, 154), "TOP MODEL", F14, DIM)
    text(d, (124, 170), "trae/gpt", F14)
    chrome(d)
    return im


def page3():
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    text(d, (12, 30), "CACHE HIT", F14, DIM)
    text(d, (10, 44), "85.6%", F48, ACCENT)
    text(d, (12, 112), "INPUT", F14, DIM)
    text(d, (12, 128), "6.1M", F20)
    text(d, (124, 112), "OUTPUT", F14, DIM)
    text(d, (124, 128), "5.5M", F20)
    text(d, (12, 154), "CACHE READ", F14, DIM)
    text(d, (12, 170), "26.3M", F20)
    text(d, (124, 154), "REASONING", F14, DIM)
    text(d, (124, 170), "3.5M", F20)
    text(d, (12, 198), "TOTAL 41.6M TOKENS", F14, ACCENT)
    chrome(d)
    return im


out = Image.new("RGB", (W * 4 + 30, H + 20), (20, 20, 20))
for i, im in enumerate([page0(), page1(), page2(), page3()]):
    out.paste(im, (10 + i * (W + 5), 10))
out = out.resize((out.width * 2, out.height * 2), Image.NEAREST)
out.save(r"E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\docs\magpie_ui_preview.png")
print("saved", out.size)
