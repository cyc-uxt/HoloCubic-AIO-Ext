p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\src\app\deepseek\deepseek_gui.c'
s = open(p, encoding='utf-8').read()
repls = [
    ('lv_obj_set_pos(gui.p2_bar, 12, 110);', 'lv_obj_set_pos(gui.p2_bar, 12, 112);'),
    ('add_label(gui.page[2], 12, 118, 90, &font_zh18,', 'add_label(gui.page[2], 12, 116, 90, &font_zh18,'),
    ('gui.p2_cache_read = add_label(gui.page[2], 12, 136, 90,', 'gui.p2_cache_read = add_label(gui.page[2], 12, 132, 90,'),
    ('add_label(gui.page[2], 124, 118, 90, &font_zh18,', 'add_label(gui.page[2], 124, 116, 90, &font_zh18,'),
    ('gui.p2_input = add_label(gui.page[2], 124, 136, 100,', 'gui.p2_input = add_label(gui.page[2], 124, 132, 100,'),
    ('add_label(gui.page[2], 12, 160, 90, &font_zh18,', 'add_label(gui.page[2], 12, 158, 90, &font_zh18,'),
    ('gui.p2_output = add_label(gui.page[2], 12, 178, 90,', 'gui.p2_output = add_label(gui.page[2], 12, 174, 90,'),
    ('add_label(gui.page[2], 124, 160, 90, &font_zh18,', 'add_label(gui.page[2], 124, 158, 90, &font_zh18,'),
    ('gui.p2_reasoning = add_label(gui.page[2], 124, 178, 100,', 'gui.p2_reasoning = add_label(gui.page[2], 124, 174, 100,'),
]
for a, b in repls:
    if a not in s:
        print('MISS', a)
    s = s.replace(a, b)
open(p, 'w', encoding='utf-8').write(s)
print('done')
