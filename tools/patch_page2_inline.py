p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\src\app\deepseek\deepseek_gui.c'
s = open(p, encoding='utf-8').read()

s = s.replace('''    lv_obj_t *p2_output;
    lv_obj_t *p2_reasoning;''', '''    lv_obj_t *p2_output;
    lv_obj_t *p2_reasoning;
    lv_obj_t *p2_total;''')

start = s.index('    add_label(gui.page[2], 12, 116, 90, &font_zh18,')
end = s.index('    /* ---------- page 3: 计费时段 ---------- */', start)
new_block = '''    gui.p2_cache_read = add_label(gui.page[2], 8, 124, 128, &font_zh18,
                                  DS_COL_TEXT, LV_TEXT_ALIGN_LEFT, "缓存读取--");
    gui.p2_input = add_label(gui.page[2], 140, 124, 92, &font_zh18,
                             DS_COL_TEXT, LV_TEXT_ALIGN_LEFT, "输入--");
    gui.p2_output = add_label(gui.page[2], 8, 152, 128, &font_zh18,
                              DS_COL_TEXT, LV_TEXT_ALIGN_LEFT, "输出--");
    gui.p2_reasoning = add_label(gui.page[2], 140, 152, 92, &font_zh18,
                                 DS_COL_TEXT, LV_TEXT_ALIGN_LEFT, "推理--");
    gui.p2_total = add_label(gui.page[2], 8, 180, 216, &font_zh18,
                             DS_COL_DIM, LV_TEXT_ALIGN_LEFT, "总计--");

'''
s = s[:start] + new_block + s[end:]

s = s.replace('''        lv_label_set_text(gui.p2_hit, "--%");
        lv_label_set_text(gui.p2_cache_read, "0");
        lv_label_set_text(gui.p2_input, "0");
        lv_label_set_text(gui.p2_output, "0");
        lv_label_set_text(gui.p2_reasoning, "0");''', '''        lv_label_set_text(gui.p2_hit, "--%");
        lv_label_set_text(gui.p2_cache_read, "缓存读取--");
        lv_label_set_text(gui.p2_input, "输入--");
        lv_label_set_text(gui.p2_output, "输出--");
        lv_label_set_text(gui.p2_reasoning, "推理--");
        lv_label_set_text(gui.p2_total, "总计--");''')

s = s.replace('''    fmt_count(state->today_cache_read, buf, sizeof(buf));
    lv_label_set_text(gui.p2_cache_read, buf);
    fmt_count(state->today_input, buf, sizeof(buf));
    lv_label_set_text(gui.p2_input, buf);
    fmt_count(state->today_output, buf, sizeof(buf));
    lv_label_set_text(gui.p2_output, buf);
    fmt_count(state->today_reasoning, buf, sizeof(buf));
    lv_label_set_text(gui.p2_reasoning, buf);''', '''    fmt_count(state->today_cache_read, buf, sizeof(buf));
    snprintf(buf2, sizeof(buf2), "缓存读取%s", buf);
    lv_label_set_text(gui.p2_cache_read, buf2);
    fmt_count(state->today_input, buf, sizeof(buf));
    snprintf(buf2, sizeof(buf2), "输入%s", buf);
    lv_label_set_text(gui.p2_input, buf2);
    fmt_count(state->today_output, buf, sizeof(buf));
    snprintf(buf2, sizeof(buf2), "输出%s", buf);
    lv_label_set_text(gui.p2_output, buf2);
    fmt_count(state->today_reasoning, buf, sizeof(buf));
    snprintf(buf2, sizeof(buf2), "推理%s", buf);
    lv_label_set_text(gui.p2_reasoning, buf2);
    uint64_t total_tokens = state->today_cache_read + state->today_input +
                            state->today_output + state->today_reasoning;
    fmt_count(total_tokens, buf, sizeof(buf));
    snprintf(buf2, sizeof(buf2), "总计%s", buf);
    lv_label_set_text(gui.p2_total, buf2);''')

open(p, 'w', encoding='utf-8').write(s)
print('page2 patched')
