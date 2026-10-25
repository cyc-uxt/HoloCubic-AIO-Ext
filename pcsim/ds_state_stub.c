/*
 * Representative DeepSeekState used by the HoloCubic PC simulator.
 * Values mirror the numbers requested for the screenshot pass.
 */
#include "ds_state_stub.h"

#include <stdio.h>
#include <string.h>

void ds_pcsim_fill_state(DeepSeekState *state)
{
    if (state == NULL)
    {
        return;
    }

    memset(state, 0, sizeof(*state));

    state->valid = true;
    state->seq = 42U;
    state->available = true;
    snprintf(state->currency, sizeof(state->currency), "CNY");

    /* Wallet: 1178 cents = 11.78 CNY, granted 2.50, topped up 9.28 */
    state->has_balance = true;
    state->balance_cents = 1178U;
    state->granted_cents = 250U;
    state->topped_cents = 928U;

    /* Today: 3.38 CNY, 79.5M tokens, 143 calls. The four token buckets sum
     * to 79.5M so the cache page and the usage page stay consistent. */
    state->today_cost_micros = 3380000ULL;
    state->today_tokens = 79500000ULL;
    state->today_cache_read = 64350000ULL;
    state->today_input = 8600000ULL;
    state->today_output = 5750000ULL;
    state->today_reasoning = 800000ULL;
    state->today_calls = 143U;

    /* Month-to-date, loosely representative. */
    state->month_cost_micros = 24130000ULL;
    state->month_tokens = 642100000ULL;
    state->month_calls = 1187U;

    /* Cache hit 996 permille = 99.6 %. */
    state->cache_hit_permille = 996U;

    /* Peak pricing window, 46 s until the next switch. */
    state->peak = true;
    state->next_switch_s = 46U;
    snprintf(state->rate_hit, sizeof(state->rate_hit), "0.02");
    snprintf(state->rate_miss, sizeof(state->rate_miss), "1");
    snprintf(state->rate_out, sizeof(state->rate_out), "4");
    snprintf(state->model, sizeof(state->model), "deepseek-flash");

    /* Two days of history for the bar chart; the last day is today. */
    state->day_count = 2U;
    /* day_label is char[6]: keep each label within 5 UTF-8 bytes. */
    snprintf(state->day_label[0], sizeof(state->day_label[0]), "一");
    state->day_cost_micros[0] = 1390000U; /* 1.39 CNY */
    snprintf(state->day_label[1], sizeof(state->day_label[1]), "二");
    state->day_cost_micros[1] = 3380000U; /* 3.38 CNY */

    /* Fresh ledger: must stay <= 180 s so the status reads "在线". */
    state->ledger_age_s = 0U;
    state->last_update_ms = 123456U;

    /* OpenCode Go 套餐(page 4);与真实接口同形:percent + resetsAt。 */
    state->go_valid = true;
    state->go5h_percent = 8U;
    state->go5h_reset_s = 11641U; /* 约 3h14m */
    state->go_week_percent = 3U;
    state->go_week_reset_s = 128725U; /* 约 1天12h */
    state->go_month_percent = 1U;
    state->go_month_reset_s = 2671095U; /* 约 30天 */
    state->go_speed_decis = 475U;       /* 近3次输出速度平均 47.5 t/s */

    /* page 5:Go 模型用量(前两行是账本里的真实值,后三行演示占位)。 */
    state->go_model_count = 5U;
    snprintf(state->go_model_name[0], sizeof(state->go_model_name[0]),
             "deepseek-v4.1-flash");
    state->go_model_tokens[0] = 27112037ULL;
    snprintf(state->go_model_name[1], sizeof(state->go_model_name[1]),
             "glm-5.3-flash");
    state->go_model_tokens[1] = 13876841ULL;
    snprintf(state->go_model_name[2], sizeof(state->go_model_name[2]),
             "kimi-k3");
    state->go_model_tokens[2] = 1860000ULL;
    snprintf(state->go_model_name[3], sizeof(state->go_model_name[3]),
             "gpt-6-luna");
    state->go_model_tokens[3] = 640000ULL;
    snprintf(state->go_model_name[4], sizeof(state->go_model_name[4]),
             "qwen3.8-max");
    state->go_model_tokens[4] = 310000ULL;
}
