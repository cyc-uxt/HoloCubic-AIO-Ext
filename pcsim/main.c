/*
 * HoloCubic DeepSeek LVGL 8.3 PC simulator.
 *
 * Renders the real firmware GUI (src/app/deepseek/deepseek_gui.c) with a
 * representative DeepSeekState into a 240x240 SDL2 surface and saves one PNG
 * per page (docs/pcsim/page0.png .. page3.png).
 *
 * Headless by default: run with SDL_VIDEODRIVER=dummy and the SDL software
 * renderer. Screenshots are read back with SDL_RenderReadPixels(); if SDL is
 * unavailable the LVGL framebuffer is written directly instead.
 *
 * Usage: pcsim.exe [output-dir]
 *   output-dir defaults to "docs/pcsim" (relative to the current directory).
 */
#include <SDL.h>

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#endif

#include "lvgl.h"

#include "deepseek_gui.h"
#include "sysinfo_gui.h"
#include "ota_app_gui.h"
#include "deepseek_state.h"
#include "ds_state_stub.h"
#include "png_write.h"

#define SIM_W 240
#define SIM_H 240
#define SIM_PAGES 6

#if LV_COLOR_DEPTH != 32
#error "pcsim expects LV_COLOR_DEPTH 32 in pcsim/lv_conf.h"
#endif

_Static_assert(sizeof(lv_color_t) == 4, "lv_color_t must be 32-bit for this harness");

/* ------------------------------------------------------------------------- */
/* LVGL display                                                              */
/* ------------------------------------------------------------------------- */

static lv_color_t g_lv_draw_buf[SIM_W * SIM_H];
static lv_disp_draw_buf_t g_lv_draw_buf_desc;
static lv_disp_drv_t g_lv_disp_drv;
static lv_disp_t *g_lv_disp = NULL;

/* Canonical ARGB8888 copy of everything LVGL has flushed so far. */
static uint32_t g_fb[(size_t)SIM_W * (size_t)SIM_H];

/* ------------------------------------------------------------------------- */
/* SDL2                                                                      */
/* ------------------------------------------------------------------------- */

static SDL_Window *g_win = NULL;
static SDL_Renderer *g_ren = NULL;
static SDL_Texture *g_tex = NULL;
static bool g_interactive = false;

static int ensure_dir(const char *path)
{
    int rc;
#ifdef _WIN32
    rc = _mkdir(path);
#else
    rc = mkdir(path, 0755);
#endif
    if (rc != 0 && errno != EEXIST)
    {
        fprintf(stderr, "[pcsim] cannot create output directory '%s' (errno %d)\n",
                path, errno);
        return -1;
    }
    return 0;
}

static void disp_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area,
                          lv_color_t *color_p)
{
    int32_t width = lv_area_get_width(area);
    int32_t height = lv_area_get_height(area);

    if (width > 0 && height > 0 &&
        area->x1 >= 0 && area->y1 >= 0 &&
        area->x2 < SIM_W && area->y2 < SIM_H)
    {
        for (int32_t y = 0; y < height; ++y)
        {
            memcpy(&g_fb[(size_t)(area->y1 + y) * SIM_W + (size_t)area->x1],
                   color_p + (size_t)y * (size_t)width,
                   (size_t)width * sizeof(uint32_t));
        }
    }
    lv_disp_flush_ready(drv);
}

static lv_disp_t *lvgl_boot(void)
{
    lv_init();

    lv_disp_draw_buf_init(&g_lv_draw_buf_desc, g_lv_draw_buf, NULL,
                          SIM_W * SIM_H);

    lv_disp_drv_init(&g_lv_disp_drv);
    g_lv_disp_drv.hor_res = SIM_W;
    g_lv_disp_drv.ver_res = SIM_H;
    g_lv_disp_drv.flush_cb = disp_flush_cb;
    g_lv_disp_drv.draw_buf = &g_lv_draw_buf_desc;
    /* Repaint the whole 240x240 surface every refresh: the screenshots are
     * always complete even when only a label or a bar changed. */
    g_lv_disp_drv.full_refresh = 1;

    g_lv_disp = lv_disp_drv_register(&g_lv_disp_drv);
    if (g_lv_disp == NULL)
    {
        fprintf(stderr, "[pcsim] lv_disp_drv_register failed\n");
    }
    return g_lv_disp;
}

static int sdl_boot(bool interactive)
{
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");

    if (SDL_Init(SDL_INIT_VIDEO) != 0)
    {
        fprintf(stderr, "[pcsim] SDL_Init(VIDEO) failed: %s\n", SDL_GetError());
        return -1;
    }
    printf("[pcsim] SDL video driver: %s\n",
           SDL_GetCurrentVideoDriver() != NULL ? SDL_GetCurrentVideoDriver()
                                               : "(none)");

    int win_w = interactive ? SIM_W * 3 : SIM_W;
    int win_h = interactive ? SIM_H * 3 : SIM_H;
    g_win = SDL_CreateWindow("DeepSeek PC Simulator  |  Left/Right = page, Up/Down = ball, 1-4 = page, Esc = quit",
                             SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                             win_w, win_h,
                             interactive ? SDL_WINDOW_SHOWN : SDL_WINDOW_HIDDEN);
    if (g_win == NULL)
    {
        fprintf(stderr, "[pcsim] SDL_CreateWindow failed: %s\n", SDL_GetError());
        return -1;
    }

    g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_SOFTWARE);
    if (g_ren == NULL)
    {
        g_ren = SDL_CreateRenderer(g_win, -1, 0);
    }
    if (g_ren == NULL)
    {
        fprintf(stderr, "[pcsim] SDL_CreateRenderer failed: %s\n",
                SDL_GetError());
        return -1;
    }

    if (interactive)
    {
        SDL_RenderSetLogicalSize(g_ren, SIM_W, SIM_H);
    }
    g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888,
                              SDL_TEXTUREACCESS_STREAMING, SIM_W, SIM_H);
    if (g_tex == NULL)
    {
        fprintf(stderr, "[pcsim] SDL_CreateTexture failed: %s\n",
                SDL_GetError());
        return -1;
    }

    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_RenderClear(g_ren);
    {
        SDL_RendererInfo info;
        const char *renderer_name = "(unknown)";
        if (SDL_GetRendererInfo(g_ren, &info) == 0 && info.name != NULL)
        {
            renderer_name = info.name;
        }
        printf("[pcsim] SDL window: %dx%d (hidden), renderer: %s\n", SIM_W,
               SIM_H, renderer_name);
    }
    return 0;
}

static void sdl_shutdown(void)
{
    if (g_tex != NULL)
    {
        SDL_DestroyTexture(g_tex);
        g_tex = NULL;
    }
    if (g_ren != NULL)
    {
        SDL_DestroyRenderer(g_ren);
        g_ren = NULL;
    }
    if (g_win != NULL)
    {
        SDL_DestroyWindow(g_win);
        g_win = NULL;
    }
    if (SDL_WasInit(SDL_INIT_VIDEO) != 0)
    {
        SDL_Quit();
    }
}

/* Pump LVGL until the current page is fully laid out and flushed. */
static void lvgl_settle(void)
{
    for (int i = 0; i < 10; ++i)
    {
        lv_tick_inc(16);
        lv_timer_handler();
        SDL_Delay(2);
    }
    lv_refr_now(g_lv_disp);
}

/* OTA 页面预览:鲸鱼娘随进度变胖(数值随便给,只为看效果) */
static int capture_ota(const char *out_dir)
{
    char path[1024];
    ota_gui_init();
    ota_gui_load();
    ota_gui_update("FEEDING", 62, 1468000, 2360000, "192.168.1.50", true);
    lv_obj_invalidate(lv_scr_act());
    lvgl_settle();
    snprintf(path, sizeof(path), "%s/ota.png", out_dir);
    int rc = png_write_argb8888(path, g_fb, SIM_W, SIM_H);
    if (rc == 0)
    {
        printf("[pcsim] ota -> %s (%dx%d)\n", path, SIM_W, SIM_H);
    }

    ota_gui_update("DONE", 100, 2360000, 2360000, "192.168.1.50", true);
    lv_obj_invalidate(lv_scr_act());
    lvgl_settle();
    snprintf(path, sizeof(path), "%s/ota_done.png", out_dir);
    if (png_write_argb8888(path, g_fb, SIM_W, SIM_H) == 0)
    {
        printf("[pcsim] ota_done -> %s (%dx%d)\n", path, SIM_W, SIM_H);
    }
    ota_gui_del();
    return rc;
}
/* 用代表性数值渲染 sysinfo 页面(数据来自真机 API,模拟器里用典型值) */
static int capture_sysinfo(const char *out_dir)
{
    SysInfoView v;
    char path[1024];
    memset(&v, 0, sizeof(v));
    v.heap_used_k = 132U;
    v.heap_total_k = 320U;
    v.heap_min_k = 96U;
    v.heap_max_alloc_k = 88U;
    v.flash_used_k = 2214U;
    v.flash_total_k = 3200U;
    v.psram_used_k = 1280U;
    v.psram_total_k = 8192U;
    v.uptime_s = 12U * 3600U + 34U * 60U;
    v.rssi = -58;
    v.temp_c = 43;
    v.cpu_mhz = 240U;
    v.wifi_ok = true;

    sysinfo_gui_init();
    sysinfo_gui_load();
    sysinfo_gui_update(&v);
    lv_obj_invalidate(lv_scr_act());
    lvgl_settle();

    snprintf(path, sizeof(path), "%s/sysinfo.png", out_dir);
    int rc = png_write_argb8888(path, g_fb, SIM_W, SIM_H);
    if (rc == 0)
    {
        printf("[pcsim] sysinfo -> %s (%dx%d)\n", path, SIM_W, SIM_H);
    }

    /* 第二页:内存分布图 */
    sysinfo_gui_set_page(1);
    lv_obj_invalidate(lv_scr_act());
    lvgl_settle();
    snprintf(path, sizeof(path), "%s/sysinfo_map.png", out_dir);
    if (png_write_argb8888(path, g_fb, SIM_W, SIM_H) == 0)
    {
        printf("[pcsim] sysinfo_map -> %s (%dx%d)\n", path, SIM_W, SIM_H);
    }

    sysinfo_gui_del();
    return rc;
}
static int capture_page(uint8_t page, const char *out_dir)
{
    char path[1024];
    const uint32_t *pixels_to_write = g_fb;
    uint32_t *readback = NULL;
    int rc;

    deepseek_gui_set_page(page);
    lv_obj_invalidate(lv_scr_act());
    lvgl_settle();

    snprintf(path, sizeof(path), "%s/page%u.png", out_dir, (unsigned)page);

    if (g_ren != NULL && g_tex != NULL)
    {
        readback = (uint32_t *)malloc((size_t)SIM_W * SIM_H * sizeof(uint32_t));
        if (readback != NULL &&
            SDL_UpdateTexture(g_tex, NULL, g_fb,
                              SIM_W * (int)sizeof(uint32_t)) == 0 &&
            SDL_RenderClear(g_ren) == 0 &&
            SDL_RenderCopy(g_ren, g_tex, NULL, NULL) == 0)
        {
            if (SDL_RenderReadPixels(g_ren, NULL, SDL_PIXELFORMAT_ARGB8888,
                                     readback,
                                     SIM_W * (int)sizeof(uint32_t)) == 0)
            {
                pixels_to_write = readback;
                printf("[pcsim] page %u: SDL_RenderReadPixels OK\n",
                       (unsigned)page);
            }
            else
            {
                fprintf(stderr,
                        "[pcsim] page %u: SDL_RenderReadPixels failed (%s); "
                        "falling back to the LVGL framebuffer\n",
                        (unsigned)page, SDL_GetError());
            }
        }
        else
        {
            fprintf(stderr,
                    "[pcsim] page %u: SDL texture upload/copy failed (%s); "
                    "falling back to the LVGL framebuffer\n",
                    (unsigned)page, SDL_GetError());
        }
    }

    rc = png_write_argb8888(path, pixels_to_write, SIM_W, SIM_H);
    if (rc != 0)
    {
        fprintf(stderr, "[pcsim] page %u: PNG write failed for '%s'\n",
                (unsigned)page, path);
    }
    else
    {
        printf("[pcsim] page %u -> %s (%dx%d)\n", (unsigned)page, path, SIM_W,
               SIM_H);
    }

    free(readback);
    return rc;
}

static void present_fb(void)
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
                    page = (uint8_t)((page + SIM_PAGES - 1) % SIM_PAGES);
                    deepseek_gui_set_page(page);
                    deepseek_gui_ball(-1);
                    hud_until = SDL_GetTicks() + 900;
                    break;
                case SDLK_RIGHT:
                    page = (uint8_t)((page + 1) % SIM_PAGES);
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
                case SDLK_5:
                case SDLK_6:
                    if (e.key.keysym.sym - SDLK_1 >= SIM_PAGES)
                    {
                        break;
                    }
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

int main(int argc, char **argv)
{
    const char *out_dir = (argc > 1) ? argv[1] : "docs/pcsim";
    g_interactive = (argc > 2 && strcmp(argv[2], "--interactive") == 0);
    DeepSeekState state;
    int failures = 0;

    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    printf("[pcsim] HoloCubic DeepSeek LVGL %d.%d.%d PC simulator\n",
           LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, LVGL_VERSION_PATCH);

    if (ensure_dir(out_dir) != 0)
    {
        return 1;
    }

    if (lvgl_boot() == NULL)
    {
        return 1;
    }

    if (sdl_boot(g_interactive) != 0)
    {
        fprintf(stderr,
                "[pcsim] WARNING: no SDL renderer; PNGs will come straight "
                "from the LVGL framebuffer\n");
        sdl_shutdown();
    }

    ds_pcsim_fill_state(&state);
    printf("[pcsim] state: balance=%lu cents, cost=%lu micros, tokens=%llu, "
           "calls=%lu, hit=%u permille, peak=%s, model=%s\n",
           (unsigned long)state.balance_cents,
           (unsigned long)state.today_cost_micros,
           (unsigned long long)state.today_tokens,
           (unsigned long)state.today_calls,
           (unsigned)state.cache_hit_permille, state.peak ? "yes" : "no",
           state.model);

    deepseek_gui_init();
    deepseek_gui_load();
    deepseek_gui_update(&state, true, "192.168.1.50");
    lvgl_settle();

    if (g_interactive)
    {
        int rc = interactive_loop();
        deepseek_gui_del();
        sdl_shutdown();
        return rc;
    }

    for (uint8_t page = 0; page < SIM_PAGES; ++page)
    {
        if (capture_page(page, out_dir) != 0)
        {
            ++failures;
        }
    }

    deepseek_gui_del();
    sdl_shutdown();

    if (failures != 0)
    {
        fprintf(stderr, "[pcsim] %d of %d pages failed\n", failures, SIM_PAGES);
        return 1;
    }

    if (capture_sysinfo(out_dir) != 0) { ++failures; }
    if (capture_ota(out_dir) != 0) { ++failures; }

    printf("[pcsim] done: %d PNGs written to '%s'\n", SIM_PAGES, out_dir);
    return 0;
}
