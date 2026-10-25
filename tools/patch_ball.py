p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\src\app\deepseek\deepseek_gui.c'
s = open(p, encoding='utf-8').read()

s = s.replace('''    lv_obj_set_style_pad_all(gui.ball, 0, 0);

    deepseek_gui_set_page(0);''', '''    lv_obj_set_style_pad_all(gui.ball, 0, 0);
    lv_obj_add_flag(gui.track, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(gui.ball, LV_OBJ_FLAG_HIDDEN);

    deepseek_gui_set_page(0);''')

idx = s.index('void deepseek_gui_set_zoom')
s = s[:idx] + '''void deepseek_gui_hud_show(void)
{
    if (gui.track != NULL)
    {
        lv_obj_clear_flag(gui.track, LV_OBJ_FLAG_HIDDEN);
    }
    if (gui.ball != NULL)
    {
        lv_obj_clear_flag(gui.ball, LV_OBJ_FLAG_HIDDEN);
    }
}

void deepseek_gui_hud_hide(void)
{
    if (gui.track != NULL)
    {
        lv_obj_add_flag(gui.track, LV_OBJ_FLAG_HIDDEN);
    }
    if (gui.ball != NULL)
    {
        lv_obj_add_flag(gui.ball, LV_OBJ_FLAG_HIDDEN);
    }
}

void deepseek_gui_set_zoom(uint16_t zoom)
{
    if (zoom < 240)
    {
        zoom = 240;
    }
    if (zoom > 272)
    {
        zoom = 272;
    }
    for (int i = 0; i < 4; ++i)
    {
        if (gui.page[i] == NULL)
        {
            continue;
        }
        if (zoom == 256)
        {
            lv_obj_remove_local_style_prop(gui.page[i], LV_STYLE_TRANSFORM_ZOOM, 0);
            lv_obj_remove_local_style_prop(gui.page[i], LV_STYLE_TRANSFORM_PIVOT_X, 0);
            lv_obj_remove_local_style_prop(gui.page[i], LV_STYLE_TRANSFORM_PIVOT_Y, 0);
        }
        else
        {
            lv_obj_set_style_transform_zoom(gui.page[i], zoom, 0);
            lv_obj_set_style_transform_pivot_x(gui.page[i], 120, 0);
            lv_obj_set_style_transform_pivot_y(gui.page[i], 120, 0);
        }
    }
}

void deepseek_gui_ball(int direction)
{
    if (gui.ball == NULL)
    {
        return;
    }
    deepseek_gui_hud_show();
    lv_anim_del(gui.ball, NULL);
    lv_obj_set_x(gui.ball, 115);
    if (direction == 0)
    {
        return;
    }

    lv_coord_t target = (direction < 0) ? 65 : 175;
    static lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, gui.ball);
    lv_anim_set_exec_cb(&anim, (lv_anim_exec_xcb_t)lv_obj_set_x);
    lv_anim_set_values(&anim, 115, target);
    lv_anim_set_time(&anim, 300);
    lv_anim_set_playback_time(&anim, 300);
    lv_anim_set_playback_delay(&anim, 100);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    lv_anim_start(&anim);
}
'''
open(p, 'w', encoding='utf-8').write(s)
print('gui patched')
