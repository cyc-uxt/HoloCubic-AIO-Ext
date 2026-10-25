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
#define OTA_COL_BELLY 0xE8F1F5
#define OTA_COL_BLUSH 0xFF9BB0
#define OTA_COL_EYE 0x08121F

/* 鲸鱼娘:身体随进度变胖,气泡随进度增多。全部用 lv_obj 画,零图片资源。 */
typedef struct
{
    lv_obj_t *scr;
    lv_obj_t *status;
    lv_obj_t *body;
    lv_obj_t *belly;
    lv_obj_t *eye_l;
    lv_obj_t *eye_r;
    lv_obj_t *blush_l;
    lv_obj_t *blush_r;
    lv_obj_t *tail;
    lv_obj_t *bubbles[3];
    lv_obj_t *bar;
    lv_obj_t *addr;
    lv_obj_t *pct;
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

static lv_obj_t *mk_circle(lv_obj_t *parent, int size, uint32_t color)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_set_size(o, size, size);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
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
    gui.status = mk_label(gui.scr, 130, 8, 100, &lv_font_montserrat_14,
                          OTA_COL_DIM, LV_TEXT_ALIGN_RIGHT, "WAITING");
    sep(gui.scr, 31);

    /* 气泡(越多 = 进度越满) */
    gui.bubbles[0] = mk_circle(gui.scr, 10, OTA_COL_ACCENT);
    gui.bubbles[1] = mk_circle(gui.scr, 7, OTA_COL_ACCENT);
    gui.bubbles[2] = mk_circle(gui.scr, 5, OTA_COL_ACCENT);
    lv_obj_set_style_bg_opa(gui.bubbles[0], LV_OPA_50, 0);
    lv_obj_set_style_bg_opa(gui.bubbles[1], LV_OPA_50, 0);
    lv_obj_set_style_bg_opa(gui.bubbles[2], LV_OPA_50, 0);
    lv_obj_set_pos(gui.bubbles[0], 78, 64);
    lv_obj_set_pos(gui.bubbles[1], 96, 52);
    lv_obj_set_pos(gui.bubbles[2], 112, 66);

    /* 尾巴(在身体后面) */
    gui.tail = mk_circle(gui.scr, 26, OTA_COL_ACCENT);

    /* 身体 + 肚皮 */
    gui.body = mk_circle(gui.scr, 92, OTA_COL_ACCENT);
    gui.belly = mk_circle(gui.scr, 56, OTA_COL_BELLY);

    /* 眼睛 + 腮红 */
    gui.eye_l = mk_circle(gui.scr, 7, OTA_COL_EYE);
    gui.eye_r = mk_circle(gui.scr, 7, OTA_COL_EYE);
    gui.blush_l = mk_circle(gui.scr, 9, OTA_COL_BLUSH);
    gui.blush_r = mk_circle(gui.scr, 9, OTA_COL_BLUSH);

    /* 进度条:先画轨道,再画填充(填充在上层) */
    lv_obj_t *track = lv_obj_create(gui.scr);
    lv_obj_set_size(track, 216, 8);
    lv_obj_set_pos(track, 12, 186);
    lv_obj_set_style_bg_color(track, lv_color_hex(OTA_COL_BAR), 0);
    lv_obj_set_style_bg_opa(track, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(track, 0, 0);
    lv_obj_set_style_radius(track, 4, 0);
    lv_obj_set_style_pad_all(track, 0, 0);
    lv_obj_clear_flag(track, LV_OBJ_FLAG_SCROLLABLE);

    gui.bar = lv_obj_create(gui.scr);
    lv_obj_set_size(gui.bar, 4, 8);
    lv_obj_set_pos(gui.bar, 12, 186);
    lv_obj_set_style_bg_color(gui.bar, lv_color_hex(OTA_COL_ACCENT), 0);
    lv_obj_set_style_bg_opa(gui.bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(gui.bar, 0, 0);
    lv_obj_set_style_radius(gui.bar, 4, 0);
    lv_obj_set_style_pad_all(gui.bar, 0, 0);
    lv_obj_clear_flag(gui.bar, LV_OBJ_FLAG_SCROLLABLE);

    gui.pct = mk_label(gui.scr, 12, 44, 100, &lv_font_montserrat_20,
                       OTA_COL_TEXT, LV_TEXT_ALIGN_LEFT, "--%");
    gui.addr = mk_label(gui.scr, 12, 200, 216, &lv_font_montserrat_14,
                        OTA_COL_DIM, LV_TEXT_ALIGN_LEFT, "NO WIFI");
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

/* 以 (cx,cy) 为中心摆放 */
static void center_at(lv_obj_t *o, int cx, int cy, int w, int h)
{
    lv_obj_set_size(o, w, h);
    lv_obj_set_pos(o, cx - w / 2, cy - h / 2);
}

void ota_gui_update(const char *state, int percent, const char *addr,
                    bool wifi_ok)
{
    if (gui.scr == NULL)
    {
        return;
    }
    char buf[64];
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

    /* 鲸鱼娘变胖:92x84 → 156x132 */
    int bw = 92 + pct * 64 / 100;
    int bh = 84 + pct * 48 / 100;
    const int cx = 118;
    const int cy = 126;
    center_at(gui.body, cx, cy, bw, bh);

    center_at(gui.belly, cx, cy + bh / 5, bw * 62 / 100, bh * 52 / 100);

    int eye_dx = bw / 5;
    int eye_y = cy - bh / 8;
    center_at(gui.eye_l, cx - eye_dx, eye_y, 7, 7);
    center_at(gui.eye_r, cx + eye_dx, eye_y, 7, 7);
    center_at(gui.blush_l, cx - eye_dx - 7, eye_y + 12, 9, 6);
    center_at(gui.blush_r, cx + eye_dx + 7, eye_y + 12, 9, 6);

    center_at(gui.tail, cx + bw / 2 + 6, cy + bh / 3, 26 + pct / 10,
              22 + pct / 12);

    /* 气泡:1 → 3 个 */
    int shown = 1 + pct / 34;
    for (int i = 0; i < 3; ++i)
    {
        if (i < shown)
        {
            lv_obj_clear_flag(gui.bubbles[i], LV_OBJ_FLAG_HIDDEN);
        }
        else
        {
            lv_obj_add_flag(gui.bubbles[i], LV_OBJ_FLAG_HIDDEN);
        }
    }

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

    if (percent >= 0)
    {
        snprintf(buf, sizeof(buf), "%d%%", pct);
        lv_label_set_text(gui.pct, buf);
    }
    else
    {
        lv_label_set_text(gui.pct, "--%");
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
