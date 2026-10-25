#include "deepseek.h"

#include <ArduinoJson.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <string.h>

#include "common.h"
#include "deepseek_gui.h"
#include "deepseek_state.h"
#include "sys/app_controller.h"

#define DEEPSEEK_APP_NAME "DeepSeek"
#define DEEPSEEK_HTTP_PORT 8082
#define DEEPSEEK_IDLE_DIM_MS 30000UL
#define DEEPSEEK_UI_REFRESH_MS 1000UL
#define DEEPSEEK_WIFI_RETRY_MS 15000UL
#define DEEPSEEK_WIFI_ALIVE_MS 20000UL
#define DEEPSEEK_GESTURE_REARM_MS 300UL
#define DEEPSEEK_GESTURE_COOLDOWN_MS 700UL

struct DeepSeekRunData
{
    DeepSeekState state;
    bool server_started;
    bool dimmed;
    bool screen_loaded;
    uint8_t page;
    uint8_t backlight;
    uint32_t last_ui_ms;
    uint32_t last_user_ms;
    uint32_t last_wifi_retry_ms;
    uint32_t last_wifi_alive_ms;
    uint32_t last_dir_ms;
    uint32_t last_action_ms;
    bool armed;
    bool hud_visible;
    uint32_t hud_until_ms;
};

static DeepSeekRunData *run_data = NULL;
static WebServer deepseek_server(DEEPSEEK_HTTP_PORT);
static bool routes_registered = false;

static void copy_str(char *dst, size_t dst_size, const char *src)
{
    if (src == NULL)
    {
        src = "-";
    }
    strncpy(dst, src, dst_size - 1);
    dst[dst_size - 1] = '\0';
}

static void state_reset(DeepSeekState *state)
{
    memset(state, 0, sizeof(*state));
    copy_str(state->currency, sizeof(state->currency), "CNY");
    copy_str(state->model, sizeof(state->model), "deepseek");
    copy_str(state->rate_hit, sizeof(state->rate_hit), "-");
    copy_str(state->rate_miss, sizeof(state->rate_miss), "-");
    copy_str(state->rate_out, sizeof(state->rate_out), "-");
}

static bool wifi_ok(void)
{
    if (WiFi.status() == WL_CONNECTED)
    {
        return true;
    }
    return (WiFi.getMode() & WIFI_MODE_AP) != 0;
}

static String wifi_ip(void)
{
    if (WiFi.status() == WL_CONNECTED)
    {
        return WiFi.localIP().toString();
    }
    if ((WiFi.getMode() & WIFI_MODE_AP) != 0)
    {
        return WiFi.softAPIP().toString();
    }
    return String();
}

static void send_plain(int code, const char *text)
{
    deepseek_server.send(code, "text/plain", text);
}

static void handle_status(void)
{
    if (run_data == NULL)
    {
        send_plain(503, "not ready");
        return;
    }

    String body = deepseek_server.arg("plain");
    if (body.length() == 0 || body.length() > 4096)
    {
        send_plain(400, "bad length");
        return;
    }

    StaticJsonDocument<2048> doc;
    DeserializationError error = deserializeJson(doc, body);
    if (error || (doc["v"] | 0) != 1)
    {
        send_plain(400, "bad json");
        return;
    }

    DeepSeekState state = run_data->state;
    state.seq = doc["s"] | 0UL;
    copy_str(state.currency, sizeof(state.currency), doc["cur"] | "CNY");
    state.available = (doc["avail"] | 0) == 1;

    if (doc.containsKey("bal_cents"))
    {
        state.has_balance = true;
        state.balance_cents = doc["bal_cents"] | 0UL;
        state.granted_cents = doc["granted_cents"] | 0UL;
        state.topped_cents = doc["topped_cents"] | 0UL;
    }
    else
    {
        state.has_balance = false;
    }

    JsonObject today = doc["today"].as<JsonObject>();
    state.today_cost_micros = today["cost_micros"].as<uint64_t>();
    state.today_tokens = today["tokens"].as<uint64_t>();
    state.today_calls = today["calls"] | 0UL;
    state.today_cache_read = today["cache_read"].as<uint64_t>();
    state.today_input = today["input"].as<uint64_t>();
    state.today_output = today["output"].as<uint64_t>();
    state.today_reasoning = today["reasoning"].as<uint64_t>();

    JsonObject month = doc["month"].as<JsonObject>();
    state.month_cost_micros = month["cost_micros"].as<uint64_t>();
    state.month_tokens = month["tokens"].as<uint64_t>();
    state.month_calls = month["calls"] | 0UL;

    state.cache_hit_permille =
        (uint16_t)((doc["hit_permille"] | 0) > 1000 ? 1000 : (doc["hit_permille"] | 0));
    state.peak = (doc["peak"] | 0) == 1;
    state.next_switch_s = doc["next_switch_s"] | 0UL;
    copy_str(state.rate_hit, sizeof(state.rate_hit), doc["rate_hit"] | "-");
    copy_str(state.rate_miss, sizeof(state.rate_miss), doc["rate_miss"] | "-");
    copy_str(state.rate_out, sizeof(state.rate_out), doc["rate_out"] | "-");
    copy_str(state.model, sizeof(state.model), doc["model"] | "deepseek");

    state.ledger_age_s = doc["ledger_age_s"] | 0UL;

    /* OpenCode Go 套餐额度(可选字段,本地桥提供)。 */
    JsonObject go = doc["go"].as<JsonObject>();
    state.go_valid = (!go.isNull() && (go["avail"] | 0) == 1);
    if (state.go_valid)
    {
        uint32_t pct = go["p5h"] | 0UL;
        if (pct > 100)
        {
            pct = 100;
        }
        state.go5h_percent = (uint8_t)pct;
        state.go5h_reset_s = go["p5h_reset_s"] | 0UL;
        pct = go["week"] | 0UL;
        if (pct > 100)
        {
            pct = 100;
        }
        state.go_week_percent = (uint8_t)pct;
        state.go_week_reset_s = go["week_reset_s"] | 0UL;
        pct = go["month"] | 0UL;
        if (pct > 100)
        {
            pct = 100;
        }
        state.go_month_percent = (uint8_t)pct;
        state.go_month_reset_s = go["month_reset_s"] | 0UL;
        state.go_speed_decis = go["spd"] | 0UL;
    }
    else
    {
        state.go5h_percent = 0;
        state.go5h_reset_s = 0;
        state.go_week_percent = 0;
        state.go_week_reset_s = 0;
        state.go_month_percent = 0;
        state.go_month_reset_s = 0;
        state.go_speed_decis = 0;
    }

    /* page 5:Go 套餐模型用量(可选,按用量降序)。 */
    state.go_model_count = 0;
    JsonArray gm = doc["gm"].as<JsonArray>();
    for (JsonVariant row : gm)
    {
        if (state.go_model_count >= DS_GO_MODELS)
        {
            break;
        }
        copy_str(state.go_model_name[state.go_model_count],
                 sizeof(state.go_model_name[state.go_model_count]),
                 row[0] | "");
        state.go_model_tokens[state.go_model_count] = row[1].as<uint64_t>();
        ++state.go_model_count;
    }

    state.day_count = 0;
    JsonArray days = doc["days"].as<JsonArray>();
    for (JsonObject day : days)
    {
        if (state.day_count >= DS_DAYS)
        {
            break;
        }
        copy_str(state.day_label[state.day_count],
                 sizeof(state.day_label[state.day_count]),
                 day["d"] | "");
        state.day_cost_micros[state.day_count] =
            day["cost_micros"] | 0UL;
        ++state.day_count;
    }

    state.valid = true;
    state.last_update_ms = millis();
    run_data->state = state;

    send_plain(200, "OK");
}

static void handle_get(void)
{
    if (run_data == NULL)
    {
        send_plain(503, "not ready");
        return;
    }
    char body[256];
    snprintf(body, sizeof(body),
             "{\"valid\":%d,\"bal_cents\":%lu,\"today_cost_micros\":%llu,"
             "\"today_tokens\":%llu,\"peak\":%d}",
             run_data->state.valid ? 1 : 0,
             (unsigned long)run_data->state.balance_cents,
             (unsigned long long)run_data->state.today_cost_micros,
             (unsigned long long)run_data->state.today_tokens,
             run_data->state.peak ? 1 : 0);
    deepseek_server.send(200, "application/json", body);
}

static void handle_ping(void)
{
    send_plain(200, "pong");
}

static void handle_raw_upload(void)
{
    HTTPUpload &up = deepseek_server.upload();
    static bool started = false;
    if (up.status == UPLOAD_FILE_START)
    {
        started = true;
        if (!Update.begin(UPDATE_SIZE_UNKNOWN))
        {
            Update.printError(Serial);
        }
    }
    else if (started && up.status == UPLOAD_FILE_WRITE)
    {
        if (Update.write(up.buf, up.currentSize) != up.currentSize)
        {
            Update.printError(Serial);
        }
    }
    else if (started && up.status == UPLOAD_FILE_END)
    {
        bool ok = Update.end(true);
        if (!ok)
        {
            Update.printError(Serial);
        }
    }
    else if (started && up.status == UPLOAD_FILE_ABORTED)
    {
        Update.end();
    }
}

static void register_routes(void)
{
    if (routes_registered)
    {
        return;
    }
    deepseek_server.on("/api/deepseek", HTTP_POST, handle_status);
    deepseek_server.on("/api/deepseek", HTTP_GET, handle_get);
    deepseek_server.on("/api/ping", HTTP_GET, handle_ping);
    /* WiFi OTA:POST /firmware 原始 bin 直传(ota/flash.ps1 使用) */
    deepseek_server.on("/firmware", HTTP_POST,
                       []() {
                           bool ok = !Update.hasError();
                           deepseek_server.send(ok ? 200 : 500, "text/plain",
                                                ok ? "OK" : "FAIL");
                       },
                       handle_raw_upload);
    routes_registered = true;
}

static void start_server(void)
{
    if (run_data == NULL || run_data->server_started)
    {
        return;
    }
    register_routes();
    deepseek_server.begin();
    ArduinoOTA.setHostname("holocubic");
    ArduinoOTA.begin();
    run_data->server_started = true;
    log_i("DeepSeek HTTP server listening on %s:%d (OTA enabled)",
          wifi_ip().c_str(), DEEPSEEK_HTTP_PORT);
}

static void stop_server(void)
{
    if (run_data == NULL || !run_data->server_started)
    {
        return;
    }
    deepseek_server.stop();
    ArduinoOTA.end();
    run_data->server_started = false;
}

static void restore_backlight(void)
{
    if (run_data == NULL)
    {
        return;
    }
    float duty = (float)run_data->backlight / 100.0f;
    if (duty < 0.05f)
    {
        duty = 0.05f;
    }
    screen.setBackLight(duty);
    run_data->dimmed = false;
}

static void set_page(uint8_t page)
{
    if (run_data == NULL)
    {
        return;
    }
    run_data->page = (uint8_t)(page % 6);
    deepseek_gui_set_page(run_data->page);
}

static int deepseek_init(AppController *sys)
{
    run_data = (DeepSeekRunData *)calloc(1, sizeof(DeepSeekRunData));
    if (run_data == NULL)
    {
        return -1;
    }
    state_reset(&run_data->state);
    run_data->backlight = sys->sys_cfg.backLight;
    run_data->last_user_ms = millis();
    run_data->last_wifi_retry_ms = millis();
    run_data->armed = true;
    deepseek_gui_init();
    deepseek_gui_update(&run_data->state, false, "");

    if (sys->sys_cfg.ssid_0.length() == 0)
    {
        sys->send_to(DEEPSEEK_APP_NAME, CTRL_NAME, APP_MESSAGE_WIFI_AP, NULL, NULL);
    }
    else
    {
        sys->send_to(DEEPSEEK_APP_NAME, CTRL_NAME, APP_MESSAGE_WIFI_CONN,
                     (void *)1, NULL);
    }
    return 0;
}

static void deepseek_process(AppController *sys, const ImuAction *act_info)
{
    if (run_data == NULL)
    {
        return;
    }

    if (!run_data->screen_loaded)
    {
        deepseek_gui_load();
        run_data->screen_loaded = true;
    }

    uint32_t now = millis();
    ACTIVE_TYPE active = act_info->active;
    bool user_action = (active != UNKNOWN);

    if (active != UNKNOWN)
    {
        run_data->last_user_ms = now;
        /* GO_FORWORD/RETURN 是长按升级动作，不能用来刷新“回中”计时。 */
        if (active == TURN_LEFT || active == TURN_RIGHT ||
            active == UP || active == DOWN)
        {
            run_data->last_dir_ms = now;
        }
        if (run_data->dimmed)
        {
            restore_backlight();
        }
    }

    /* 一次倾斜只允许一个动作：方向撤销 300ms 后才重新上膛。 */
    if (!run_data->armed &&
        (now - run_data->last_dir_ms) >= DEEPSEEK_GESTURE_REARM_MS)
    {
        run_data->armed = true;
    }

    /* 下倾/后仰直接退出；不再要求长按。 */
    if (active == DOWN || active == RETURN)
    {
        restore_backlight();
        stop_server();
        sys->app_exit();
        return;
    }

    if (active != UNKNOWN && run_data->armed &&
        (now - run_data->last_action_ms) >= DEEPSEEK_GESTURE_COOLDOWN_MS)
    {
        bool accepted = false;

        /* 任意真实方向都先给 HUD 反馈，避免“完全没反应”的错觉。 */
        run_data->hud_visible = true;
        run_data->hud_until_ms = now + 900;
        deepseek_gui_hud_show();

        switch (active)
        {
        case TURN_LEFT:
            set_page((uint8_t)((run_data->page + 5) % 6));
            deepseek_gui_ball(-1);
            accepted = true;
            break;
        case TURN_RIGHT:
            set_page((uint8_t)((run_data->page + 1) % 6));
            deepseek_gui_ball(1);
            accepted = true;
            break;
        case UP:
            deepseek_gui_ball_scale(1);
            accepted = true;
            break;
        case SHAKE:
            run_data->last_ui_ms = 0;
            break;
        default:
            break;
        }

        if (accepted)
        {
            run_data->armed = false;
            run_data->last_action_ms = now;
            run_data->hud_visible = true;
            run_data->hud_until_ms = now + 900;
        }
    }

    if (run_data->server_started)
    {
        deepseek_server.handleClient();
        ArduinoOTA.handle();
    }

    if (run_data->hud_visible &&
        (int32_t)(now - run_data->hud_until_ms) >= 0)
    {
        deepseek_gui_hud_hide();
        run_data->hud_visible = false;
    }

    if (!wifi_ok() && (now - run_data->last_wifi_retry_ms) > DEEPSEEK_WIFI_RETRY_MS)
    {
        run_data->last_wifi_retry_ms = now;
        if (sys->sys_cfg.ssid_0.length() == 0)
        {
            sys->send_to(DEEPSEEK_APP_NAME, CTRL_NAME, APP_MESSAGE_WIFI_AP, NULL, NULL);
        }
        else
        {
            sys->send_to(DEEPSEEK_APP_NAME, CTRL_NAME, APP_MESSAGE_WIFI_CONN,
                         (void *)1, NULL);
        }
    }

    if (wifi_ok() && !run_data->server_started)
    {
        start_server();
    }

    if (wifi_ok() && (now - run_data->last_wifi_alive_ms) > DEEPSEEK_WIFI_ALIVE_MS)
    {
        run_data->last_wifi_alive_ms = now;
        sys->send_to(DEEPSEEK_APP_NAME, CTRL_NAME, APP_MESSAGE_WIFI_ALIVE, NULL, NULL);
    }

    if ((now - run_data->last_ui_ms) >= DEEPSEEK_UI_REFRESH_MS)
    {
        run_data->last_ui_ms = now;
        deepseek_gui_update(&run_data->state, wifi_ok(), wifi_ip().c_str());
    }

    if (!run_data->dimmed && !user_action &&
        (now - run_data->last_user_ms) > DEEPSEEK_IDLE_DIM_MS)
    {
        screen.setBackLight(0.0f);
        run_data->dimmed = true;
    }

    delay(5);
}

static void deepseek_background_task(AppController *sys, const ImuAction *act_info)
{
    if (run_data != NULL && wifi_ok())
    {
        sys->send_to(DEEPSEEK_APP_NAME, CTRL_NAME, APP_MESSAGE_WIFI_ALIVE, NULL, NULL);
    }
}

static int deepseek_exit_callback(void *param)
{
    restore_backlight();
    stop_server();
    deepseek_gui_del();
    if (run_data != NULL)
    {
        free(run_data);
        run_data = NULL;
    }
    return 0;
}

static void deepseek_message_handle(const char *from, const char *to,
                                    APP_MESSAGE_TYPE type, void *message,
                                    void *ext_info)
{
    switch (type)
    {
    case APP_MESSAGE_WIFI_CONN:
    case APP_MESSAGE_WIFI_AP:
        start_server();
        break;
    case APP_MESSAGE_WIFI_DISCONN:
        stop_server();
        break;
    case APP_MESSAGE_WIFI_ALIVE:
        break;
    default:
        break;
    }
}

APP_OBJ deepseek_app = {DEEPSEEK_APP_NAME, &app_deepseek,
                        "DeepSeek usage\nHTTP :8082\nDSH cost-meter",
                        deepseek_init, deepseek_process, deepseek_background_task,
                        deepseek_exit_callback, deepseek_message_handle};
