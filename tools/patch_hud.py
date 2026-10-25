p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\src\app\deepseek\deepseek_gui.c'
s = open(p, encoding='utf-8').read()
repls = [
    ('lv_obj_t *bars[DS_DAYS];', 'lv_obj_t *bars[DS_DAYS];\n    lv_obj_t *track;\n    lv_obj_t *ball;'),
    ('gui.p0_model = add_label(gui.page[0], 12, 198, 216,', 'gui.p0_model = add_label(gui.page[0], 12, 180, 216,'),
    ('h = 3 + (uint32_t)((uint64_t)state->day_cost_micros[i] * 27ULL / max_cost);', 'h = 3 + (uint32_t)((uint64_t)state->day_cost_micros[i] * 17ULL / max_cost);'),
    ('lv_obj_set_y(gui.bars[i], 214 - h);', 'lv_obj_set_y(gui.bars[i], 200 - h);'),
    ('lv_obj_set_pos(gui.p2_bar, 12, 114);', 'lv_obj_set_pos(gui.p2_bar, 12, 110);'),
    ('add_label(gui.page[2], 12, 126, 90, &font_zh18,', 'add_label(gui.page[2], 12, 118, 90, &font_zh18,'),
    ('gui.p2_cache_read = add_label(gui.page[2], 12, 146, 90,', 'gui.p2_cache_read = add_label(gui.page[2], 12, 136, 90,'),
    ('add_label(gui.page[2], 124, 126, 90, &font_zh18,', 'add_label(gui.page[2], 124, 118, 90, &font_zh18,'),
    ('gui.p2_input = add_label(gui.page[2], 124, 146, 100,', 'gui.p2_input = add_label(gui.page[2], 124, 136, 100,'),
    ('add_label(gui.page[2], 12, 170, 90, &font_zh18,', 'add_label(gui.page[2], 12, 160, 90, &font_zh18,'),
    ('gui.p2_output = add_label(gui.page[2], 12, 190, 90,', 'gui.p2_output = add_label(gui.page[2], 12, 178, 90,'),
    ('add_label(gui.page[2], 124, 170, 90, &font_zh18,', 'add_label(gui.page[2], 124, 160, 90, &font_zh18,'),
    ('gui.p2_reasoning = add_label(gui.page[2], 124, 190, 100,', 'gui.p2_reasoning = add_label(gui.page[2], 124, 178, 100,'),
]
for a, b in repls:
    if a not in s:
        print('MISS', a)
    s = s.replace(a, b)

# add HUD after IP label creation
needle = '    gui.ip = add_label(gui.scr, 50, 220, 180, &lv_font_montserrat_14,\n                           DS_COL_DIM, LV_TEXT_ALIGN_RIGHT, "NO WIFI");\n'
hud = needle + '''
    /* 手势指示条：底部横条 + 小球 */
    gui.track = lv_obj_create(gui.scr);
    lv_obj_set_size(gui.track, 120, 4);
    lv_obj_set_pos(gui.track, 60, 204);
    lv_obj_set_style_bg_color(gui.track, lv_color_hex(DS_COL_LINE), 0);
    lv_obj_set_style_bg_opa(gui.track, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(gui.track, 0, 0);
    lv_obj_set_style_radius(gui.track, 2, 0);
    lv_obj_set_style_pad_all(gui.track, 0, 0);

    gui.ball = lv_obj_create(gui.scr);
    lv_obj_set_size(gui.ball, 10, 10);
    lv_obj_set_pos(gui.ball, 115, 201);
    lv_obj_set_style_bg_color(gui.ball, lv_color_hex(DS_COL_ACCENT), 0);
    lv_obj_set_style_bg_opa(gui.ball, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(gui.ball, 0, 0);
    lv_obj_set_style_radius(gui.ball, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_all(gui.ball, 0, 0);
'''
if needle not in s:
    print('MISS HUD insertion')
s = s.replace(needle, hud)

# append zoom/ball functions before final update function? add at end
s += '''

void deepseek_gui_set_zoom(uint16_t zoom)
{
    if (zoom < 224)
    {
        zoom = 224;
    }
    if (zoom > 288)
    {
        zoom = 288;
    }
    for (int i = 0; i < 4; ++i)
    {
        if (gui.page[i] == NULL)
        {
            continue;
        }
        lv_obj_set_style_transform_zoom(gui.page[i], zoom, 0);
        lv_obj_set_style_transform_pivot_x(gui.page[i], 120, 0);
        lv_obj_set_style_transform_pivot_y(gui.page[i], 120, 0);
    }
}

void deepseek_gui_ball(int direction)
{
    if (gui.ball == NULL)
    {
        return;
    }
    lv_anim_del(gui.ball, NULL);
    lv_coord_t target = (direction < 0) ? 65 : 175;
    lv_obj_set_x(gui.ball, target);

    static lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, gui.ball);
    lv_anim_set_exec_cb(&anim, (lv_anim_exec_xcb_t)lv_obj_set_x);
    lv_anim_set_values(&anim, target, 115);
    lv_anim_set_time(&anim, 220);
    lv_anim_set_delay(&anim, 120);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    lv_anim_start(&anim);
}
'''
open(p, 'w', encoding='utf-8').write(s)
print('patched')
