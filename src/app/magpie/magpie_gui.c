#include "magpie_gui.h"

#include <stdio.h>
#include <string.h>

#define COL_BG 0x0B0F14
#define COL_PANEL 0x111820
#define COL_LINE 0x1E2A36
#define COL_TEXT 0xE8F1F5
#define COL_DIM 0x5A6A78
#define COL_ACCENT 0x00E5A0
#define COL_AMBER 0xFFB020
#define COL_RED 0xFF4D5E

typedef struct
{
    lv_obj_t *scr;
    lv_obj_t *page[4];

    lv_obj_t *status;
    lv_obj_t *ip;
    lv_obj_t *page_no;

    lv_obj_t *p0_remaining;
    lv_obj_t *p0_window;
    lv_obj_t *p0_calls;
    lv_obj_t *p0_errors;
    lv_obj_t *p0_success;
    lv_obj_t *p0_tokens;
    lv_obj_t *p0_model;

    lv_obj_t *p1_calls;
    lv_obj_t *p1_success;
    lv_obj_t *p1_errors;
    lv_obj_t *p1_ttft;
    lv_obj_t *p1_tokens;
    lv_obj_t *p1_latest;

    lv_obj_t *p2_sessions;
    lv_obj_t *p2_calls;
    lv_obj_t *p2_tokens;
    lv_obj_t *p2_cost;
    lv_obj_t *p2_top;

    lv_obj_t *p3_cache;
    lv_obj_t *p3_input;
    lv_obj_t *p3_output;
    lv_obj_t *p3_cache_read;
    lv_obj_t *p3_reasoning;
    lv_obj_t *p3_total;
} MagpieGui;

static MagpieGui gui;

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
    lv_obj_set_style_bg_color(line, lv_color_hex(COL_LINE), 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(line, 0, 0);
    lv_obj_set_style_pad_all(line, 0, 0);
}

static void set_color(lv_obj_t *obj, uint32_t color)
{
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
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

static void fmt_ms(uint32_t ms, char *out, size_t out_len)
{
    if (ms >= 1000)
    {
        snprintf(out, out_len, "%lu.%lus",
                 (unsigned long)(ms / 1000UL),
                 (unsigned long)((ms % 1000UL) / 100UL));
    }
    else
    {
        snprintf(out, out_len, "%lums", (unsigned long)ms);
    }
}

static void fmt_reset(uint32_t seconds, char *out, size_t out_len)
{
    if (seconds >= 3600)
    {
        snprintf(out, out_len, "%luh%02lum",
                 (unsigned long)(seconds / 3600),
                 (unsigned long)((seconds % 3600) / 60));
    }
    else if (seconds >= 60)
    {
        snprintf(out, out_len, "%lum", (unsigned long)(seconds / 60));
    }
    else
    {
        snprintf(out, out_len, "%lus", (unsigned long)seconds);
    }
}

void magpie_gui_init(void)
{
    memset(&gui, 0, sizeof(gui));

    gui.scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(gui.scr, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(gui.scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(gui.scr, 0, 0);
    lv_obj_clear_flag(gui.scr, LV_OBJ_FLAG_SCROLLABLE);

    for (int i = 0; i < 4; ++i)
    {
        gui.page[i] = add_page(gui.scr);
    }

    /* ---------- page 0: overview ---------- */
    add_label(gui.page[0], 12, 30, 120, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "REMAINING");
    gui.p0_remaining = add_label(gui.page[0], 10, 48, 170,
                                 &lv_font_montserrat_48, COL_TEXT,
                                 LV_TEXT_ALIGN_LEFT, "--%");
    gui.p0_window = add_label(gui.page[0], 12, 106, 216,
                              &lv_font_montserrat_14, COL_DIM,
                              LV_TEXT_ALIGN_LEFT, "QUOTA --");
    add_label(gui.page[0], 12, 126, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "CALLS");
    gui.p0_calls = add_label(gui.page[0], 12, 142, 90,
                             &lv_font_montserrat_20, COL_TEXT,
                             LV_TEXT_ALIGN_LEFT, "0");
    add_label(gui.page[0], 124, 126, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "ERRORS");
    gui.p0_errors = add_label(gui.page[0], 124, 142, 90,
                              &lv_font_montserrat_20, COL_TEXT,
                              LV_TEXT_ALIGN_LEFT, "0");
    add_label(gui.page[0], 12, 168, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "SUCCESS");
    gui.p0_success = add_label(gui.page[0], 12, 184, 90,
                               &lv_font_montserrat_20, COL_TEXT,
                               LV_TEXT_ALIGN_LEFT, "--");
    add_label(gui.page[0], 124, 168, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "TOKENS");
    gui.p0_tokens = add_label(gui.page[0], 124, 184, 100,
                              &lv_font_montserrat_20, COL_TEXT,
                              LV_TEXT_ALIGN_LEFT, "0");

    /* ---------- page 1: requests ---------- */
    add_label(gui.page[1], 12, 30, 160, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "CALLS TODAY");
    gui.p1_calls = add_label(gui.page[1], 10, 48, 190,
                             &lv_font_montserrat_48, COL_TEXT,
                             LV_TEXT_ALIGN_LEFT, "0");
    add_label(gui.page[1], 12, 112, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "SUCCESS");
    gui.p1_success = add_label(gui.page[1], 12, 128, 90,
                               &lv_font_montserrat_20, COL_TEXT,
                               LV_TEXT_ALIGN_LEFT, "--");
    add_label(gui.page[1], 124, 112, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "ERRORS");
    gui.p1_errors = add_label(gui.page[1], 124, 128, 90,
                              &lv_font_montserrat_20, COL_TEXT,
                              LV_TEXT_ALIGN_LEFT, "0");
    add_label(gui.page[1], 12, 154, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "AVG TTFT");
    gui.p1_ttft = add_label(gui.page[1], 12, 170, 90,
                            &lv_font_montserrat_20, COL_TEXT,
                            LV_TEXT_ALIGN_LEFT, "--");
    add_label(gui.page[1], 124, 154, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "TOKENS");
    gui.p1_tokens = add_label(gui.page[1], 124, 170, 100,
                              &lv_font_montserrat_20, COL_TEXT,
                              LV_TEXT_ALIGN_LEFT, "0");
    gui.p1_latest = add_label(gui.page[1], 12, 198, 216,
                              &lv_font_montserrat_14, COL_ACCENT,
                              LV_TEXT_ALIGN_LEFT, "-");

    /* ---------- page 2: sessions ---------- */
    add_label(gui.page[2], 12, 30, 160, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "SESSIONS 30D");
    gui.p2_sessions = add_label(gui.page[2], 10, 48, 190,
                                &lv_font_montserrat_48, COL_TEXT,
                                LV_TEXT_ALIGN_LEFT, "0");
    add_label(gui.page[2], 12, 112, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "CALLS 30D");
    gui.p2_calls = add_label(gui.page[2], 12, 128, 90,
                             &lv_font_montserrat_20, COL_TEXT,
                             LV_TEXT_ALIGN_LEFT, "0");
    add_label(gui.page[2], 124, 112, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "TOKENS 30D");
    gui.p2_tokens = add_label(gui.page[2], 124, 128, 100,
                              &lv_font_montserrat_20, COL_TEXT,
                              LV_TEXT_ALIGN_LEFT, "0");
    add_label(gui.page[2], 12, 154, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "EST. COST");
    gui.p2_cost = add_label(gui.page[2], 12, 170, 90,
                            &lv_font_montserrat_20, COL_TEXT,
                            LV_TEXT_ALIGN_LEFT, "$0.00");
    add_label(gui.page[2], 124, 154, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "TOP MODEL");
    gui.p2_top = add_label(gui.page[2], 124, 170, 100,
                           &lv_font_montserrat_14, COL_TEXT,
                           LV_TEXT_ALIGN_LEFT, "-");

    /* ---------- page 3: context ---------- */
    add_label(gui.page[3], 12, 30, 160, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "CACHE HIT");
    gui.p3_cache = add_label(gui.page[3], 10, 48, 190,
                             &lv_font_montserrat_48, COL_ACCENT,
                             LV_TEXT_ALIGN_LEFT, "--%");
    add_label(gui.page[3], 12, 112, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "INPUT");
    gui.p3_input = add_label(gui.page[3], 12, 128, 90,
                             &lv_font_montserrat_20, COL_TEXT,
                             LV_TEXT_ALIGN_LEFT, "0");
    add_label(gui.page[3], 124, 112, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "OUTPUT");
    gui.p3_output = add_label(gui.page[3], 124, 128, 100,
                              &lv_font_montserrat_20, COL_TEXT,
                              LV_TEXT_ALIGN_LEFT, "0");
    add_label(gui.page[3], 12, 154, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "CACHE READ");
    gui.p3_cache_read = add_label(gui.page[3], 12, 170, 90,
                                  &lv_font_montserrat_20, COL_TEXT,
                                  LV_TEXT_ALIGN_LEFT, "0");
    add_label(gui.page[3], 124, 154, 90, &lv_font_montserrat_14,
              COL_DIM, LV_TEXT_ALIGN_LEFT, "REASONING");
    gui.p3_reasoning = add_label(gui.page[3], 124, 170, 100,
                                 &lv_font_montserrat_20, COL_TEXT,
                                 LV_TEXT_ALIGN_LEFT, "0");
    gui.p3_total = add_label(gui.page[3], 12, 198, 216,
                             &lv_font_montserrat_14, COL_ACCENT,
                             LV_TEXT_ALIGN_LEFT, "TOTAL 0 TOKENS");

    /* ---------- global chrome (on top of pages) ---------- */
    add_label(gui.scr, 10, 5, 120, &lv_font_montserrat_20, COL_TEXT,
              LV_TEXT_ALIGN_LEFT, "MAGPIE");
    gui.status = add_label(gui.scr, 120, 8, 110, &lv_font_montserrat_14,
                           COL_DIM, LV_TEXT_ALIGN_RIGHT, "SYNC");
    add_separator(gui.scr, 12, 29, 216);
    add_separator(gui.scr, 12, 216, 216);
    gui.page_no = add_label(gui.scr, 10, 220, 40, &lv_font_montserrat_14,
                            COL_DIM, LV_TEXT_ALIGN_LEFT, "1/4");
    gui.ip = add_label(gui.scr, 50, 220, 180, &lv_font_montserrat_14,
                       COL_DIM, LV_TEXT_ALIGN_RIGHT, "NO WIFI");

    magpie_gui_set_page(0);
}

void magpie_gui_load(void)
{
    if (gui.scr != NULL)
    {
        lv_scr_load(gui.scr);
    }
}

void magpie_gui_del(void)
{
    if (gui.scr != NULL)
    {
        lv_obj_del(gui.scr);
    }
    memset(&gui, 0, sizeof(gui));
}

void magpie_gui_set_page(uint8_t page)
{
    if (gui.scr == NULL)
    {
        return;
    }
    if (page > 3)
    {
        page = 0;
    }
    for (int i = 0; i < 4; ++i)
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
        lv_label_set_text_fmt(gui.page_no, "%u/4", (unsigned)(page + 1));
    }
}

void magpie_gui_update(const MagpieState *state, uint32_t age_s,
                       bool wifi_ok, const char *ip)
{
    if (gui.scr == NULL || state == NULL)
    {
        return;
    }

    char buf[64];
    char buf2[64];

    if (!wifi_ok)
    {
        lv_label_set_text(gui.status, "OFFLINE");
        set_color(gui.status, COL_RED);
        lv_label_set_text(gui.ip, "NO WIFI");
    }
    else
    {
        if (!state->valid)
        {
            lv_label_set_text(gui.status, "SYNC");
            set_color(gui.status, COL_AMBER);
        }
        else if (age_s > 60)
        {
            lv_label_set_text(gui.status, "STALE");
            set_color(gui.status, COL_AMBER);
        }
        else
        {
            lv_label_set_text(gui.status, "ONLINE");
            set_color(gui.status, COL_ACCENT);
        }
        if (ip != NULL && ip[0] != '\0')
        {
            snprintf(buf, sizeof(buf), "%s:8081", ip);
            lv_label_set_text(gui.ip, buf);
        }
        else
        {
            lv_label_set_text(gui.ip, "NO IP");
        }
    }

    if (!state->valid)
    {
        lv_label_set_text(gui.p0_remaining, "--%");
        lv_label_set_text(gui.p0_window, "QUOTA --");
        lv_label_set_text(gui.p0_calls, "0");
        lv_label_set_text(gui.p0_errors, "0");
        lv_label_set_text(gui.p0_success, "--");
        lv_label_set_text(gui.p0_tokens, "0");
        lv_label_set_text(gui.p1_calls, "0");
        lv_label_set_text(gui.p1_success, "--");
        lv_label_set_text(gui.p1_errors, "0");
        lv_label_set_text(gui.p1_ttft, "--");
        lv_label_set_text(gui.p1_tokens, "0");
        lv_label_set_text(gui.p1_latest, "-");
        lv_label_set_text(gui.p2_sessions, "0");
        lv_label_set_text(gui.p2_calls, "0");
        lv_label_set_text(gui.p2_tokens, "0");
        lv_label_set_text(gui.p2_cost, "$0.00");
        lv_label_set_text(gui.p2_top, "-");
        lv_label_set_text(gui.p3_cache, "--%");
        lv_label_set_text(gui.p3_input, "0");
        lv_label_set_text(gui.p3_output, "0");
        lv_label_set_text(gui.p3_cache_read, "0");
        lv_label_set_text(gui.p3_reasoning, "0");
        lv_label_set_text(gui.p3_total, "TOTAL 0 TOKENS");
        return;
    }

    snprintf(buf, sizeof(buf), "%u%%", (unsigned)state->remaining_percent);
    lv_label_set_text(gui.p0_remaining, buf);

    if (state->limit_window_minutes >= 60)
    {
        snprintf(buf, sizeof(buf), "%luh WINDOW",
                 (unsigned long)(state->limit_window_minutes / 60));
    }
    else
    {
        snprintf(buf, sizeof(buf), "%lum WINDOW",
                 (unsigned long)state->limit_window_minutes);
    }
    if (state->quota_reset_seconds > 0)
    {
        fmt_reset(state->quota_reset_seconds, buf2, sizeof(buf2));
        size_t used = strlen(buf);
        snprintf(buf + used, sizeof(buf) - used, "  RESET %s", buf2);
    }
    lv_label_set_text(gui.p0_window, buf);

    fmt_count(state->calls_today, buf, sizeof(buf));
    lv_label_set_text(gui.p0_calls, buf);
    fmt_count(state->errors_today, buf, sizeof(buf));
    lv_label_set_text(gui.p0_errors, buf);
    fmt_percent(state->success_permille, buf, sizeof(buf));
    lv_label_set_text(gui.p0_success, buf);
    fmt_count(state->tokens_today, buf, sizeof(buf));
    lv_label_set_text(gui.p0_tokens, buf);

    fmt_count(state->calls_today, buf, sizeof(buf));
    lv_label_set_text(gui.p1_calls, buf);
    fmt_percent(state->success_permille, buf, sizeof(buf));
    lv_label_set_text(gui.p1_success, buf);
    fmt_count(state->errors_today, buf, sizeof(buf));
    lv_label_set_text(gui.p1_errors, buf);
    fmt_ms(state->average_ttft_ms, buf, sizeof(buf));
    lv_label_set_text(gui.p1_ttft, buf);
    fmt_count(state->tokens_today, buf, sizeof(buf));
    lv_label_set_text(gui.p1_tokens, buf);
    snprintf(buf, sizeof(buf), "%s  %s  ",
             state->latest_model[0] ? state->latest_model : "-",
             state->latest_failed ? "FAIL" : "OK");
    fmt_ms(state->latest_latency_ms, buf2, sizeof(buf2));
    strncat(buf, buf2, sizeof(buf) - strlen(buf) - 1);
    lv_label_set_text(gui.p1_latest, buf);

    fmt_count(state->session_count, buf, sizeof(buf));
    lv_label_set_text(gui.p2_sessions, buf);
    fmt_count(state->total_calls, buf, sizeof(buf));
    lv_label_set_text(gui.p2_calls, buf);
    fmt_count(state->total_input + state->total_output, buf, sizeof(buf));
    lv_label_set_text(gui.p2_tokens, buf);
    snprintf(buf, sizeof(buf), "$%lu.%02lu",
             (unsigned long)(state->total_cost_micros / 1000000UL),
             (unsigned long)((state->total_cost_micros / 10000UL) % 100UL));
    lv_label_set_text(gui.p2_cost, buf);
    lv_label_set_text(gui.p2_top,
                      state->top_model[0] ? state->top_model : "-");

    fmt_percent(state->cache_hit_permille, buf, sizeof(buf));
    lv_label_set_text(gui.p3_cache, buf);
    fmt_count(state->total_input, buf, sizeof(buf));
    lv_label_set_text(gui.p3_input, buf);
    fmt_count(state->total_output, buf, sizeof(buf));
    lv_label_set_text(gui.p3_output, buf);
    fmt_count(state->total_cache_read, buf, sizeof(buf));
    lv_label_set_text(gui.p3_cache_read, buf);
    fmt_count(state->total_reasoning, buf, sizeof(buf));
    lv_label_set_text(gui.p3_reasoning, buf);
    fmt_count(state->total_input + state->total_output +
                  state->total_cache_read + state->total_reasoning,
              buf, sizeof(buf));
    snprintf(buf2, sizeof(buf2), "TOTAL %s TOKENS", buf);
    lv_label_set_text(gui.p3_total, buf2);
}
