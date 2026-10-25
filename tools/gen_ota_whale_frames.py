#!/usr/bin/env python3
"""生成 OTA 用的"鲸鱼娘越吃越胖"帧动画(纯程序绘制,无文字、无版权素材)。

造型:大头 chibi + 双马尾 + 女仆围裙 + 鲸鱼尾;随进度横向变胖、腮帮鼓起、脚被吞没。
输出:docs/ota_whale_frames.png(接触表) / docs/ota_whale.gif(预览)
"""
from __future__ import annotations

from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"

SIZE = 96
S = 4
FRAMES = 8

LINE = (16, 22, 48)
HAIR = (73, 116, 226)
HAIR_D = (48, 82, 176)
SKIN = (255, 232, 218)
SKIN_D = (238, 196, 176)
DRESS = (36, 52, 104)
DRESS_D = (24, 36, 76)
APRON = (250, 252, 255)
APRON_D = (204, 216, 232)
EYE = (28, 52, 122)
EYE_HI = (245, 252, 255)
BLUSH = (255, 146, 168)
TAIL = (86, 136, 232)
TAIL_D = (54, 92, 184)
BOW = (110, 164, 248)


def frame(t: float) -> Image.Image:
    s = SIZE * S
    img = Image.new("RGB", (s, s), (7, 11, 18))
    d = ImageDraw.Draw(img)
    cx = s // 2
    lw = max(1, s // 220)

    head_r = int(s * 0.170)
    head_cy = int(s * (0.295 - 0.012 * t))
    hips_w = int(s * (0.105 + 0.150 * t))
    hips_h = int(s * (0.105 + 0.085 * t))
    hips_cy = int(s * (0.760 + 0.005 * t))

    # 鲸尾
    tl = int(s * (0.070 + 0.030 * t))
    tx = cx + hips_w + tl // 2
    ty = hips_cy - hips_h // 2 + int(s * 0.02)
    d.ellipse([tx - tl, ty - tl // 2, tx + tl, ty + tl // 2], fill=TAIL,
              outline=LINE, width=lw)
    d.ellipse([tx + tl // 3, ty - tl, tx + tl + tl // 2, ty], fill=TAIL_D,
              outline=LINE, width=lw)

    # 脚
    if t < 0.6:
        fw = int(s * 0.028)
        fy = hips_cy + hips_h - fw // 2
        for sx in (-1, 1):
            fx = cx + sx * int(hips_w * 0.50)
            d.ellipse([fx - fw, fy - fw // 3, fx + fw, fy + fw // 2],
                      fill=DRESS_D, outline=LINE, width=lw)

    # 身体
    d.rounded_rectangle([cx - hips_w, hips_cy - hips_h,
                         cx + hips_w, hips_cy + hips_h],
                        radius=max(4, hips_w // 2), fill=DRESS,
                        outline=LINE, width=lw)
    # 围裙(梯形)
    ap_w = int(hips_w * (0.72 + 0.22 * t))
    ap_top = hips_cy - hips_h + int(hips_h * 0.30)
    ap_bot = hips_cy + hips_h - int(hips_h * 0.10)
    d.polygon([(cx - ap_w // 2, ap_top), (cx + ap_w // 2, ap_top),
               (cx + ap_w, ap_bot), (cx - ap_w, ap_bot)],
              fill=APRON, outline=APRON_D)
    wb = max(2, int(s * 0.013))
    d.ellipse([cx - wb, ap_bot - wb * 2, cx + wb, ap_bot], fill=BOW)

    # 手臂
    ar = int(s * 0.024)
    for sx in (-1, 1):
        ax = cx + sx * int(hips_w * (0.95 + 0.10 * t))
        ay = hips_cy - int(hips_h * (0.55 - 0.25 * t))
        d.ellipse([ax - ar, ay - ar, ax + ar, ay + ar], fill=SKIN,
                  outline=LINE, width=lw)

    # 双马尾
    for sx in (-1, 1):
        hw = int(s * (0.042 + 0.006 * t))
        hx = cx + sx * int(head_r * 0.86)
        hy0 = head_cy + int(head_r * 0.15)
        hy1 = hips_cy - int(hips_h * 0.30)
        d.rounded_rectangle([hx - hw, hy0, hx + hw, hy1],
                            radius=hw, fill=HAIR_D, outline=LINE, width=lw)
        d.ellipse([hx - hw, hy1 - hw, hx + hw, hy1 + hw], fill=HAIR,
                  outline=LINE, width=lw)

    # 头
    hr2 = head_r
    d.ellipse([cx - hr2 - s // 40, head_cy - hr2 - s // 40,
               cx + hr2 + s // 40, head_cy + hr2 + s // 26], fill=HAIR,
              outline=LINE, width=lw)
    d.ellipse([cx - hr2, head_cy - hr2 + int(hr2 * 0.10),
               cx + hr2, head_cy + hr2 - int(hr2 * 0.02)], fill=SKIN)
    d.chord([cx - hr2, head_cy - hr2 - s // 60, cx + hr2,
             head_cy + hr2 // 2], 182, 358, fill=HAIR)
    for sx in (-1, 1):
        d.ellipse([cx + sx * int(hr2 * 1.02) - s // 34,
                   head_cy - int(hr2 * 0.2),
                   cx + sx * int(hr2 * 1.02) + s // 34,
                   head_cy + int(hr2 * 0.85)], fill=HAIR_D, outline=LINE,
                  width=lw)

    # 眼睛
    er = int(s * (0.028 - 0.010 * t))
    edx = int(hr2 * 0.46)
    eyy = head_cy + int(hr2 * 0.22)
    for sx in (-1, 1):
        ex = cx + sx * edx
        d.ellipse([ex - er, eyy - er * 1.15, ex + er, eyy + er * 1.15],
                  fill=EYE)
        d.ellipse([ex - er * 0.55, eyy - er * 0.95, ex + er * 0.15,
                   eyy - er * 0.15], fill=EYE_HI)

    # 腮红
    br = int(s * (0.015 + 0.010 * t))
    for sx in (-1, 1):
        bx = cx + sx * int(hr2 * 0.70)
        by = eyy + int(hr2 * 0.30)
        d.ellipse([bx - br, by - br // 2, bx + br, by + br // 2], fill=BLUSH)

    # 嘴
    mw = int(s * (0.008 + 0.014 * t))
    my = eyy + int(hr2 * 0.42)
    d.ellipse([cx - mw, my - mw // 2, cx + mw, my + mw], fill=SKIN_D,
              outline=LINE, width=max(1, lw // 2))

    # 蝴蝶结
    bw = int(s * 0.026)
    byx = cx + int(hr2 * 0.40)
    byy = head_cy - hr2 - s // 55
    d.polygon([(byx, byy), (byx - bw, byy - bw), (byx - bw, byy + bw)],
              fill=BOW, outline=LINE)
    d.polygon([(byx, byy), (byx + bw, byy - bw), (byx + bw, byy + bw)],
              fill=BOW, outline=LINE)

    # 气泡
    for i in range(1 + int(round(t * 2))):
        r = int(s * (0.017 - i * 0.004))
        bx = int(cx - hr2 - s * 0.06 + i * s * 0.022)
        by = int(head_cy - hr2 - s * 0.09 - i * s * 0.040)
        if r > 0:
            d.ellipse([bx - r, by - r, bx + r, by + r], outline=BOW,
                      width=max(1, s // 260))

    return img.resize((SIZE, SIZE), Image.LANCZOS)


def main() -> int:
    DOCS.mkdir(parents=True, exist_ok=True)
    frames = [frame(i / (FRAMES - 1)) for i in range(FRAMES)]

    pad = 6
    sheet = Image.new("RGB",
                      (SIZE * FRAMES + pad * (FRAMES + 1), SIZE + pad * 2),
                      (12, 18, 28))
    for i, f in enumerate(frames):
        sheet.paste(f, (pad + i * (SIZE + pad), pad))
    sheet.save(DOCS / "ota_whale_frames.png")

    frames[0].save(DOCS / "ota_whale.gif", save_all=True,
                   append_images=frames[1:], duration=240, loop=0)
    print("ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
