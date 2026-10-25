#!/usr/bin/env python3
"""Generate a cute chubby fish icon for the DeepSeek APP (128x128 RGB565)."""
from pathlib import Path
from PIL import Image, ImageDraw

S = 4
W = 128 * S
BG = (7, 11, 18)
CARD = (12, 22, 35)
BODY = (99, 200, 255)
BODY_DARK = (42, 111, 160)
BELLY = (205, 240, 255)
FIN = (66, 165, 220)
EYE = (18, 30, 45)
BLUSH = (255, 140, 170)
WHITE = (255, 255, 255)
BUBBLE = (120, 210, 255)

img = Image.new("RGB", (W, W), BG)
d = ImageDraw.Draw(img)


def sc(*v):
    return tuple(int(x * S) for x in v)


# rounded card
d.rounded_rectangle(sc(4, 4, 124, 124), radius=22 * S, fill=CARD)
d.rounded_rectangle(sc(7, 7, 121, 121), radius=20 * S, outline=(20, 38, 58), width=1 * S)

# tail (left)
d.polygon([sc(30, 70), sc(10, 48), sc(12, 92)], fill=FIN, outline=BODY_DARK)
d.polygon([sc(30, 70), sc(16, 55), sc(17, 85)], fill=(90, 190, 240))

# body
d.ellipse(sc(26, 40, 106, 104), fill=BODY, outline=BODY_DARK, width=2 * S)
# belly
d.ellipse(sc(42, 72, 100, 104), fill=BELLY)
# top fin
d.polygon([sc(58, 42), sc(72, 26), sc(84, 45)], fill=FIN, outline=BODY_DARK)
# bottom fin
d.polygon([sc(58, 102), sc(66, 116), sc(80, 100)], fill=FIN, outline=BODY_DARK)

# eyes
for ex in (52, 80):
    d.ellipse(sc(ex - 11, 52, ex + 11, 74), fill=WHITE)
    d.ellipse(sc(ex - 6, 58, ex + 6, 70), fill=EYE)
    d.ellipse(sc(ex - 3, 59, ex, 62), fill=WHITE)
# blush
for bx in (36, 96):
    d.ellipse(sc(bx - 7, 80, bx + 7, 90), fill=BLUSH)
# mouth
d.arc(sc(58, 78, 76, 92), start=10, end=170, fill=EYE, width=2 * S)
# bubbles
for (cx, cy, r) in ((110, 36, 5), (116, 24, 3), (104, 20, 3)):
    d.ellipse(sc(cx - r, cy - r, cx + r, cy + r), outline=BUBBLE, width=1 * S)
# highlight
d.arc(sc(34, 46, 72, 84), start=190, end=250, fill=(220, 250, 255), width=3 * S)

img = img.resize((128, 128), Image.LANCZOS)
ROOT = Path(__file__).resolve().parents[1]
img.save(ROOT / "docs" / "deepseek_icon_preview.png")

pixels = img.load()
lines = []
lines.append('#include "lvgl.h"')
lines.append('')
lines.append('#ifndef LV_ATTRIBUTE_IMG_DEEPSEEK')
lines.append('#define LV_ATTRIBUTE_IMG_DEEPSEEK')
lines.append('#endif')
lines.append('')
lines.append('const LV_ATTRIBUTE_MEM_ALIGN LV_ATTRIBUTE_LARGE_CONST LV_ATTRIBUTE_IMG_DEEPSEEK uint8_t deepseek_map[] = {')
for y in range(128):
    row = []
    for x in range(128):
        r, g, b = pixels[x, y]
        v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
        row.append(f"0x{v & 0xFF:02X}, 0x{(v >> 8) & 0xFF:02X},")
    lines.append("  " + " ".join(row))
lines.append('};')
lines.append('')
lines.append('const lv_img_dsc_t app_deepseek = {')
lines.append('  .header.cf = LV_IMG_CF_TRUE_COLOR,')
lines.append('  .header.always_zero = 0,')
lines.append('  .header.reserved = 0,')
lines.append('  .header.w = 128,')
lines.append('  .header.h = 128,')
lines.append('  .data_size = sizeof(deepseek_map),')
lines.append('  .data = deepseek_map,')
lines.append('};')

with open(ROOT / "src" / "app" / "deepseek" / "deepseek_ico.c", "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(lines) + "\n")
print("ok")
