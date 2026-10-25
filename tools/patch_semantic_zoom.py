p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\src\app\deepseek\deepseek_gui.c'
s = open(p, encoding='utf-8').read()

s = s.replace('static DeepSeekGui gui;', 'static DeepSeekGui gui;\nstatic lv_obj_t *prev_scr = NULL;')
s = s.replace('''    if (gui.scr != NULL)
    {
        lv_scr_load(gui.scr);
    }''', '''    if (gui.scr != NULL)
    {
        prev_scr = lv_scr_act();
        lv_scr_load(gui.scr);
    }''')
s = s.replace('''    if (gui.scr != NULL)
    {
        lv_obj_del(gui.scr);
    }
    memset(&gui, 0, sizeof(gui));''', '''    if (gui.scr != NULL)
    {
        if (lv_scr_act() == gui.scr && prev_scr != NULL)
        {
            lv_scr_load(prev_scr);
        }
        lv_obj_del(gui.scr);
    }
    prev_scr = NULL;
    memset(&gui, 0, sizeof(gui));''')

# default hero font 40 (three occurrences only)
s = s.replace('gui.p0_balance = add_label(gui.page[0], 10, 54, 160,\n                               &lv_font_montserrat_48',
              'gui.p0_balance = add_label(gui.page[0], 10, 54, 160,\n                               &lv_font_montserrat_40')
s = s.replace('gui.p1_cost = add_label(gui.page[1], 10, 54, 160,\n                            &lv_font_montserrat_48',
              'gui.p1_cost = add_label(gui.page[1], 10, 54, 160,\n                            &lv_font_montserrat_40')
s = s.replace('gui.p2_hit = add_label(gui.page[2], 10, 54, 190,\n                           &lv_font_montserrat_48',
              'gui.p2_hit = add_label(gui.page[2], 10, 54, 190,\n                           &lv_font_montserrat_40')

s = s.replace('lv_obj_set_y(gui.bars[i], 211);', 'lv_obj_set_y(gui.bars[i], 197);')
s = s.replace('lv_coord_t target = (direction < 0) ? 65 : 175;', 'lv_coord_t target = (direction < 0) ? 60 : 170;')

idx = s.index('void deepseek_gui_set_zoom')
s = s[:idx] + '''void deepseek_gui_set_zoom_level(uint8_t level)
{
    if (level > 2)
    {
        level = 2;
    }
    const lv_font_t *hero = (level == 0) ? &lv_font_montserrat_32
                           : (level == 1) ? &lv_font_montserrat_40
                                          : &lv_font_montserrat_48;
    if (gui.p0_balance != NULL)
    {
        lv_obj_set_style_text_font(gui.p0_balance, hero, 0);
    }
    if (gui.p1_cost != NULL)
    {
        lv_obj_set_style_text_font(gui.p1_cost, hero, 0);
    }
    if (gui.p2_hit != NULL)
    {
        lv_obj_set_style_text_font(gui.p2_hit, hero, 0);
    }
}

void deepseek_gui_hud_show(void)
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

    lv_coord_t target = (direction < 0) ? 60 : 170;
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
print('gui semantic zoom patched')
