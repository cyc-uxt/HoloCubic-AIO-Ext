p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\src\app\deepseek\deepseek.cpp'
s = open(p, encoding='utf-8').read()

s = s.replace('#define DEEPSEEK_GESTURE_REARM_MS 600UL', '#define DEEPSEEK_GESTURE_REARM_MS 300UL')
s = s.replace('#define DEEPSEEK_GESTURE_COOLDOWN_MS 1000UL', '#define DEEPSEEK_GESTURE_COOLDOWN_MS 700UL')
s = s.replace('#define DEEPSEEK_RETURN_HOLD_MS 1600UL', '#define DEEPSEEK_RETURN_HOLD_MS 1200UL')
s = s.replace('#define DEEPSEEK_LEFT_DEADZONE_MG 260\n', '')

s = s.replace('''    uint32_t last_dir_ms;
    uint32_t last_action_ms;
    uint32_t return_since_ms;''', '''    uint32_t last_dir_ms;
    uint32_t last_action_ms;
    uint32_t return_since_ms;
    uint32_t last_return_ms;''')

s = s.replace('''    if (active != UNKNOWN)
    {
        run_data->last_dir_ms = now;
        run_data->last_user_ms = now;
        if (run_data->dimmed)
        {
            restore_backlight();
        }
    }''', '''    if (active != UNKNOWN)
    {
        run_data->last_user_ms = now;
        /* GO_FORWORD/RETURN 是长按升级动作，不能用来刷新“回中”计时。 */
        if (active == TURN_LEFT || active == TURN_RIGHT ||
            active == UP || active == DOWN)
        {
            run_data->last_dir_ms = now;
        }
        if (run_data->dimmed)
        {
            restore_backlight();
        }
    }''')

s = s.replace('''    if (active == RETURN)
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
    }''', '''    if (active == RETURN)
    {
        if (run_data->return_since_ms == 0)
        {
            run_data->return_since_ms = now;
        }
        run_data->last_return_ms = now;
        if ((now - run_data->return_since_ms) >= DEEPSEEK_RETURN_HOLD_MS)
        {
            restore_backlight();
            stop_server();
            sys->app_exit();
            return;
        }
    }
    else if (active != UNKNOWN)
    {
        run_data->return_since_ms = 0;
        run_data->last_return_ms = 0;
    }
    else if (run_data->last_return_ms != 0 &&
             (now - run_data->last_return_ms) > 500)
    {
        /* 两个 RETURN 采样之间 controller 会塞 UNKNOWN，不能立刻清零。 */
        run_data->return_since_ms = 0;
        run_data->last_return_ms = 0;
    }''')

s = s.replace('''        bool accepted = false;
        switch (active)''', '''        bool accepted = false;

        /* 任意真实方向都先给 HUD 反馈，避免“完全没反应”的错觉。 */
        run_data->hud_visible = true;
        run_data->hud_until_ms = now + 900;
        deepseek_gui_hud_show();

        switch (active)''')

s = s.replace('''        case TURN_LEFT:
            /* 左倾驱动阈值约 11.5°，这里加 15° 死区；超过才翻页。 */
            if (act_info->v_ay <= -DEEPSEEK_LEFT_DEADZONE_MG)
            {
                set_page((uint8_t)((run_data->page + 3) & 0x03));
                deepseek_gui_ball(-1);
                accepted = true;
            }
            break;''', '''        case TURN_LEFT:
            set_page((uint8_t)((run_data->page + 3) & 0x03));
            deepseek_gui_ball(-1);
            accepted = true;
            break;''')

open(p, 'w', encoding='utf-8').write(s)
print('gesture hotfix patched')
