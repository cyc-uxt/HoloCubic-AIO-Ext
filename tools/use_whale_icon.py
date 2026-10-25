#!/usr/bin/env python3
"""Use the local DSH whale-widget icon as the DeepSeek APP icon."""
from PIL import Image

src = r"C:\Users\xtuch\.dsh\profiles\desktop\node_modules\dsh-whale-widget\icon.png"
out_preview = r"E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\docs\deepseek_icon_preview.png"
out_c = r"E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\src\app\deepseek\deepseek_ico.c"

im = Image.open(src).convert("RGBA")
canvas = Image.new("RGBA", (128, 128), (7, 11, 18, 255))
im = im.resize((128, 128), Image.LANCZOS)
canvas.alpha_composite(im)
rgb = canvas.convert("RGB")
rgb.save(out_preview)

lines = [
    '#include "lvgl.h"',
    '',
    '#ifndef LV_ATTRIBUTE_IMG_DEEPSEEK',
    '#define LV_ATTRIBUTE_IMG_DEEPSEEK',
    '#endif',
    '',
    'const LV_ATTRIBUTE_MEM_ALIGN LV_ATTRIBUTE_LARGE_CONST LV_ATTRIBUTE_IMG_DEEPSEEK uint8_t deepseek_map[] = {',
]
px = rgb.load()
for y in range(128):
    row = []
    for x in range(128):
        r, g, b = px[x, y]
        v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
        row.append(f"0x{v & 0xFF:02X}, 0x{(v >> 8) & 0xFF:02X},")
    lines.append("  " + " ".join(row))
lines += [
    '};',
    '',
    'const lv_img_dsc_t app_deepseek = {',
    '  .header.cf = LV_IMG_CF_TRUE_COLOR,',
    '  .header.always_zero = 0,',
    '  .header.reserved = 0,',
    '  .header.w = 128,',
    '  .header.h = 128,',
    '  .data_size = sizeof(deepseek_map),',
    '  .data = deepseek_map,',
    '};',
]
with open(out_c, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(lines) + "\n")
print("ok")
