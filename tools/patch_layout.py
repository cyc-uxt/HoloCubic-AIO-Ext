p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\src\app\deepseek\deepseek_gui.c'
s = open(p, encoding='utf-8').read()
repls = [
    ('add_label(gui.page[0], 12, 34, 100', 'add_label(gui.page[0], 12, 32, 100'),
    ('gui.p0_balance = add_label(gui.page[0], 10, 50, 160', 'gui.p0_balance = add_label(gui.page[0], 10, 54, 160'),
    ('gui.p0_sub = add_label(gui.page[0], 12, 108, 216', 'gui.p0_sub = add_label(gui.page[0], 12, 112, 216'),
    ('add_label(gui.page[1], 12, 34, 140', 'add_label(gui.page[1], 12, 32, 140'),
    ('gui.p1_cost = add_label(gui.page[1], 10, 50, 160', 'gui.p1_cost = add_label(gui.page[1], 10, 54, 160'),
    ('gui.p1_tokens = add_label(gui.page[1], 12, 128, 90', 'gui.p1_tokens = add_label(gui.page[1], 12, 132, 90'),
    ('gui.p1_calls = add_label(gui.page[1], 124, 128, 100', 'gui.p1_calls = add_label(gui.page[1], 124, 132, 100'),
    ('add_label(gui.page[1], 12, 156, 100', 'add_label(gui.page[1], 12, 158, 100'),
    ('add_label(gui.page[2], 12, 34, 140', 'add_label(gui.page[2], 12, 32, 140'),
    ('gui.p2_hit = add_label(gui.page[2], 10, 50, 190', 'gui.p2_hit = add_label(gui.page[2], 10, 54, 190'),
    ('lv_obj_set_pos(gui.p2_bar, 12, 110);', 'lv_obj_set_pos(gui.p2_bar, 12, 114);'),
    ('add_label(gui.page[2], 12, 168, 90', 'add_label(gui.page[2], 12, 170, 90'),
    ('gui.p2_output = add_label(gui.page[2], 12, 188, 90', 'gui.p2_output = add_label(gui.page[2], 12, 190, 90'),
    ('add_label(gui.page[2], 124, 168, 90', 'add_label(gui.page[2], 124, 170, 90'),
    ('gui.p2_reasoning = add_label(gui.page[2], 124, 188, 100', 'gui.p2_reasoning = add_label(gui.page[2], 124, 190, 100'),
    ('add_label(gui.page[3], 12, 34, 140', 'add_label(gui.page[3], 12, 32, 140'),
    ('gui.p3_peak = add_label(gui.page[3], 10, 52, 220', 'gui.p3_peak = add_label(gui.page[3], 10, 56, 220'),
]
for a, b in repls:
    if a not in s:
        print('MISS:', a)
    s = s.replace(a, b)
open(p, 'w', encoding='utf-8').write(s)
print('done')
