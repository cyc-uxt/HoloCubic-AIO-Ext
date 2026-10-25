p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\src\app\deepseek\deepseek.cpp'
s = open(p, encoding='utf-8').read()

s = s.replace('#define DEEPSEEK_RETURN_HOLD_MS 1200UL\n', '')

s = s.replace('''    uint32_t last_dir_ms;
    uint32_t last_action_ms;
    uint32_t return_since_ms;
    uint32_t last_return_ms;''', '''    uint32_t last_dir_ms;
    uint32_t last_action_ms;''')

# replace the whole RETURN hold block with immediate DOWN/RETURN exit
start = s.index('    /* 按住 DOWN/RETURN 约 1.6s 才退出，短按只做缩小。 */')
end = s.index('    if (active != UNKNOWN && active != RETURN && run_data->armed &&', start)
new_exit = '''    /* 下倾/后仰直接退出；不再要求长按。 */
    if (active == DOWN || active == RETURN)
    {
        restore_backlight();
        stop_server();
        sys->app_exit();
        return;
    }

'''
s = s[:start] + new_exit + s[end:]

# remove DOWN case from action switch (exit handled above)
s = s.replace('''        case DOWN:
            deepseek_gui_ball_scale(-1);
            accepted = true;
            break;
''', '')

s = s.replace('''    if (active != UNKNOWN && active != RETURN && run_data->armed &&''', '''    if (active != UNKNOWN && run_data->armed &&''')

open(p, 'w', encoding='utf-8').write(s)
print('direct down exit patched')
