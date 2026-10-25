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

extern const lv_font_t font_zh18;
extern const lv_font_t font_zh24;

typedef struct
{
    lv_obj_t *scr;
    lv_obj_t *state;
    lv_obj_t *percent;
    lv_obj_t *bar;
    lv_obj_t *addr;
    lv_obj_t *hint1;
    lv_obj_t *hint2;
} OtaGui;

static OtaGui gui;
static lv_obj_t *prev_scr = NULL;

static lv_obj_t *add_label(lv_obj_t *parent, int x, int y, int w,
                           const lv_font_t *font, uint32_t color,
                           lv_text_align_t align, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_width(label, w);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, align, 0);
    lv_label_set_text(label, text);
    return label;
}

static void add_separator(lv_obj_t *parent, int x, int y, int w)
{
    lv_obj_t *line = lv_obj_create(parent);
    lv_obj_set_size(line, w, 1);
    lv_obj_set_pos(line, x, y);
    lv_obj_set_style_bg_color(line, lv_color_hex(OTA_COL_LINE), 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(line, 0, 0);
    lv_obj_set_style_pad_all(line, 0, 0);
}

void ota_gui_init(void)
{
    memset(&gui, 0, sizeof(gui));

    gui.scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(gui.scr, lv_color_hex(OTA_COL_BG), 0);
    lv_obj_set_style_bg_opa(gui.scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(gui.scr, 0, 0);
    lv_obj_clear_flag(gui.scr, LV_OBJ_FLAG_SCROLLABLE);

    add_label(gui.scr, 10, 3, 130, &lv_font_montserrat_24, OTA_COL_ACCENT,
              LV_TEXT_ALIGN_LEFT, "ota");
    gui.state = add_label(gui.scr, 130, 3, 100, &font_zh24, OTA_COL_AMBER,
                          LV_TEXT_ALIGN_RIGHT, "等待");
    add_separator(gui.scr, 12, 31, 216);

    add_label(gui.scr, 12, 40, 180, &font_zh18, OTA_COL_DIM,
              LV_TEXT_ALIGN_LEFT, "固件网络升级");
    gui.percent = add_label(gui.scr, 10, 62, 200, &lv_font_montserrat_48,
                            OTA_COL_ACCENT, LV_TEXT_ALIGN_LEFT, "--%");

    gui.bar = lv_obj_create(gui.scr);
    lv_obj_set_size(gui.bar, 216, 8);
    lv_obj_set_pos(gui.bar, 12, 122);
    lv_obj_set_style_bg_color(gui.bar, lv_color_hex(OTA_COL_BAR), 0);
    lv_obj_set_style_bg_opa(gui.bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(gui.bar, 0, 0);
    lv_obj_set_style_radius(gui.bar, 4, 0);
    lv_obj_set_style_pad_all(gui.bar, 0, 0);

    gui.addr = add_label(gui.scr, 12, 138, 216, &font_zh18, OTA_COL_TEXT,
                         LV_TEXT_ALIGN_LEFT, "地址 --");
    gui.hint1 = add_label(gui.scr, 12, 164, 216, &font_zh18, OTA_COL_DIM,
                          LV_TEXT_ALIGN_LEFT, "电脑: POST /firmware");
    gui.hint2 = add_label(gui.scr, 12, 188, 216, &font_zh18, OTA_COL_DIM,
                          LV_TEXT_ALIGN_LEFT, "浏览器: /update");

    add_separator(gui.scr, 12, 216, 216);
    add_label(gui.scr, 10, 220, 220, &lv_font_montserrat_14, OTA_COL_DIM,
              LV_TEXT_ALIGN_LEFT, "down = exit");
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

void ota_gui_update(const char *state, int percent, const char *addr,
                    bool wifi_ok)
{
    if (gui.scr == NULL)
    {
        return;
    }
    char buf[64];

    if (state != NULL)
    {
        lv_label_set_text(gui.state, state);
        uint32_t color = OTA_COL_AMBER;
        if (strstr(state, "完成") != NULL || strstr(state, "就绪") != NULL)
        {
            color = OTA_COL_GREEN;
        }
        else if (strstr(state, "失败") != NULL || strstr(state, "错误") != NULL)
        {
            color = OTA_COL_RED;
        }
        lv_obj_set_style_text_color(gui.state, lv_color_hex(color), 0);
    }

    if (percent > 0)
    {
        snprintf(buf, sizeof(buf), "%d%%", percent);
        lv_label_set_text(gui.percent, buf);
        int w = 216 * percent / 100;
        if (w < 4)
        {
            w = 4;
        }
        lv_obj_set_width(gui.bar, w);
        lv_obj_set_style_bg_color(gui.bar, lv_color_hex(OTA_COL_ACCENT), 0);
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

