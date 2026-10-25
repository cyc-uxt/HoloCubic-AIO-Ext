p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\src\app\deepseek\deepseek_gui.c'
s = open(p, encoding='utf-8').read()
needle = '''    gui.ip = add_label(gui.scr, 50, 220, 180, &lv_font_montserrat_14,
                       DS_COL_DIM, LV_TEXT_ALIGN_RIGHT, "NO WIFI");

    deepseek_gui_set_page(0);'''
hud = '''    gui.ip = add_label(gui.scr, 50, 220, 180, &lv_font_montserrat_14,
                       DS_COL_DIM, LV_TEXT_ALIGN_RIGHT, "NO WIFI");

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

    deepseek_gui_set_page(0);'''
if needle not in s:
    print('MISS')
else:
    s = s.replace(needle, hud)
    open(p, 'w', encoding='utf-8').write(s)
    print('inserted')
