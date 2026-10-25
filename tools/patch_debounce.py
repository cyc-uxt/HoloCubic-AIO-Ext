p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\src\app\deepseek\deepseek.cpp'
s = open(p, encoding='utf-8').read()

s = s.replace('''#define DEEPSEEK_WIFI_ALIVE_MS 20000UL
''', '''#define DEEPSEEK_WIFI_ALIVE_MS 20000UL
#define DEEPSEEK_PAGE_DEBOUNCE_MS 700UL
#define DEEPSEEK_NEUTRAL_MS 150UL
#define DEEPSEEK_ZOOM_STEP 12
#define DEEPSEEK_ZOOM_MIN 232
#define DEEPSEEK_ZOOM_MAX 280
''')

s = s.replace('''    uint32_t last_wifi_retry_ms;
    uint32_t last_wifi_alive_ms;
};''', '''    uint32_t last_wifi_retry_ms;
    uint32_t last_wifi_alive_ms;
    uint32_t last_page_ms;
    uint32_t neutral_since;
    bool page_locked;
    uint16_t zoom;
};''')

s = s.replace('''    run_data->last_user_ms = millis();
    run_data->last_wifi_retry_ms = millis();

    deepseek_gui_init();
    deepseek_gui_update(&run_data->state, false, "");''', '''    run_data->last_user_ms = millis();
    run_data->last_wifi_retry_ms = millis();
    run_data->zoom = 256;

    deepseek_gui_init();
    deepseek_gui_set_zoom(run_data->zoom);
    deepseek_gui_update(&run_data->state, false, "");''')

s = s.replace('''    bool user_action = (act_info->active != UNKNOWN);
    if (user_action)
    {
        run_data->last_user_ms = millis();
        if (run_data->dimmed)
        {
            restore_backlight();
        }
    }
''', '''    uint32_t now = millis();
    bool neutral = (act_info->active == UNKNOWN);
    if (neutral)
    {
        if (run_data->neutral_since == 0)
        {
            run_data->neutral_since = now;
        }
        if ((now - run_data->neutral_since) >= DEEPSEEK_NEUTRAL_MS)
        {
            run_data->page_locked = false;
        }
    }
    else
    {
        run_data->neutral_since = 0;
    }

    bool user_action = (act_info->active != UNKNOWN);
    if (user_action)
    {
        run_data->last_user_ms = now;
        if (run_data->dimmed)
        {
            restore_backlight();
        }
    }
''')

start = s.index('    switch (act_info->active)')
end = s.index('    if (run_data->server_started)', start)
new_switch = '''    switch (act_info->active)
    {
    case TURN_LEFT:
        if (!run_data->page_locked &&
            (now - run_data->last_page_ms) >= DEEPSEEK_PAGE_DEBOUNCE_MS)
        {
            set_page((uint8_t)((run_data->page + 3) & 0x03));
            run_data->page_locked = true;
            run_data->last_page_ms = now;
            deepseek_gui_ball(-1);
        }
        break;
    case TURN_RIGHT:
    case GO_FORWORD:
        if (!run_data->page_locked &&
            (now - run_data->last_page_ms) >= DEEPSEEK_PAGE_DEBOUNCE_MS)
        {
            set_page((uint8_t)((run_data->page + 1) & 0x03));
            run_data->page_locked = true;
            run_data->last_page_ms = now;
            deepseek_gui_ball(1);
        }
        break;
    case UP:
        if ((uint16_t)(run_data->zoom + DEEPSEEK_ZOOM_STEP) <= DEEPSEEK_ZOOM_MAX)
        {
            run_data->zoom = (uint16_t)(run_data->zoom + DEEPSEEK_ZOOM_STEP);
            deepseek_gui_set_zoom(run_data->zoom);
        }
        break;
    case DOWN:
        if (run_data->zoom >= (uint16_t)(DEEPSEEK_ZOOM_MIN + DEEPSEEK_ZOOM_STEP))
        {
            run_data->zoom = (uint16_t)(run_data->zoom - DEEPSEEK_ZOOM_STEP);
            deepseek_gui_set_zoom(run_data->zoom);
        }
        break;
    case SHAKE:
        run_data->last_ui_ms = 0;
        break;
    default:
        break;
    }

'''
s = s[:start] + new_switch + s[end:]

s = s.replace('''    uint32_t now = millis();
    if (!wifi_ok() && (now - run_data->last_wifi_retry_ms) > DEEPSEEK_WIFI_RETRY_MS)''', '''    if (!wifi_ok() && (now - run_data->last_wifi_retry_ms) > DEEPSEEK_WIFI_RETRY_MS)''')

open(p, 'w', encoding='utf-8').write(s)
print('patched cpp')
