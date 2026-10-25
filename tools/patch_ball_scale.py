p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\src\app\deepseek\deepseek_gui.c'
s = open(p, encoding='utf-8').read()

s = s.replace('&lv_font_montserrat_40, DS_COL_TEXT,', '&lv_font_montserrat_48, DS_COL_TEXT,')
s = s.replace('&lv_font_montserrat_40, DS_COL_GREEN,', '&lv_font_montserrat_48, DS_COL_GREEN,')

idx = s.index('void deepseek_gui_set_zoom_level')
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

static void ball_reset(void)
{
    if (gui.ball == NULL)
    {
        return;
    }
    lv_obj_set_size(gui.ball, 10, 10);
    lv_obj_set_pos(gui.ball, 115, 201);
}

void deepseek_gui_ball(int direction)
{
    if (gui.ball == NULL)
    {
        return;
    }
    deepseek_gui_hud_show();
    lv_anim_del(gui.ball, NULL);
    ball_reset();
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

static void ball_scale_exec_cb(void *var, int32_t value)
{
    lv_obj_t *ball = (lv_obj_t *)var;
    if (value < 4)
    {
        value = 4;
    }
    lv_obj_set_size(ball, value, value);
    lv_obj_set_pos(ball, 120 - value / 2, 206 - value / 2);
}

/* 前后倾斜用小球放大/缩小表示，隐藏横条，避免和左右翻页混淆。 */
void deepseek_gui_ball_scale(int direction)
{
    if (gui.ball == NULL)
    {
        return;
    }
    lv_anim_del(gui.ball, NULL);
    if (gui.track != NULL)
    {
        lv_obj_add_flag(gui.track, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_clear_flag(gui.ball, LV_OBJ_FLAG_HIDDEN);
    ball_reset();

    int32_t target = (direction > 0) ? 20 : 6;
    static lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, gui.ball);
    lv_anim_set_exec_cb(&anim, ball_scale_exec_cb);
    lv_anim_set_values(&anim, 10, target);
    lv_anim_set_time(&anim, 300);
    lv_anim_set_playback_time(&anim, 300);
    lv_anim_set_playback_delay(&anim, 100);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    lv_anim_start(&anim);
}
'''
open(p, 'w', encoding='utf-8').write(s)
print('ball scale patched')
