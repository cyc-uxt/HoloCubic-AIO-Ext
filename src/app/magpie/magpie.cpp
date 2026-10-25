#include "magpie.h"

#include <ArduinoJson.h>
#include <WebServer.h>
#include <WiFi.h>
#include <string.h>

#include "common.h"
#include "magpie_gui.h"
#include "magpie_state.h"
#include "sys/app_controller.h"

#define MAGPIE_APP_NAME "Magpie"
#define MAGPIE_HTTP_PORT 8081
#define MAGPIE_IDLE_DIM_MS 30000UL
#define MAGPIE_UI_REFRESH_MS 1000UL
#define MAGPIE_WIFI_RETRY_MS 15000UL
#define MAGPIE_WIFI_ALIVE_MS 20000UL

struct MagpieRunData
{
    MagpieState state;
    bool server_started;
    bool dimmed;
    bool screen_loaded;
    uint8_t page;
    uint8_t backlight;
    uint32_t last_data_ms;
    uint32_t last_ui_ms;
    uint32_t last_user_ms;
    uint32_t last_wifi_retry_ms;
    uint32_t last_wifi_alive_ms;
};

static MagpieRunData *run_data = NULL;
static WebServer magpie_server(MAGPIE_HTTP_PORT);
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

static void state_reset(MagpieState *state)
{
    memset(state, 0, sizeof(*state));
    state->remaining_percent = 0;
    state->success_permille = 0;
    state->cache_hit_permille = 0;
    copy_str(state->latest_model, sizeof(state->latest_model), "-");
    copy_str(state->top_model, sizeof(state->top_model), "-");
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
    magpie_server.send(code, "text/plain", text);
}

static void handle_status(void)
{
    if (run_data == NULL)
    {
        send_plain(503, "not ready");
        return;
    }

    String body = magpie_server.arg("plain");
    if (body.length() == 0 || body.length() > 2048)
    {
        send_plain(400, "bad length");
        return;
    }

    StaticJsonDocument<1024> doc;
    DeserializationError error = deserializeJson(doc, body);
    if (error || (doc["v"] | 0) != 4)
    {
        send_plain(400, "bad json");
        return;
    }

    MagpieState state = run_data->state;
    state.seq = doc["s"] | 0UL;
    state.unix_time = doc["t"].as<uint64_t>();
    state.utc_offset_minutes = doc["o"] | 0;
    state.remaining_percent = (uint8_t)((doc["r"] | 0) > 100 ? 100 : (doc["r"] | 0));
    state.limit_window_minutes = doc["u"] | 0UL;
    state.quota_reset_seconds = doc["q"] | 0UL;
    state.tokens_today = doc["d"].as<uint64_t>();
    state.tokens_7d = doc["w"].as<uint64_t>();
    state.calls_today = doc["f"] | 0UL;
    state.errors_today = doc["z"] | 0UL;
    state.success_permille = (uint16_t)((doc["y"] | 0) > 1000 ? 1000 : (doc["y"] | 0));
    state.average_ttft_ms = doc["l"] | 0UL;
    copy_str(state.latest_model, sizeof(state.latest_model), doc["m"] | "-");
    state.latest_status = doc["h"] | 0;
    state.latest_latency_ms = doc["n"] | 0UL;
    state.latest_failed = ((doc["b"] | 0) == 1);

    JsonArray x = doc["x"].as<JsonArray>();
    state.session_count = x[0] | 0UL;
    state.total_calls = x[1] | 0UL;
    state.total_input = x[2].as<uint64_t>();
    state.total_output = x[3].as<uint64_t>();
    state.total_cache_read = x[4].as<uint64_t>();
    state.total_reasoning = x[5].as<uint64_t>();
    state.total_cost_micros = x[6] | 0UL;
    state.cache_hit_permille = (uint16_t)((x[7] | 0) > 1000 ? 1000 : (x[7] | 0));
    copy_str(state.top_model, sizeof(state.top_model), x[8] | "-");
    state.top_model_calls = x[9] | 0UL;

    state.valid = true;
    state.last_update_ms = millis();
    run_data->state = state;
    run_data->last_data_ms = millis();

    send_plain(200, "OK");
}

static void handle_get(void)
{
    if (run_data == NULL)
    {
        send_plain(503, "not ready");
        return;
    }
    char body[384];
    snprintf(body, sizeof(body),
             "{\"valid\":%d,\"seq\":%lu,\"r\":%u,\"d\":%llu,\"f\":%lu,"
             "\"z\":%lu,\"y\":%u,\"l\":%lu,\"m\":\"%s\",\"sessions\":%lu,"
             "\"calls\":%lu,\"cost_micros\":%lu}",
             run_data->state.valid ? 1 : 0,
             (unsigned long)run_data->state.seq,
             (unsigned)run_data->state.remaining_percent,
             (unsigned long long)run_data->state.tokens_today,
             (unsigned long)run_data->state.calls_today,
             (unsigned long)run_data->state.errors_today,
             (unsigned)run_data->state.success_permille,
             (unsigned long)run_data->state.average_ttft_ms,
             run_data->state.latest_model,
             (unsigned long)run_data->state.session_count,
             (unsigned long)run_data->state.total_calls,
             (unsigned long)run_data->state.total_cost_micros);
    magpie_server.send(200, "application/json", body);
}

static void handle_ping(void)
{
    send_plain(200, "pong");
}

static void register_routes(void)
{
    if (routes_registered)
    {
        return;
    }
    magpie_server.on("/api/magpie", HTTP_POST, handle_status);
    magpie_server.on("/api/magpie", HTTP_GET, handle_get);
    magpie_server.on("/api/ping", HTTP_GET, handle_ping);
    routes_registered = true;
}

static void start_server(void)
{
    if (run_data == NULL || run_data->server_started)
    {
        return;
    }
    register_routes();
    magpie_server.begin();
    run_data->server_started = true;
    log_i("Magpie HTTP server listening on %s:%d",
          wifi_ip().c_str(), MAGPIE_HTTP_PORT);
}

static void stop_server(void)
{
    if (run_data == NULL || !run_data->server_started)
    {
        return;
    }
    magpie_server.stop();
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
    run_data->page = (uint8_t)(page & 0x03);
    magpie_gui_set_page(run_data->page);
}

static int magpie_init(AppController *sys)
{
    run_data = (MagpieRunData *)calloc(1, sizeof(MagpieRunData));
    if (run_data == NULL)
    {
        return -1;
    }
    state_reset(&run_data->state);
    run_data->backlight = sys->sys_cfg.backLight;
    run_data->last_user_ms = millis();
    run_data->last_wifi_retry_ms = millis();
    run_data->last_ui_ms = 0;

    magpie_gui_init();
    magpie_gui_update(&run_data->state, 0, false, "");

    if (sys->sys_cfg.ssid_0.length() == 0)
    {
        log_i("Magpie: no STA ssid, opening AP");
        sys->send_to(MAGPIE_APP_NAME, CTRL_NAME, APP_MESSAGE_WIFI_AP, NULL, NULL);
    }
    else
    {
        sys->send_to(MAGPIE_APP_NAME, CTRL_NAME, APP_MESSAGE_WIFI_CONN,
                     (void *)1, NULL);
    }
    return 0;
}

static void magpie_process(AppController *sys, const ImuAction *act_info)
{
    if (run_data == NULL)
    {
        return;
    }

    if (!run_data->screen_loaded)
    {
        magpie_gui_load();
        run_data->screen_loaded = true;
    }

    if (act_info->active == RETURN)
    {
        restore_backlight();
        stop_server();
        sys->app_exit();
        return;
    }

    bool user_action = (act_info->active != UNKNOWN);
    if (user_action)
    {
        run_data->last_user_ms = millis();
        if (run_data->dimmed)
        {
            restore_backlight();
        }
    }

    switch (act_info->active)
    {
    case TURN_LEFT:
        set_page((uint8_t)((run_data->page + 3) & 0x03));
        break;
    case TURN_RIGHT:
    case GO_FORWORD:
        set_page((uint8_t)((run_data->page + 1) & 0x03));
        break;
    case UP:
        if (run_data->backlight <= 90)
        {
            run_data->backlight += 10;
        }
        else
        {
            run_data->backlight = 100;
        }
        screen.setBackLight((float)run_data->backlight / 100.0f);
        break;
    case DOWN:
        if (run_data->backlight >= 20)
        {
            run_data->backlight -= 10;
        }
        else
        {
            run_data->backlight = 10;
        }
        screen.setBackLight((float)run_data->backlight / 100.0f);
        break;
    case SHAKE:
        run_data->last_ui_ms = 0;
        break;
    default:
        break;
    }

    if (run_data->server_started)
    {
        magpie_server.handleClient();
    }

    uint32_t now = millis();
    if (!wifi_ok() && (now - run_data->last_wifi_retry_ms) > MAGPIE_WIFI_RETRY_MS)
    {
        run_data->last_wifi_retry_ms = now;
        if (sys->sys_cfg.ssid_0.length() == 0)
        {
            sys->send_to(MAGPIE_APP_NAME, CTRL_NAME, APP_MESSAGE_WIFI_AP, NULL, NULL);
        }
        else
        {
            sys->send_to(MAGPIE_APP_NAME, CTRL_NAME, APP_MESSAGE_WIFI_CONN,
                         (void *)1, NULL);
        }
    }

    if (wifi_ok() && !run_data->server_started)
    {
        start_server();
    }

    if (wifi_ok() && (now - run_data->last_wifi_alive_ms) > MAGPIE_WIFI_ALIVE_MS)
    {
        run_data->last_wifi_alive_ms = now;
        sys->send_to(MAGPIE_APP_NAME, CTRL_NAME, APP_MESSAGE_WIFI_ALIVE, NULL, NULL);
    }

    if ((now - run_data->last_ui_ms) >= MAGPIE_UI_REFRESH_MS)
    {
        run_data->last_ui_ms = now;
        uint32_t age_s = 0;
        if (run_data->state.valid)
        {
            age_s = (now - run_data->last_data_ms) / 1000UL;
        }
        magpie_gui_update(&run_data->state, age_s, wifi_ok(),
                          wifi_ip().c_str());
    }

    if (!run_data->dimmed && !user_action &&
        (now - run_data->last_user_ms) > MAGPIE_IDLE_DIM_MS)
    {
        screen.setBackLight(0.0f);
        run_data->dimmed = true;
    }

    delay(5);
}

static void magpie_background_task(AppController *sys, const ImuAction *act_info)
{
    if (run_data != NULL && wifi_ok())
    {
        sys->send_to(MAGPIE_APP_NAME, CTRL_NAME, APP_MESSAGE_WIFI_ALIVE, NULL, NULL);
    }
}

static int magpie_exit_callback(void *param)
{
    restore_backlight();
    stop_server();
    magpie_gui_del();
    if (run_data != NULL)
    {
        free(run_data);
        run_data = NULL;
    }
    return 0;
}

static void magpie_message_handle(const char *from, const char *to,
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

APP_OBJ magpie_app = {MAGPIE_APP_NAME, &app_magpie,
                      "Magpie usage\nHTTP :8081\nSwipe: tilt L/R",
                      magpie_init, magpie_process, magpie_background_task,
                      magpie_exit_callback, magpie_message_handle};
