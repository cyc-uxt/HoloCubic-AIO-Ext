#include "deepseek_gui.h"

#include <stdio.h>
#include <string.h>

#define DS_COL_BG 0x070B12
#define DS_COL_LINE 0x172233
#define DS_COL_TEXT 0xE8F1F5
#define DS_COL_DIM 0x5A6A78
#define DS_COL_ACCENT 0x4EA1FF
#define DS_COL_GREEN 0x00E5A0
#define DS_COL_AMBER 0xFFB020
#define DS_COL_RED 0xFF4D5E
#define DS_COL_BAR 0x1A3550

extern const lv_font_t font_zh18;
extern const lv_font_t font_zh24;
extern const lv_font_t font_zh40;

typedef struct
{
    lv_obj_t *scr;
    lv_obj_t *title; /* 顶部标题,Go 页换成黑色 opencode */
    lv_obj_t *page[6];
    lv_obj_t *status;
    lv_obj_t *ip;
    lv_obj_t *page_no;

    lv_obj_t *p0_balance;
    lv_obj_t *p0_cur;
    lv_obj_t *p0_sub;
    lv_obj_t *p0_today;
    lv_obj_t *p0_calls;
    lv_obj_t *p0_model;

    lv_obj_t *p1_cost;
    lv_obj_t *p1_cur;
    lv_obj_t *p1_tokens;
    lv_obj_t *p1_calls;
    lv_obj_t *bars[DS_DAYS];
    lv_obj_t *track;
    lv_obj_t *ball;

    lv_obj_t *p2_hit;
    lv_obj_t *p2_bar;
    lv_obj_t *p2_cache_read;
    lv_obj_t *p2_input;
    lv_obj_t *p2_output;
    lv_obj_t *p2_reasoning;
    lv_obj_t *p2_total;

    lv_obj_t *p3_peak;
    lv_obj_t *p3_next;
    lv_obj_t *p3_rates;
    lv_obj_t *p3_output;
    lv_obj_t *p3_windows;

    lv_obj_t *p4_pct;   /* OpenCode Go 5小时窗口大数字百分比 */
    lv_obj_t *p4_bar;   /* 用量进度条 */
    lv_obj_t *p4_reset; /* 5小时窗口重置倒计时 */
    lv_obj_t *p4_speed; /* 平均传输速度 */
    lv_obj_t *p4_week;  /* 周用量 */
    lv_obj_t *p4_month; /* 月用量 */

    lv_obj_t *p5_name[DS_GO_MODELS]; /* Go 模型用量行 */
    lv_obj_t *p5_tok[DS_GO_MODELS];
} DeepSeekGui;

static DeepSeekGui gui;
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

static lv_obj_t *add_page(lv_obj_t *parent)
{
    lv_obj_t *page = lv_obj_create(parent);
    lv_obj_set_size(page, 240, 240);
    lv_obj_set_pos(page, 0, 0);
    lv_obj_set_style_bg_opa(page, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(page, 0, 0);
    lv_obj_set_style_pad_all(page, 0, 0);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    return page;
}

static void add_separator(lv_obj_t *parent, int x, int y, int w)
{
    lv_obj_t *line = lv_obj_create(parent);
    lv_obj_set_size(line, w, 1);
    lv_obj_set_pos(line, x, y);
    lv_obj_set_style_bg_color(line, lv_color_hex(DS_COL_LINE), 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(line, 0, 0);
    lv_obj_set_style_pad_all(line, 0, 0);
}

static void set_color(lv_obj_t *obj, uint32_t color)
{
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
}

static void fmt_money_cents(uint32_t cents, char *out, size_t out_len)
{
    snprintf(out, out_len, "%lu.%02lu",
             (unsigned long)(cents / 100UL),
             (unsigned long)(cents % 100UL));
}

static void fmt_cost_micros(uint64_t micros, char *out, size_t out_len)
{
    snprintf(out, out_len, "%llu.%02llu",
             (unsigned long long)(micros / 1000000ULL),
             (unsigned long long)((micros % 1000000ULL) / 10000ULL));
}

static void fmt_count(uint64_t value, char *out, size_t out_len)
{
    if (value >= 1000000000ULL)
    {
        snprintf(out, out_len, "%llu.%lluB",
                 (unsigned long long)(value / 1000000000ULL),
                 (unsigned long long)((value % 1000000000ULL) / 100000000ULL));
    }
    else if (value >= 1000000ULL)
    {
        snprintf(out, out_len, "%llu.%lluM",
                 (unsigned long long)(value / 1000000ULL),
                 (unsigned long long)((value % 1000000ULL) / 100000ULL));
    }
    else if (value >= 1000ULL)
    {
        snprintf(out, out_len, "%llu.%lluK",
                 (unsigned long long)(value / 1000ULL),
                 (unsigned long long)((value % 1000ULL) / 100ULL));
    }
    else
    {
        snprintf(out, out_len, "%llu", (unsigned long long)value);
    }
}

static void fmt_percent(uint16_t permille, char *out, size_t out_len)
{
    snprintf(out, out_len, "%u.%u%%",
             (unsigned)(permille / 10U), (unsigned)(permille % 10U));
}

static void fmt_duration(uint32_t seconds, char *out, size_t out_len)
{
    if (seconds >= 3600)
    {
        snprintf(out, out_len, "%luh%02lum",
                 (unsigned long)(seconds / 3600UL),
                 (unsigned long)((seconds % 3600UL) / 60UL));
    }
    else
    {
        snprintf(out, out_len, "%lum%02lus",
                 (unsigned long)(seconds / 60UL),
                 (unsigned long)(seconds % 60UL));
    }
}

void deepseek_gui_init(void)
{
    memset(&gui, 0, sizeof(gui));

    gui.scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(gui.scr, lv_color_hex(DS_COL_BG), 0);
    lv_obj_set_style_bg_opa(gui.scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(gui.scr, 0, 0);
    lv_obj_clear_flag(gui.scr, LV_OBJ_FLAG_SCROLLABLE);

    for (int i = 0; i < 6; ++i)
    {
        gui.page[i] = add_page(gui.scr);
    }

    /* ---------- page 0: 余额 ---------- */
    add_label(gui.page[0], 12, 32, 100, &font_zh18,
              DS_COL_DIM, LV_TEXT_ALIGN_LEFT, "余额");
    gui.p0_balance = add_label(gui.page[0], 10, 54, 160,
                               &lv_font_montserrat_48, DS_COL_TEXT,
                               LV_TEXT_ALIGN_LEFT, "--");
    gui.p0_cur = add_label(gui.page[0], 170, 54, 60,
                           &lv_font_montserrat_20, DS_COL_ACCENT,
                           LV_TEXT_ALIGN_RIGHT, "CNY");
    gui.p0_sub = add_label(gui.page[0], 12, 112, 216, &font_zh18,
                           DS_COL_DIM, LV_TEXT_ALIGN_LEFT,
                           "赠送 --  充值 --");
    add_label(gui.page[0], 12, 132, 90, &font_zh18,
              DS_COL_DIM, LV_TEXT_ALIGN_LEFT, "今日");
    gui.p0_today = add_label(gui.page[0], 12, 152, 100,
                             &lv_font_montserrat_20, DS_COL_TEXT,
                             LV_TEXT_ALIGN_LEFT, "--");
    add_label(gui.page[0], 124, 132, 90, &font_zh18,
              DS_COL_DIM, LV_TEXT_ALIGN_LEFT, "请求");
    gui.p0_calls = add_label(gui.page[0], 124, 152, 100,
                             &lv_font_montserrat_20, DS_COL_TEXT,
                             LV_TEXT_ALIGN_LEFT, "0");
    gui.p0_model = add_label(gui.page[0], 12, 180, 216,
                             &lv_font_montserrat_14, DS_COL_ACCENT,
                             LV_TEXT_ALIGN_LEFT, "-");

    /* ---------- page 1: 今日消费 ---------- */
    add_label(gui.page[1], 12, 32, 140, &font_zh18,
              DS_COL_DIM, LV_TEXT_ALIGN_LEFT, "今日消费");
    gui.p1_cost = add_label(gui.page[1], 10, 54, 160,
                            &lv_font_montserrat_48, DS_COL_TEXT,
                            LV_TEXT_ALIGN_LEFT, "--");
    gui.p1_cur = add_label(gui.page[1], 170, 54, 60,
                           &lv_font_montserrat_20, DS_COL_ACCENT,
                           LV_TEXT_ALIGN_RIGHT, "CNY");
    add_label(gui.page[1], 12, 112, 90, &font_zh18,
              DS_COL_DIM, LV_TEXT_ALIGN_LEFT, "用量");
    gui.p1_tokens = add_label(gui.page[1], 12, 132, 90,
                              &lv_font_montserrat_20, DS_COL_TEXT,
                              LV_TEXT_ALIGN_LEFT, "0");
    add_label(gui.page[1], 124, 112, 90, &font_zh18,
              DS_COL_DIM, LV_TEXT_ALIGN_LEFT, "请求");
    gui.p1_calls = add_label(gui.page[1], 124, 132, 100,
                             &lv_font_montserrat_20, DS_COL_TEXT,
                             LV_TEXT_ALIGN_LEFT, "0");
    add_label(gui.page[1], 12, 158, 100, &font_zh18,
              DS_COL_DIM, LV_TEXT_ALIGN_LEFT, "近七天");

    for (int i = 0; i < DS_DAYS; ++i)
    {
        lv_obj_t *bar = lv_obj_create(gui.page[1]);
        lv_obj_set_size(bar, 24, 3);
        lv_obj_set_pos(bar, 12 + i * 30, 211);
        lv_obj_set_style_bg_color(bar, lv_color_hex(DS_COL_BAR), 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(bar, 0, 0);
        lv_obj_set_style_radius(bar, 2, 0);
        lv_obj_set_style_pad_all(bar, 0, 0);
        gui.bars[i] = bar;
    }

    /* ---------- page 2: 缓存命中 ---------- */
    add_label(gui.page[2], 12, 32, 140, &font_zh18,
              DS_COL_DIM, LV_TEXT_ALIGN_LEFT, "缓存命中");
    gui.p2_hit = add_label(gui.page[2], 10, 54, 190,
                           &lv_font_montserrat_48, DS_COL_GREEN,
                           LV_TEXT_ALIGN_LEFT, "--%");
    gui.p2_bar = lv_obj_create(gui.page[2]);
    lv_obj_set_size(gui.p2_bar, 216, 8);
    lv_obj_set_pos(gui.p2_bar, 12, 112);
    lv_obj_set_style_bg_color(gui.p2_bar, lv_color_hex(DS_COL_BAR), 0);
    lv_obj_set_style_bg_opa(gui.p2_bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(gui.p2_bar, 0, 0);
    lv_obj_set_style_radius(gui.p2_bar, 4, 0);
    lv_obj_set_style_pad_all(gui.p2_bar, 0, 0);

    gui.p2_cache_read = add_label(gui.page[2], 8, 124, 128, &font_zh18,
                                  DS_COL_TEXT, LV_TEXT_ALIGN_LEFT, "缓存读取--");
    gui.p2_input = add_label(gui.page[2], 140, 124, 92, &font_zh18,
                             DS_COL_TEXT, LV_TEXT_ALIGN_LEFT, "输入--");
    gui.p2_output = add_label(gui.page[2], 8, 152, 128, &font_zh18,
                              DS_COL_TEXT, LV_TEXT_ALIGN_LEFT, "输出--");
    gui.p2_reasoning = add_label(gui.page[2], 140, 152, 92, &font_zh18,
                                 DS_COL_TEXT, LV_TEXT_ALIGN_LEFT, "推理--");
    gui.p2_total = add_label(gui.page[2], 8, 180, 216, &font_zh18,
                             DS_COL_DIM, LV_TEXT_ALIGN_LEFT, "总计--");

    /* ---------- page 3: 计费时段 ---------- */
    add_label(gui.page[3], 12, 32, 140, &font_zh18,
              DS_COL_DIM, LV_TEXT_ALIGN_LEFT, "计费时段");
    gui.p3_peak = add_label(gui.page[3], 10, 56, 220,
                            &font_zh40, DS_COL_GREEN,
                            LV_TEXT_ALIGN_LEFT, "空闲");
    gui.p3_next = add_label(gui.page[3], 12, 96, 216, &font_zh18,
                            DS_COL_TEXT, LV_TEXT_ALIGN_LEFT,
                            "下次切换 --");
    gui.p3_rates = add_label(gui.page[3], 12, 124, 216, &font_zh18,
                             DS_COL_TEXT, LV_TEXT_ALIGN_LEFT,
                             "命中 -  未命中 -");
    gui.p3_output = add_label(gui.page[3], 12, 150, 216, &font_zh18,
                              DS_COL_TEXT, LV_TEXT_ALIGN_LEFT,
                              "输出 - 元/百万");
    gui.p3_windows = add_label(gui.page[3], 12, 178, 216, &font_zh18,
                               DS_COL_DIM, LV_TEXT_ALIGN_LEFT,
                               "周一至周五 09-12 14-18");

    /* ---------- page 4: OpenCode Go 套餐 ---------- */
    add_label(gui.page[4], 12, 32, 180, &font_zh18,
              DS_COL_DIM, LV_TEXT_ALIGN_LEFT, "Go 套餐 5小时");
    gui.p4_pct = add_label(gui.page[4], 10, 50, 190,
                           &lv_font_montserrat_48, DS_COL_GREEN,
                           LV_TEXT_ALIGN_LEFT, "--%");
    gui.p4_bar = lv_obj_create(gui.page[4]);
    lv_obj_set_size(gui.p4_bar, 216, 8);
    lv_obj_set_pos(gui.p4_bar, 12, 108);
    lv_obj_set_style_bg_color(gui.p4_bar, lv_color_hex(DS_COL_BAR), 0);
    lv_obj_set_style_bg_opa(gui.p4_bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(gui.p4_bar, 0, 0);
    lv_obj_set_style_radius(gui.p4_bar, 4, 0);
    lv_obj_set_style_pad_all(gui.p4_bar, 0, 0);
    gui.p4_reset = add_label(gui.page[4], 12, 122, 216, &font_zh18,
                             DS_COL_TEXT, LV_TEXT_ALIGN_LEFT,
                             "重置 --");
    gui.p4_speed = add_label(gui.page[4], 12, 146, 216, &font_zh18,
                             DS_COL_TEXT, LV_TEXT_ALIGN_LEFT,
                             "平均速度 --");
    gui.p4_week = add_label(gui.page[4], 12, 170, 216, &font_zh18,
                            DS_COL_TEXT, LV_TEXT_ALIGN_LEFT,
                            "周用量 --%");
    gui.p4_month = add_label(gui.page[4], 12, 190, 216, &font_zh18,
                             DS_COL_TEXT, LV_TEXT_ALIGN_LEFT,
                             "月用量 --%");

    /* ---------- page 5: Go 模型用量 ---------- */
    add_label(gui.page[5], 12, 32, 180, &font_zh18,
              DS_COL_DIM, LV_TEXT_ALIGN_LEFT, "Go 模型用量");
    for (int i = 0; i < DS_GO_MODELS; ++i)
    {
        gui.p5_name[i] = add_label(gui.page[5], 12, 54 + i * 26, 140,
                                   &lv_font_montserrat_14, DS_COL_TEXT,
                                   LV_TEXT_ALIGN_LEFT, "--");
        gui.p5_tok[i] = add_label(gui.page[5], 152, 54 + i * 26, 80,
                                  &lv_font_montserrat_14, DS_COL_DIM,
                                  LV_TEXT_ALIGN_RIGHT, "--");
    }

    /* ---------- global chrome ---------- */
    gui.title = add_label(gui.scr, 10, 3, 134, &lv_font_montserrat_24, DS_COL_ACCENT,
                          LV_TEXT_ALIGN_LEFT, "deepseek");
    gui.status = add_label(gui.scr, 130, 3, 100, &font_zh24,
                           DS_COL_DIM, LV_TEXT_ALIGN_RIGHT, "无数据");
    add_separator(gui.scr, 12, 31, 216);
    add_separator(gui.scr, 12, 216, 216);
    gui.page_no = add_label(gui.scr, 10, 220, 40, &lv_font_montserrat_14,
                            DS_COL_DIM, LV_TEXT_ALIGN_LEFT, "1/6");
    gui.ip = add_label(gui.scr, 50, 220, 180, &lv_font_montserrat_14,
                       DS_COL_DIM, LV_TEXT_ALIGN_RIGHT, "NO WIFI");

    /* 手势指示条：底部横条 + 小球 */
    gui.track = lv_obj_create(gui.scr);
    lv_obj_set_size(gui.track, 120, 4);
    lv_obj_set_pos(gui.track, 60, 204);
    lv_obj_set_style_bg_color(gui.track, lv_color_hex(DS_COL_LINE), 0);
    lv_obj_set_style_bg_opa(gui.track, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(gui.track, 0, 0);
    lv_obj_set_style_radius(gui.track, 2, 0);
    lv_obj_set_style_pad_all(gui.track, 0, 0);

    gui.ball = lv_obj_create(gui.scr);
    lv_obj_set_size(gui.ball, 10, 10);
    lv_obj_set_pos(gui.ball, 115, 201);
    lv_obj_set_style_bg_color(gui.ball, lv_color_hex(DS_COL_ACCENT), 0);
    lv_obj_set_style_bg_opa(gui.ball, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(gui.ball, 0, 0);
    lv_obj_set_style_radius(gui.ball, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_all(gui.ball, 0, 0);
    lv_obj_add_flag(gui.track, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(gui.ball, LV_OBJ_FLAG_HIDDEN);

    deepseek_gui_set_page(0);
}

void deepseek_gui_load(void)
{
    if (gui.scr != NULL)
    {
        prev_scr = lv_scr_act();
        lv_scr_load(gui.scr);
    }
}

void deepseek_gui_del(void)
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

void deepseek_gui_set_page(uint8_t page)
{
    if (gui.scr == NULL)
    {
        return;
    }
    if (page > 5)
    {
        page = 0;
    }
    for (int i = 0; i < 6; ++i)
    {
        if (i == page)
        {
            lv_obj_clear_flag(gui.page[i], LV_OBJ_FLAG_HIDDEN);
        }
        else
        {
            lv_obj_add_flag(gui.page[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (gui.page_no != NULL)
    {
        lv_label_set_text_fmt(gui.page_no, "%u/6", (unsigned)(page + 1));
    }

    /* 标题随页面切换:Go 页显示 opencode,样式与其他页一致、颜色黑色。 */
    if (gui.title != NULL)
    {
        if (page >= 4) /* Go 两页(套餐/模型用量)都显示 opencode */
        {
            lv_label_set_text(gui.title, "opencode");
            /* 取黑与可读之间的折中:近黑但抬一档亮度,深底上能看清轮廓。 */
            set_color(gui.title, 0x39424D);
        }
        else
        {
            lv_label_set_text(gui.title, "deepseek");
            set_color(gui.title, DS_COL_ACCENT);
        }
    }
}

void deepseek_gui_update(const DeepSeekState *state, bool wifi_ok,
                         const char *ip)
{
    if (gui.scr == NULL || state == NULL)
    {
        return;
    }

    char buf[64];
    char buf2[64];

    if (!wifi_ok)
    {
        lv_label_set_text(gui.status, "离线");
        set_color(gui.status, DS_COL_RED);
        lv_label_set_text(gui.ip, "NO WIFI");
    }
    else if (!state->valid)
    {
        lv_label_set_text(gui.status, "无数据");
        set_color(gui.status, DS_COL_AMBER);
        if (ip != NULL && ip[0] != '\0')
        {
            snprintf(buf, sizeof(buf), "%s:8082", ip);
            lv_label_set_text(gui.ip, buf);
        }
    }
    else if (state->ledger_age_s > 180)
    {
        lv_label_set_text(gui.status, "陈旧");
        set_color(gui.status, DS_COL_AMBER);
    }
    else
    {
        lv_label_set_text(gui.status, "在线");
        set_color(gui.status, DS_COL_GREEN);
        if (ip != NULL && ip[0] != '\0')
        {
            snprintf(buf, sizeof(buf), "%s:8082", ip);
            lv_label_set_text(gui.ip, buf);
        }
    }

    if (!state->valid)
    {
        lv_label_set_text(gui.p0_balance, "--");
        lv_label_set_text(gui.p0_sub, "等待 DSH 用量数据");
        lv_label_set_text(gui.p0_today, "--");
        lv_label_set_text(gui.p0_calls, "0");
        lv_label_set_text(gui.p0_model, "-");
        lv_label_set_text(gui.p1_cost, "--");
        lv_label_set_text(gui.p1_tokens, "0");
        lv_label_set_text(gui.p1_calls, "0");
        lv_label_set_text(gui.p2_hit, "--%");
        lv_label_set_text(gui.p2_cache_read, "缓存读取--");
        lv_label_set_text(gui.p2_input, "输入--");
        lv_label_set_text(gui.p2_output, "输出--");
        lv_label_set_text(gui.p2_reasoning, "推理--");
        lv_label_set_text(gui.p2_total, "总计--");
        lv_obj_set_width(gui.p2_bar, 4);
        lv_obj_set_style_bg_color(gui.p2_bar, lv_color_hex(DS_COL_BAR), 0);
        lv_label_set_text(gui.p3_peak, "空闲");
        set_color(gui.p3_peak, DS_COL_GREEN);
        lv_label_set_text(gui.p3_next, "下次切换 --");
        lv_label_set_text(gui.p3_rates, "命中 -  未命中 -");
        lv_label_set_text(gui.p3_output, "输出 - 元/百万");
        for (int i = 0; i < DS_GO_MODELS; ++i)
        {
            lv_label_set_text(gui.p5_name[i], "--");
            lv_label_set_text(gui.p5_tok[i], "--");
        }
        for (int i = 0; i < DS_DAYS; ++i)
        {
            lv_obj_set_height(gui.bars[i], 3);
            lv_obj_set_y(gui.bars[i], 197);
            lv_obj_set_style_bg_color(gui.bars[i], lv_color_hex(DS_COL_BAR), 0);
        }
        return;
    }

    if (state->has_balance)
    {
        char granted[24];
        char topped[24];
        lv_label_set_text(gui.p0_cur, state->currency);
        lv_label_set_text(gui.p1_cur, state->currency);
        fmt_money_cents(state->balance_cents, buf, sizeof(buf));
        lv_label_set_text(gui.p0_balance, buf);
        fmt_money_cents(state->granted_cents, granted, sizeof(granted));
        fmt_money_cents(state->topped_cents, topped, sizeof(topped));
        snprintf(buf, sizeof(buf), "赠送 %s  充值 %s", granted, topped);
        lv_label_set_text(gui.p0_sub, buf);
    }
    else
    {
        lv_label_set_text(gui.p0_balance, "--");
        lv_label_set_text(gui.p0_sub, "余额未记录");
    }

    fmt_cost_micros(state->today_cost_micros, buf, sizeof(buf));
    lv_label_set_text(gui.p0_today, buf);
    snprintf(buf2, sizeof(buf2), "%lu", (unsigned long)state->today_calls);
    lv_label_set_text(gui.p0_calls, buf2);
    lv_label_set_text(gui.p0_model,
                      state->model[0] ? state->model : "deepseek");
    lv_label_set_text(gui.p1_cost, buf);

    fmt_count(state->today_tokens, buf, sizeof(buf));
    lv_label_set_text(gui.p1_tokens, buf);
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)state->today_calls);
    lv_label_set_text(gui.p1_calls, buf);

    /* 近七天柱状图 */
    uint64_t max_cost = 1;
    for (int i = 0; i < state->day_count && i < DS_DAYS; ++i)
    {
        if (state->day_cost_micros[i] > max_cost)
        {
            max_cost = state->day_cost_micros[i];
        }
    }
    for (int i = 0; i < DS_DAYS; ++i)
    {
        uint32_t h = 3;
        if (i < state->day_count && state->day_cost_micros[i] > 0)
        {
            h = 3 + (uint32_t)((uint64_t)state->day_cost_micros[i] * 17ULL / max_cost);
        }
        lv_obj_set_height(gui.bars[i], h);
        lv_obj_set_y(gui.bars[i], 200 - h);
        uint32_t color = (i + 1 == state->day_count) ? DS_COL_ACCENT : DS_COL_BAR;
        lv_obj_set_style_bg_color(gui.bars[i], lv_color_hex(color), 0);
    }

    fmt_percent(state->cache_hit_permille, buf, sizeof(buf));
    lv_label_set_text(gui.p2_hit, buf);
    uint32_t bar_w = (uint32_t)((uint32_t)state->cache_hit_permille * 216U / 1000U);
    if (bar_w < 4)
    {
        bar_w = 4;
    }
    lv_obj_set_width(gui.p2_bar, bar_w);
    lv_obj_set_style_bg_color(gui.p2_bar, lv_color_hex(DS_COL_GREEN), 0);

    fmt_count(state->today_cache_read, buf, sizeof(buf));
    snprintf(buf2, sizeof(buf2), "缓存读取%s", buf);
    lv_label_set_text(gui.p2_cache_read, buf2);
    fmt_count(state->today_input, buf, sizeof(buf));
    snprintf(buf2, sizeof(buf2), "输入%s", buf);
    lv_label_set_text(gui.p2_input, buf2);
    fmt_count(state->today_output, buf, sizeof(buf));
    snprintf(buf2, sizeof(buf2), "输出%s", buf);
    lv_label_set_text(gui.p2_output, buf2);
    fmt_count(state->today_reasoning, buf, sizeof(buf));
    snprintf(buf2, sizeof(buf2), "推理%s", buf);
    lv_label_set_text(gui.p2_reasoning, buf2);
    uint64_t total_tokens = state->today_cache_read + state->today_input +
                            state->today_output + state->today_reasoning;
    fmt_count(total_tokens, buf, sizeof(buf));
    snprintf(buf2, sizeof(buf2), "总计%s", buf);
    lv_label_set_text(gui.p2_total, buf2);

    /* ---------- page 4: OpenCode Go 套餐 ---------- */
    if (!state->valid || !state->go_valid)
    {
        lv_label_set_text(gui.p4_pct, "--%");
        set_color(gui.p4_pct, DS_COL_DIM);
        lv_obj_set_width(gui.p4_bar, 4);
        lv_obj_set_style_bg_color(gui.p4_bar, lv_color_hex(DS_COL_BAR), 0);
        lv_label_set_text(gui.p4_reset,
                          !state->valid ? "等待数据" : "等待 Go 额度数据");
        lv_label_set_text(gui.p4_speed, "平均速度 --");
        lv_label_set_text(gui.p4_week, "周用量 --%");
        lv_label_set_text(gui.p4_month, "月用量 --%");
    }
    else
    {
        uint32_t color = DS_COL_GREEN;
        if (state->go5h_percent >= 80)
        {
            color = DS_COL_RED;
        }
        else if (state->go5h_percent >= 50)
        {
            color = DS_COL_AMBER;
        }
        set_color(gui.p4_pct, color);
        snprintf(buf, sizeof(buf), "%u%%", (unsigned)state->go5h_percent);
        lv_label_set_text(gui.p4_pct, buf);
        uint32_t bar_w = (uint32_t)state->go5h_percent * 216U / 100U;
        if (bar_w < 4)
        {
            bar_w = 4;
        }
        lv_obj_set_width(gui.p4_bar, bar_w);
        lv_obj_set_style_bg_color(gui.p4_bar, lv_color_hex(color), 0);

        fmt_duration(state->go5h_reset_s, buf, sizeof(buf));
        snprintf(buf2, sizeof(buf2), "重置 %s", buf);
        lv_label_set_text(gui.p4_reset, buf2);

        if (state->go_speed_decis != 0)
        {
            snprintf(buf2, sizeof(buf2), "平均速度 %lu.%lu t/s",
                     (unsigned long)(state->go_speed_decis / 10U),
                     (unsigned long)(state->go_speed_decis % 10U));
            lv_label_set_text(gui.p4_speed, buf2);
        }
        else
        {
            lv_label_set_text(gui.p4_speed, "平均速度 --");
        }

        snprintf(buf2, sizeof(buf2), "周用量 %u%%",
                 (unsigned)state->go_week_percent);
        lv_label_set_text(gui.p4_week, buf2);
        snprintf(buf2, sizeof(buf2), "月用量 %u%%",
                 (unsigned)state->go_month_percent);
        lv_label_set_text(gui.p4_month, buf2);
    }

    /* ---------- page 5: Go 模型用量 ---------- */
    if (state->go_model_count == 0)
    {
        for (int i = 0; i < DS_GO_MODELS; ++i)
        {
            lv_label_set_text(gui.p5_name[i], "--");
            lv_label_set_text(gui.p5_tok[i], "--");
        }
    }
    else
    {
        for (int i = 0; i < DS_GO_MODELS; ++i)
        {
            if (i < state->go_model_count)
            {
                lv_label_set_text(gui.p5_name[i], state->go_model_name[i]);
                fmt_count(state->go_model_tokens[i], buf, sizeof(buf));
                lv_label_set_text(gui.p5_tok[i], buf);
            }
            else
            {
                lv_label_set_text(gui.p5_name[i], "");
                lv_label_set_text(gui.p5_tok[i], "");
            }
        }
    }

    if (state->peak)
    {
        lv_label_set_text(gui.p3_peak, "高峰");
        set_color(gui.p3_peak, DS_COL_AMBER);
    }
    else
    {
        lv_label_set_text(gui.p3_peak, "空闲");
        set_color(gui.p3_peak, DS_COL_GREEN);
    }
    fmt_duration(state->next_switch_s, buf, sizeof(buf));
    snprintf(buf2, sizeof(buf2), "下次切换 %s", buf);
    lv_label_set_text(gui.p3_next, buf2);
    snprintf(buf2, sizeof(buf2), "命中 %s  未命中 %s",
             state->rate_hit, state->rate_miss);
    lv_label_set_text(gui.p3_rates, buf2);
    snprintf(buf2, sizeof(buf2), "输出 %s 元/百万", state->rate_out);
    lv_label_set_text(gui.p3_output, buf2);
}



void deepseek_gui_hud_show(void)
{
    if (gui.track != NULL)
    {
        lv_obj_clear_flag(gui.track, LV_OBJ_FLAG_HIDDEN);
    }
    if (gui.ball != NULL)
    {
        lv_obj_clear_flag(gui.ball, LV_OBJ_FLAG_HIDDEN);
    }
}

void deepseek_gui_hud_hide(void)
{
    if (gui.track != NULL)
    {
        lv_obj_add_flag(gui.track, LV_OBJ_FLAG_HIDDEN);
    }
    if (gui.ball != NULL)
    {
        lv_obj_add_flag(gui.ball, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ball_reset(void)
{
    if (gui.ball == NULL)
    {
        return;
    }
    lv_obj_set_size(gui.ball, 10, 10);
    lv_obj_set_pos(gui.ball, 115, 201);
}

void deepseek_gui_ball(int direction)
{
    if (gui.ball == NULL)
    {
        return;
    }
    deepseek_gui_hud_show();
    lv_anim_del(gui.ball, NULL);
    ball_reset();
    if (direction == 0)
    {
        return;
    }

    lv_coord_t target = (direction < 0) ? 60 : 170;
    static lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, gui.ball);
    lv_anim_set_exec_cb(&anim, (lv_anim_exec_xcb_t)lv_obj_set_x);
    lv_anim_set_values(&anim, 115, target);
    lv_anim_set_time(&anim, 300);
    lv_anim_set_playback_time(&anim, 300);
    lv_anim_set_playback_delay(&anim, 100);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    lv_anim_start(&anim);
}

static void ball_scale_exec_cb(void *var, int32_t value)
{
    lv_obj_t *ball = (lv_obj_t *)var;
    if (value < 4)
    {
        value = 4;
    }
    lv_obj_set_size(ball, value, value);
    lv_obj_set_pos(ball, 120 - value / 2, 206 - value / 2);
}

/* 前后倾斜用小球放大/缩小表示，隐藏横条，避免和左右翻页混淆。 */
void deepseek_gui_ball_scale(int direction)
{
    if (gui.ball == NULL)
    {
        return;
    }
    lv_anim_del(gui.ball, NULL);
    if (gui.track != NULL)
    {
        lv_obj_add_flag(gui.track, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_clear_flag(gui.ball, LV_OBJ_FLAG_HIDDEN);
    ball_reset();

    int32_t target = (direction > 0) ? 20 : 6;
    static lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, gui.ball);
    lv_anim_set_exec_cb(&anim, ball_scale_exec_cb);
    lv_anim_set_values(&anim, 10, target);
    lv_anim_set_time(&anim, 300);
    lv_anim_set_playback_time(&anim, 300);
    lv_anim_set_playback_delay(&anim, 100);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    lv_anim_start(&anim);
}
