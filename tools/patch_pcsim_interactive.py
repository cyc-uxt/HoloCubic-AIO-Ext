import io
p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\pcsim\main.c'
s = io.open(p, encoding='utf-8').read()

s = s.replace('''static SDL_Window *g_win = NULL;
static SDL_Renderer *g_ren = NULL;
static SDL_Texture *g_tex = NULL;''', '''static SDL_Window *g_win = NULL;
static SDL_Renderer *g_ren = NULL;
static SDL_Texture *g_tex = NULL;
static bool g_interactive = false;''')

s = s.replace('static int sdl_boot(void)', 'static int sdl_boot(bool interactive)')

s = s.replace('''    g_win = SDL_CreateWindow("HoloCubic DeepSeek LVGL 8.3 PC simulator",
                             SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                             SIM_W, SIM_H, SDL_WINDOW_HIDDEN);''', '''    int win_w = interactive ? SIM_W * 3 : SIM_W;
    int win_h = interactive ? SIM_H * 3 : SIM_H;
    g_win = SDL_CreateWindow("DeepSeek PC Simulator  |  Left/Right = page, Up/Down = ball, 1-4 = page, Esc = quit",
                             SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                             win_w, win_h,
                             interactive ? SDL_WINDOW_SHOWN : SDL_WINDOW_HIDDEN);''')

s = s.replace('''    g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888,
                              SDL_TEXTUREACCESS_STREAMING, SIM_W, SIM_H);''', '''    if (interactive)
    {
        SDL_RenderSetLogicalSize(g_ren, SIM_W, SIM_H);
    }
    g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888,
                              SDL_TEXTUREACCESS_STREAMING, SIM_W, SIM_H);''')

# insert present/loop before main
marker = 'int main(int argc, char **argv)'
idx = s.index(marker)
interactive_code = '''static void present_fb(void)
{
    if (g_ren == NULL || g_tex == NULL)
    {
        return;
    }
    SDL_UpdateTexture(g_tex, NULL, g_fb, SIM_W * (int)sizeof(uint32_t));
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_RenderClear(g_ren);
    SDL_RenderCopy(g_ren, g_tex, NULL, NULL);
    SDL_RenderPresent(g_ren);
}

static int interactive_loop(void)
{
    uint8_t page = 0;
    bool quit = false;
    uint32_t hud_until = 0;

    deepseek_gui_set_page(page);
    lv_obj_invalidate(lv_scr_act());
    lvgl_settle();

    while (!quit)
    {
        SDL_Event e;
        while (SDL_PollEvent(&e) != 0)
        {
            if (e.type == SDL_QUIT)
            {
                quit = true;
            }
            else if (e.type == SDL_KEYDOWN)
            {
                switch (e.key.keysym.sym)
                {
                case SDLK_ESCAPE:
                case SDLK_q:
                    quit = true;
                    break;
                case SDLK_LEFT:
                    page = (uint8_t)((page + 3) & 0x03);
                    deepseek_gui_set_page(page);
                    deepseek_gui_ball(-1);
                    hud_until = SDL_GetTicks() + 900;
                    break;
                case SDLK_RIGHT:
                    page = (uint8_t)((page + 1) & 0x03);
                    deepseek_gui_set_page(page);
                    deepseek_gui_ball(1);
                    hud_until = SDL_GetTicks() + 900;
                    break;
                case SDLK_UP:
                    deepseek_gui_ball_scale(1);
                    hud_until = SDL_GetTicks() + 900;
                    break;
                case SDLK_DOWN:
                    deepseek_gui_ball_scale(-1);
                    hud_until = SDL_GetTicks() + 900;
                    break;
                case SDLK_1:
                case SDLK_2:
                case SDLK_3:
                case SDLK_4:
                    page = (uint8_t)(e.key.keysym.sym - SDLK_1);
                    deepseek_gui_set_page(page);
                    break;
                default:
                    break;
                }
            }
        }

        lv_tick_inc(16);
        lv_timer_handler();
        present_fb();

        if (hud_until != 0 && SDL_GetTicks() > hud_until)
        {
            deepseek_gui_hud_hide();
            hud_until = 0;
        }
        SDL_Delay(14);
    }
    return 0;
}

'''
s = s[:idx] + interactive_code + s[idx:]

s = s.replace('''    const char *out_dir = (argc > 1) ? argv[1] : "docs/pcsim";''', '''    const char *out_dir = (argc > 1) ? argv[1] : "docs/pcsim";
    g_interactive = (argc > 2 && strcmp(argv[2], "--interactive") == 0);''')

s = s.replace('if (sdl_boot() != 0)', 'if (sdl_boot(g_interactive) != 0)')

s = s.replace('''    deepseek_gui_update(&state, true, "192.168.1.4");
    lvgl_settle();

    for (uint8_t page = 0; page < SIM_PAGES; ++page)''', '''    deepseek_gui_update(&state, true, "192.168.1.4");
    lvgl_settle();

    if (g_interactive)
    {
        int rc = interactive_loop();
        deepseek_gui_del();
        sdl_shutdown();
        return rc;
    }

    for (uint8_t page = 0; page < SIM_PAGES; ++page)''')

io.open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('interactive pcsim patched')
