#!/usr/bin/env python3
"""从参考立绘生成"越吃越胖"帧:去背景/去角落文字 → 逐帧脂肪形变。

形变方式(基于同一张图,不会重影):
  · 腰部以下横向变宽(越往下越宽)
  · 整体轻微纵向压扁
  · 腹部额外鼓起

输出:
    docs/ota_whale_ref_frames.png   帧接触表(预览)
    docs/ota_whale_ref.gif          动画预览
    docs/ref/slim_clean.png         去背景后的立绘
"""
from __future__ import annotations

from collections import deque
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
REF = ROOT / "docs" / "ref"
OUT = ROOT / "docs"

PREVIEW = 128
FRAMES = 8


def remove_bg(img: Image.Image, thr: int = 236) -> Image.Image:
    """从四边泛洪去掉近白背景(被角色轮廓包围的白色保留)。"""
    img = img.convert("RGBA")
    w, h = img.size
    px = img.load()

    def is_white(x, y):
        r, g, b, a = px[x, y]
        return a > 8 and r > thr and g > thr and b > thr

    seen = [[False] * w for _ in range(h)]
    q = deque()
    for x in range(w):
        for y in (0, h - 1):
            if is_white(x, y) and not seen[y][x]:
                seen[y][x] = True
                q.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            if is_white(x, y) and not seen[y][x]:
                seen[y][x] = True
                q.append((x, y))

    while q:
        x, y = q.popleft()
        r, g, b, a = px[x, y]
        px[x, y] = (r, g, b, 0)
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nx, ny = x + dx, y + dy
            if 0 <= nx < w and 0 <= ny < h and not seen[ny][nx] and is_white(nx, ny):
                seen[ny][nx] = True
                q.append((nx, ny))
    return img


def crop_content(img: Image.Image) -> Image.Image:
    bbox = img.split()[-1].getbbox()
    return img.crop(bbox) if bbox else img


def fat_warp(src: Image.Image, t: float) -> Image.Image:
    """按行横向拉伸(下半身)+ 整体压扁,生成一帧。"""
    w, h = src.size
    waist = int(h * (0.62 - 0.10 * t))          # 腰部位置随胖度上移
    out_h = int(h * (1.0 - 0.10 * t))
    out = Image.new("RGBA", (w, out_h), (0, 0, 0, 0))
    px_src = src.load()
    px_out = out.load()
    cx = w / 2.0

    for y_out in range(out_h):
        y_src = int(y_out * h / out_h)
        # 腰以下:越往下越宽;腹部再鼓一点
        if y_src > waist:
            k = (y_src - waist) / max(1, h - waist)
            scale = 1.0 + (0.62 * t) * k + 0.10 * t * (k ** 2)
        else:
            scale = 1.0 + 0.06 * t
        for x_out in range(w):
            x_src = int(cx + (x_out - cx) / scale)
            if 0 <= x_src < w:
                px_out[x_out, y_out] = px_src[x_src, y_src]
    return out


def compose(img: Image.Image, size: int) -> Image.Image:
    """等比缩放到 size 内并居中(背景用 UI 深色)。"""
    w, h = img.size
    sc = min(size / w, size / h)
    img = img.resize((max(1, int(w * sc)), max(1, int(h * sc))), Image.LANCZOS)
    bg = Image.new("RGBA", (size, size), (7, 11, 18, 255))
    bg.alpha_composite(img, ((size - img.width) // 2, size - img.height))
    return bg.convert("RGB")


def main() -> int:
    src = REF / "slim.png"
    if not src.exists():
        print("缺少 docs/ref/slim.png")
        return 1

    clean = crop_content(remove_bg(Image.open(src)))
    clean.save(REF / "slim_clean.png")

    frames = [compose(fat_warp(clean, i / (FRAMES - 1)), PREVIEW)
              for i in range(FRAMES)]

    pad = 6
    sheet = Image.new("RGB",
                      (PREVIEW * FRAMES + pad * (FRAMES + 1), PREVIEW + pad * 2),
                      (12, 18, 28))
    for i, f in enumerate(frames):
        sheet.paste(f, (pad + i * (PREVIEW + pad), pad))
    sheet.save(OUT / "ota_whale_ref_frames.png")

    frames[0].save(OUT / "ota_whale_ref.gif", save_all=True,
                   append_images=frames[1:], duration=200, loop=0)
    print(f"clean size: {clean.size}, frames: {FRAMES} @ {PREVIEW}px")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
