#ifndef MAGPIE_STATE_H
#define MAGPIE_STATE_H

#include <stdbool.h>
#include <stdint.h>

#define MAGPIE_MODEL_LEN 32

/*
 * Compact snapshot pushed by the macOS companion.
 * Field names follow the BLE v4 protocol (docs/BLE_PROTOCOL.md) so the
 * same JSON can be sent over HTTP without changing the data source.
 */
typedef struct
{
    bool valid;                 // at least one good snapshot received
    uint32_t seq;               // companion sequence number
    uint64_t unix_time;         // companion unix time
    int32_t utc_offset_minutes; // e.g. 480 for UTC+8

    uint8_t remaining_percent;     // r
    uint32_t limit_window_minutes; // u
    uint32_t quota_reset_seconds;  // q
    uint64_t tokens_today;         // d
    uint64_t tokens_7d;            // w
    uint32_t calls_today;          // f
    uint32_t errors_today;         // z
    uint16_t success_permille;     // y
    uint32_t average_ttft_ms;      // l

    char latest_model[MAGPIE_MODEL_LEN]; // m
    int32_t latest_status;               // h
    uint32_t latest_latency_ms;          // n
    bool latest_failed;                  // b

    uint32_t session_count;       // x[0]
    uint32_t total_calls;         // x[1]
    uint64_t total_input;         // x[2]
    uint64_t total_output;        // x[3]
    uint64_t total_cache_read;    // x[4]
    uint64_t total_reasoning;     // x[5]
    uint32_t total_cost_micros;   // x[6]
    uint16_t cache_hit_permille;  // x[7]
    char top_model[MAGPIE_MODEL_LEN]; // x[8]
    uint32_t top_model_calls;         // x[9]

    uint32_t last_update_ms; // device millis() when parsed
} MagpieState;

#endif
