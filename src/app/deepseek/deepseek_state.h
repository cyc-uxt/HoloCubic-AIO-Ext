#ifndef DEEPSEEK_STATE_H
#define DEEPSEEK_STATE_H

#include <stdbool.h>
#include <stdint.h>

#define DS_MODEL_LEN 28
#define DS_CUR_LEN 8
#define DS_DAYS 7
#define DS_GO_MODELS 5
#define DS_GO_MODEL_NAME 24

typedef struct
{
    bool valid;
    uint32_t seq;
    char currency[DS_CUR_LEN];
    bool available;

    bool has_balance;
    uint32_t balance_cents;
    uint32_t granted_cents;
    uint32_t topped_cents;

    uint64_t today_cost_micros;
    uint64_t today_tokens;
    uint64_t today_cache_read;
    uint64_t today_input;
    uint64_t today_output;
    uint64_t today_reasoning;
    uint32_t today_calls;

    uint64_t month_cost_micros;
    uint64_t month_tokens;
    uint32_t month_calls;

    uint16_t cache_hit_permille;
    bool peak;
    uint32_t next_switch_s;
    char rate_hit[8];
    char rate_miss[8];
    char rate_out[8];
    char model[DS_MODEL_LEN];

    uint8_t day_count;
    char day_label[DS_DAYS][6];
    uint32_t day_cost_micros[DS_DAYS];

    uint32_t ledger_age_s;
    uint32_t last_update_ms;

    /* OpenCode Go 订阅额度(page 4,数据来自本地桥/官方 usage 端点)。 */
    bool go_valid;
    uint8_t go5h_percent;     /* 0-100,滚动 5 小时窗口用量 */
    uint32_t go5h_reset_s;    /* 距重置秒数 */
    uint8_t go_week_percent;  /* 0-100,本周用量 */
    uint32_t go_week_reset_s;
    uint8_t go_month_percent; /* 0-100,本月用量 */
    uint32_t go_month_reset_s;
    uint32_t go_speed_decis;  /* 平均传输速度,tokens/s × 10 */

    /* page 5:Go 套餐模型用量,按用量降序最多 5 个。 */
    uint8_t go_model_count;   /* 0 表示无数据 */
    char go_model_name[DS_GO_MODELS][DS_GO_MODEL_NAME];
    uint64_t go_model_tokens[DS_GO_MODELS];
} DeepSeekState;

#endif
