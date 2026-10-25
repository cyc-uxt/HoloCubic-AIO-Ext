#include "ota_app_gui.h"

#include <stdio.h>
#include <string.h>

#define OTA_COL_BG 0x070B12
#define OTA_COL_LINE 0x172233
#define OTA_COL_TEXT 0xE8F1F5
#define OTA_COL_DIM 0x5A6A78
#define OTA_COL_ACCENT 0x4EA1FF
#define OTA_COL_GREEN 0x00E5A0
#define OTA_COL_AMBER 0xFFB020
#define OTA_COL_RED 0xFF4D5E
#define OTA_COL_BAR 0x1A3550

/* 干净的 OTA 进度页:标题 / 状态 / 大号百分比 / 进度条 / 字节数 / 地址 */
typedef struct
{
    lv_obj_t *scr;
    lv_obj_t *status;
    lv_obj_t *pct;
    lv_obj_t *bar;
    lv_obj_t *bytes;
    lv_obj_t *addr;
    lv_obj_t *hint;
} OtaGui;

static OtaGui gui;
static lv_obj_t *prev_scr = NULL;

static lv_obj_t *mk_label(lv_obj_t *parent, int x, int y, int w,
                          const lv_font_t *font, uint32_t color,
                          lv_text_align_t align, const char *text)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(l, align, 0);
    lv_label_set_text(l, text);
    return l;
}

static void sep(lv_obj_t *parent, int y)
{
    lv_obj_t *s = lv_obj_create(parent);
    lv_obj_set_size(s, 216, 1);
    lv_obj_set_pos(s, 12, y);
    lv_obj_set_style_bg_color(s, lv_color_hex(OTA_COL_LINE), 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s, 0, 0);
    lv_obj_set_style_pad_all(s, 0, 0);
    lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
}

void ota_gui_init(void)
{
    memset(&gui, 0, sizeof(gui));

    gui.scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(gui.scr, lv_color_hex(OTA_COL_BG), 0);
    lv_obj_set_style_bg_opa(gui.scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(gui.scr, 0, 0);
    lv_obj_clear_flag(gui.scr, LV_OBJ_FLAG_SCROLLABLE);

    mk_label(gui.scr, 10, 3, 120, &lv_font_montserrat_24, OTA_COL_ACCENT,
             LV_TEXT_ALIGN_LEFT, "ota");
    gui.status = mk_label(gui.scr, 120, 8, 110, &lv_font_montserrat_14,
                          OTA_COL_DIM, LV_TEXT_ALIGN_RIGHT, "WAITING");
    sep(gui.scr, 31);

    /* 大号百分比 */
    gui.pct = mk_label(gui.scr, 0, 50, 240, &lv_font_montserrat_48,
                       OTA_COL_TEXT, LV_TEXT_ALIGN_CENTER, "--%");

    /* 进度条:轨道在下,填充在上 */
    lv_obj_t *track = lv_obj_create(gui.scr);
    lv_obj_set_size(track, 216, 12);
    lv_obj_set_pos(track, 12, 124);
    lv_obj_set_style_bg_color(track, lv_color_hex(OTA_COL_BAR), 0);
    lv_obj_set_style_bg_opa(track, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(track, 0, 0);
    lv_obj_set_style_radius(track, 6, 0);
    lv_obj_set_style_pad_all(track, 0, 0);
    lv_obj_clear_flag(track, LV_OBJ_FLAG_SCROLLABLE);

    gui.bar = lv_obj_create(gui.scr);
    lv_obj_set_size(gui.bar, 4, 12);
    lv_obj_set_pos(gui.bar, 12, 124);
    lv_obj_set_style_bg_color(gui.bar, lv_color_hex(OTA_COL_ACCENT), 0);
    lv_obj_set_style_bg_opa(gui.bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(gui.bar, 0, 0);
    lv_obj_set_style_radius(gui.bar, 6, 0);
    lv_obj_set_style_pad_all(gui.bar, 0, 0);
    lv_obj_clear_flag(gui.bar, LV_OBJ_FLAG_SCROLLABLE);

    /* 字节数 + 地址 + 提示 */
    gui.bytes = mk_label(gui.scr, 12, 146, 216, &lv_font_montserrat_14,
                         OTA_COL_DIM, LV_TEXT_ALIGN_CENTER, "--");
    gui.addr = mk_label(gui.scr, 12, 176, 216, &lv_font_montserrat_20,
                        OTA_COL_TEXT, LV_TEXT_ALIGN_CENTER, "NO WIFI");
    gui.hint = mk_label(gui.scr, 12, 202, 216, &lv_font_montserrat_14,
                        OTA_COL_DIM, LV_TEXT_ALIGN_CENTER, "down = exit");
}

void ota_gui_load(void)
{
    if (gui.scr != NULL)
    {
        prev_scr = lv_scr_act();
        lv_scr_load(gui.scr);
    }
}

void ota_gui_del(void)
{
    if (gui.scr != NULL)
    {
        if (lv_scr_act() == gui.scr && prev_scr != NULL)
        {
            lv_scr_load(prev_scr);
        }
        lv_obj_del(gui.scr);
    }
    prev_scr = NULL;
    memset(&gui, 0, sizeof(gui));
}

static void fmt_size(uint32_t bytes, char *out, size_t n)
{
    if (bytes >= 1024UL * 1024UL)
    {
        snprintf(out, n, "%.1f MB", (double)bytes / (1024.0 * 1024.0));
    }
    else if (bytes >= 1024UL)
    {
        snprintf(out, n, "%lu.%lu KB", (unsigned long)(bytes / 1024UL),
                 (unsigned long)((bytes % 1024UL) * 10UL / 1024UL));
    }
    else
    {
        snprintf(out, n, "%lu B", (unsigned long)bytes);
    }
}

void ota_gui_update(const char *state, int percent, uint32_t written,
                    uint32_t total, const char *addr, bool wifi_ok)
{
    if (gui.scr == NULL)
    {
        return;
    }
    char buf[80];
    int pct = percent < 0 ? 0 : (percent > 100 ? 100 : percent);

    if (state != NULL)
    {
        lv_label_set_text(gui.status, state);
        uint32_t c = OTA_COL_DIM;
        if (strstr(state, "FEED") != NULL)
        {
            c = OTA_COL_AMBER;
        }
        else if (strstr(state, "DONE") != NULL)
        {
            c = OTA_COL_GREEN;
        }
        else if (strstr(state, "FAIL") != NULL)
        {
            c = OTA_COL_RED;
        }
        else if (strstr(state, "READY") != NULL)
        {
            c = OTA_COL_ACCENT;
        }
        lv_obj_set_style_text_color(gui.status, lv_color_hex(c), 0);
    }

    if (percent >= 0)
    {
        snprintf(buf, sizeof(buf), "%d%%", pct);
        lv_label_set_text(gui.pct, buf);
        lv_obj_set_style_text_color(
            gui.pct, lv_color_hex(pct >= 99 ? OTA_COL_GREEN : OTA_COL_TEXT), 0);
    }
    else
    {
        lv_label_set_text(gui.pct, "--%");
    }

    /* 进度条宽度 = 216 × 真实写入比例 */
    int w = 216 * pct / 100;
    if (w < 4)
    {
        w = 4;
    }
    lv_obj_set_width(gui.bar, w);
    lv_obj_set_style_bg_color(gui.bar,
                              lv_color_hex(pct >= 99 ? OTA_COL_GREEN
                                                     : OTA_COL_ACCENT),
                              0);

    /* 已传 / 总量 */
    if (total > 0)
    {
        char a[16];
        char b[16];
        fmt_size(written, a, sizeof(a));
        fmt_size(total, b, sizeof(b));
        snprintf(buf, sizeof(buf), "%s / %s", a, b);
        lv_label_set_text(gui.bytes, buf);
    }
    else
    {
        lv_label_set_text(gui.bytes, "waiting for upload");
    }
    if (addr != NULL)
    {
        if (wifi_ok)
        {
            snprintf(buf, sizeof(buf), "%s:8083", addr);
            lv_label_set_text(gui.addr, buf);
        }
        else
        {
            lv_label_set_text(gui.addr, "NO WIFI");
        }
    }
}
