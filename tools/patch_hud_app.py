p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\src\app\deepseek\deepseek.cpp'
s = open(p, encoding='utf-8').read()
s = s.replace('''#define DEEPSEEK_PAGE_DEBOUNCE_MS 700UL
#define DEEPSEEK_NEUTRAL_MS 150UL
#define DEEPSEEK_ZOOM_STEP 12
#define DEEPSEEK_ZOOM_MIN 232
#define DEEPSEEK_ZOOM_MAX 280''', '''#define DEEPSEEK_PAGE_DEBOUNCE_MS 1000UL
#define DEEPSEEK_NEUTRAL_MS 300UL
#define DEEPSEEK_ZOOM_STEP 8
#define DEEPSEEK_ZOOM_MIN 240
#define DEEPSEEK_ZOOM_MAX 272''')
s = s.replace('''    bool page_locked;
    uint16_t zoom;
};''', '''    bool page_locked;
    bool hud_visible;
    uint16_t zoom;
    uint32_t hud_until_ms;
};''')
s = s.replace('''    run_data->zoom = 256;

    deepseek_gui_init();
    deepseek_gui_set_zoom(run_data->zoom);
    deepseek_gui_update(&run_data->state, false, "");''', '''    run_data->zoom = 256;

    deepseek_gui_init();
    deepseek_gui_update(&run_data->state, false, "");''')
s = s.replace('''            run_data->last_page_ms = now;
            deepseek_gui_ball(-1);''', '''            run_data->last_page_ms = now;
            run_data->hud_visible = true;
            run_data->hud_until_ms = now + 950;
            deepseek_gui_ball(-1);''')
s = s.replace('''            run_data->last_page_ms = now;
            deepseek_gui_ball(1);''', '''            run_data->last_page_ms = now;
            run_data->hud_visible = true;
            run_data->hud_until_ms = now + 950;
            deepseek_gui_ball(1);''')
s = s.replace('''            run_data->zoom = (uint16_t)(run_data->zoom + DEEPSEEK_ZOOM_STEP);
            deepseek_gui_set_zoom(run_data->zoom);''', '''            run_data->zoom = (uint16_t)(run_data->zoom + DEEPSEEK_ZOOM_STEP);
            deepseek_gui_set_zoom(run_data->zoom);
            deepseek_gui_ball(0);
            run_data->hud_visible = true;
            run_data->hud_until_ms = now + 750;''')
s = s.replace('''            run_data->zoom = (uint16_t)(run_data->zoom - DEEPSEEK_ZOOM_STEP);
            deepseek_gui_set_zoom(run_data->zoom);''', '''            run_data->zoom = (uint16_t)(run_data->zoom - DEEPSEEK_ZOOM_STEP);
            deepseek_gui_set_zoom(run_data->zoom);
            deepseek_gui_ball(0);
            run_data->hud_visible = true;
            run_data->hud_until_ms = now + 750;''')
# hide HUD after timer, insert before WiFi retry block
s = s.replace('''    if (!wifi_ok() && (now - run_data->last_wifi_retry_ms) > DEEPSEEK_WIFI_RETRY_MS)''', '''    if (run_data->hud_visible && now > run_data->hud_until_ms)
    {
        deepseek_gui_hud_hide();
        run_data->hud_visible = false;
    }

    if (!wifi_ok() && (now - run_data->last_wifi_retry_ms) > DEEPSEEK_WIFI_RETRY_MS)''')
open(p, 'w', encoding='utf-8').write(s)
print('app patched')
