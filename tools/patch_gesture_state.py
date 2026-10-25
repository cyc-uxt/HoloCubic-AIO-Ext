p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\src\app\deepseek\deepseek.cpp'
s = open(p, encoding='utf-8').read()

s = s.replace('''#define DEEPSEEK_PAGE_DEBOUNCE_MS 1000UL
#define DEEPSEEK_NEUTRAL_MS 300UL
#define DEEPSEEK_ZOOM_STEP 8
#define DEEPSEEK_ZOOM_MIN 240
#define DEEPSEEK_ZOOM_MAX 272''', '''#define DEEPSEEK_GESTURE_REARM_MS 600UL
#define DEEPSEEK_GESTURE_COOLDOWN_MS 1000UL
#define DEEPSEEK_RETURN_HOLD_MS 1600UL
#define DEEPSEEK_LEFT_DEADZONE_MG 260''')

s = s.replace('''    uint32_t last_page_ms;
    uint32_t neutral_since;
    bool page_locked;
    bool hud_visible;
    uint16_t zoom;
    uint32_t hud_until_ms;''', '''    uint32_t last_dir_ms;
    uint32_t last_action_ms;
    uint32_t return_since_ms;
    bool armed;
    bool hud_visible;
    uint8_t zoom_level;
    uint32_t hud_until_ms;''')

s = s.replace('''    run_data->zoom = 256;

    deepseek_gui_init();
    deepseek_gui_update(&run_data->state, false, "");''', '''    run_data->armed = true;
    run_data->zoom_level = 1;

    deepseek_gui_init();
    deepseek_gui_set_zoom_level(run_data->zoom_level);
    deepseek_gui_update(&run_data->state, false, "");''')

start = s.index('    if (act_info->active == RETURN)')
end = s.index('    if (run_data->server_started)', start)
new_block = '''    uint32_t now = millis();
    ACTIVE_TYPE active = act_info->active;

    if (active != UNKNOWN)
    {
        run_data->last_dir_ms = now;
        run_data->last_user_ms = now;
        if (run_data->dimmed)
        {
            restore_backlight();
        }
    }

    /* 一次倾斜只允许一个动作：方向撤销 600ms 后才重新上膛。 */
    if (!run_data->armed &&
        (now - run_data->last_dir_ms) >= DEEPSEEK_GESTURE_REARM_MS)
    {
        run_data->armed = true;
    }

    /* 按住 DOWN/RETURN 约 1.6s 才退出，短按只做缩小。 */
    if (active == RETURN)
    {
        if (run_data->return_since_ms == 0)
        {
            run_data->return_since_ms = now;
        }
        if ((now - run_data->return_since_ms) >= DEEPSEEK_RETURN_HOLD_MS)
        {
            restore_backlight();
            stop_server();
            sys->app_exit();
            return;
        }
    }
    else
    {
        run_data->return_since_ms = 0;
    }

    if (active != UNKNOWN && active != RETURN && run_data->armed &&
        (now - run_data->last_action_ms) >= DEEPSEEK_GESTURE_COOLDOWN_MS)
    {
        bool accepted = false;
        switch (active)
        {
        case TURN_LEFT:
            /* 左倾驱动阈值约 11.5°，这里加 15° 死区；超过才翻页。 */
            if (act_info->v_ay <= -DEEPSEEK_LEFT_DEADZONE_MG)
            {
                set_page((uint8_t)((run_data->page + 3) & 0x03));
                deepseek_gui_ball(-1);
                accepted = true;
            }
            break;
        case TURN_RIGHT:
            set_page((uint8_t)((run_data->page + 1) & 0x03));
            deepseek_gui_ball(1);
            accepted = true;
            break;
        case UP:
            if (run_data->zoom_level < 2)
            {
                run_data->zoom_level++;
                deepseek_gui_set_zoom_level(run_data->zoom_level);
                deepseek_gui_hud_show();
                accepted = true;
            }
            break;
        case DOWN:
            if (run_data->zoom_level > 0)
            {
                run_data->zoom_level--;
                deepseek_gui_set_zoom_level(run_data->zoom_level);
                deepseek_gui_hud_show();
                accepted = true;
            }
            break;
        case SHAKE:
            run_data->last_ui_ms = 0;
            break;
        default:
            break;
        }

        if (accepted)
        {
            run_data->armed = false;
            run_data->last_action_ms = now;
            run_data->hud_visible = true;
            run_data->hud_until_ms = now + 900;
        }
    }

'''
s = s[:start] + new_block + s[end:]

s = s.replace('''    if (run_data->hud_visible && now > run_data->hud_until_ms)
    {
        deepseek_gui_hud_hide();
        run_data->hud_visible = false;
    }''', '''    if (run_data->hud_visible &&
        (int32_t)(now - run_data->hud_until_ms) >= 0)
    {
        deepseek_gui_hud_hide();
        run_data->hud_visible = false;
    }''')

open(p, 'w', encoding='utf-8').write(s)
print('gesture state machine patched')
