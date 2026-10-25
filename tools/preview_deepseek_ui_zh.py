#!/usr/bin/env python3
"""Approximate Chinese 240x240 UI preview for the DeepSeek APP."""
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

ZH = r"C:\Windows\Fonts\simhei.ttf"
EN = r"C:\Windows\Fonts\arialbd.ttf"


def zf(size):
    return ImageFont.truetype(ZH, size)


def ef(size):
    return ImageFont.truetype(EN, size)


Z18, Z24, Z40 = zf(18), zf(24), zf(40)
E14, E20, E48 = ef(14), ef(20), ef(48)


def text(d, xy, s, f, color=TEXT):
    d.text(xy, s, font=f, fill=color)


def chrome(d, page):
    text(d, (10, 1), "deepseek", ef(24), ACCENT)
    text(d, (130, 1), "在线", Z24, GREEN)
    d.line((12, 31, 228, 31), fill=LINE)
    d.line((12, 216, 228, 216), fill=LINE)
    text(d, (10, 220), page, E14, DIM)
    text(d, (50, 220), "192.168.1.4:8082", E14, DIM)
    # gesture HUD: track + ball
    d.rounded_rectangle((60, 204, 180, 208), radius=2, fill=LINE)
    d.ellipse((115, 201, 125, 211), fill=ACCENT)


def page0():
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    text(d, (12, 32), "余额", Z18, DIM)
    text(d, (10, 52), "11.78", E48)
    text(d, (170, 54), "CNY", E20, ACCENT)
    text(d, (12, 112), "赠送 2.50  充值 9.28", Z18, DIM)
    text(d, (12, 132), "今日", Z18, DIM)
    text(d, (12, 152), "3.38", E20)
    text(d, (124, 132), "请求", Z18, DIM)
    text(d, (124, 152), "143", E20)
    text(d, (12, 180), "deepseek-flash", E14, ACCENT)
    chrome(d, "1/4")
    return im


def page1():
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    text(d, (12, 32), "今日消费", Z18, DIM)
    text(d, (10, 52), "3.38", E48)
    text(d, (170, 54), "CNY", E20, ACCENT)
    text(d, (12, 112), "用量", Z18, DIM)
    text(d, (12, 132), "79.5M", E20)
    text(d, (124, 112), "请求", Z18, DIM)
    text(d, (124, 132), "143", E20)
    text(d, (12, 158), "近七天", Z18, DIM)
    for i, h in enumerate([17, 12]):
        x = 12 + i * 30
        d.rounded_rectangle((x, 200 - h, x + 24, 200), radius=2, fill=ACCENT if i == 1 else BAR)
    for i in range(2, 7):
        x = 12 + i * 30
        d.rounded_rectangle((x, 197, x + 24, 200), radius=2, fill=BAR)
    chrome(d, "2/4")
    return im


def page2():
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    text(d, (12, 32), "缓存命中", Z18, DIM)
    text(d, (10, 52), "99.6%", E48, GREEN)
    d.rounded_rectangle((12, 112, 228, 120), radius=4, fill=BAR)
    d.rounded_rectangle((12, 112, 12 + int(216 * 0.996), 120), radius=4, fill=GREEN)
    text(d, (12, 116), "缓存读取", Z18, DIM)
    text(d, (12, 132), "79.2M", E20)
    text(d, (124, 116), "输入", Z18, DIM)
    text(d, (124, 132), "279.2K", E20)
    text(d, (12, 158), "输出", Z18, DIM)
    text(d, (12, 174), "179.4K", E20)
    text(d, (124, 158), "推理", Z18, DIM)
    text(d, (124, 174), "0", E20)
    chrome(d, "3/4")
    return im


def page3():
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    text(d, (12, 32), "计费时段", Z18, DIM)
    text(d, (10, 54), "空闲", Z40, GREEN)
    text(d, (12, 96), "下次切换 0m46s", Z18)
    text(d, (12, 124), "命中 0.02  未命中 1", Z18)
    text(d, (12, 150), "输出 4 元/百万", Z18)
    text(d, (12, 178), "周一至周五 09-12 14-18", Z18, DIM)
    chrome(d, "4/4")
    return im


out = Image.new("RGB", (W * 4 + 30, H + 20), (20, 20, 20))
for i, im in enumerate([page0(), page1(), page2(), page3()]):
    out.paste(im, (10 + i * (W + 5), 10))
out = out.resize((out.width * 2, out.height * 2), Image.NEAREST)
out.save(r"E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\docs\deepseek_ui_preview_zh.png")
print("saved", out.size)





