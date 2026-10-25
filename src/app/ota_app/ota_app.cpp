/* OTA APP:系统级 OTA 服务的状态面板。
 *
 * 真正的升级服务在 src/app/ota_service(开机常驻,:8083),本 APP 只负责:
 *   - 显示地址 / 状态 / 接收进度
 *   - 提供入口提示(电脑 POST 或浏览器上传)
 * 这样即使不进本 APP,也能通过 WiFi 升级整机固件。
 */
#include "ota_app.h"

#include <WiFi.h>
#include <string.h>

#include "common.h"
#include "ota_app_gui.h"
#include "app/ota_service/ota_service.h"
#include "sys/app_controller.h"

#define OTA_APP_NAME "OTA"
#define OTA_UI_REFRESH_MS 400UL
#define OTA_UI_REFRESH_BUSY_MS 150UL

struct OtaRunData
{
    bool screen_loaded;
    bool dimmed;
    uint8_t backlight;
    uint32_t last_ui_ms;
};

static OtaRunData *run_data = NULL;

static const char *service_state(void)
{
    if (!ota_service_wifi_ok())
    {
        return "WAITING";
    }
    if (ota_service_failed())
    {
        return "FAILED";
    }
    if (ota_service_done())
    {
        return "DONE";
    }
    if (ota_service_uploading())
    {
        return "FEEDING";
    }
    return "READY";
}

static int ota_init(AppController *sys)
{
    run_data = (OtaRunData *)calloc(1, sizeof(OtaRunData));
    if (run_data == NULL)
    {
        return -1;
    }
    run_data->backlight = sys->sys_cfg.backLight;

    ota_service_ui_visible(true);
    ota_gui_init();
    ota_gui_update(service_state(), ota_service_percent(),
                   ota_service_written(), ota_service_total(),
                   ota_service_ip(), ota_service_wifi_ok());

    /* 服务已在系统层启动;这里只确保 WiFi 已按要求连接(无 WiFi 则开热点) */
    if (sys->sys_cfg.ssid_0.length() == 0)
    {
        sys->send_to(OTA_APP_NAME, CTRL_NAME, APP_MESSAGE_WIFI_AP, NULL, NULL);
    }
    else
    {
        sys->send_to(OTA_APP_NAME, CTRL_NAME, APP_MESSAGE_WIFI_CONN,
                     (void *)1, NULL);
    }
    return 0;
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

static void ota_process(AppController *sys, const ImuAction *act_info)
{
    if (run_data == NULL)
    {
        return;
    }

    if (!run_data->screen_loaded)
    {
        ota_gui_load();
        run_data->screen_loaded = true;
    }

    if (act_info != NULL &&
        (act_info->active == DOWN || act_info->active == RETURN))
    {
        restore_backlight();
        sys->app_exit();
        return;
    }

    if (act_info != NULL && act_info->active != UNKNOWN && run_data->dimmed)
    {
        restore_backlight();
    }

    uint32_t now = millis();
    uint32_t interval = ota_service_uploading() ? OTA_UI_REFRESH_BUSY_MS
                                                 : OTA_UI_REFRESH_MS;
    if ((now - run_data->last_ui_ms) >= interval)
    {
        run_data->last_ui_ms = now;
        ota_gui_update(service_state(), ota_service_percent(),
                       ota_service_written(), ota_service_total(),
                       ota_service_ip(), ota_service_wifi_ok());
    }

    delay(5);
}

static void ota_background_task(AppController *sys, const ImuAction *act_info)
{
    /* 服务本身在系统循环里跑,这里无需处理 */
}

static int ota_exit_callback(void *param)
{
    ota_service_ui_visible(false);
    restore_backlight();
    ota_gui_del();
    if (run_data != NULL)
    {
        free(run_data);
        run_data = NULL;
    }
    return 0;
}

static void ota_message_handle(const char *from, const char *to,
                               APP_MESSAGE_TYPE type, void *message,
                               void *ext_info)
{
    /* WiFi 由系统级 OTA 服务统一管理 */
}

/* 复用 server app 的图标(128x128),避免新增图片占用 flash */
extern const lv_img_dsc_t app_server;

APP_OBJ ota_app = {OTA_APP_NAME, &app_server,
                   "WiFi OTA firmware update\n:8083 (system service)",
                   ota_init, ota_process, ota_background_task,
                   ota_exit_callback, ota_message_handle};

