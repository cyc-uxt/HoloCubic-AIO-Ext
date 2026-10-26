/* 系统级 OTA 服务(开机常驻)
 *
 *   setup() 里 ota_service_init()  → 连 WiFi,起 :8083 WebServer + ArduinoOTA
 *   loop()  里 ota_service_loop()  → 处理请求 / 上传 / 重连
 *
 * 端点:
 *   GET  /            说明
 *   GET  /ver         编译时间戳 + 运行时长(验证升级是否换槽生效)
 *   GET  /update      浏览器上传页(表单 POST 到 /firmware)
 *   POST /firmware    固件上传(multipart 或 raw)
 *   ArduinoOTA        pio upload --upload-port <IP>
 */
#include "ota_service.h"

#include <ArduinoOTA.h>
#include <Update.h>
#include <WebServer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <WiFi.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include <string.h>

#define OTA_SVC_PORT 8083
#define OTA_SVC_WIFI_RETRY_MS 12000UL
#ifndef OTA_RB_TIMEOUT_MS
#define OTA_RB_TIMEOUT_MS 60000UL   /* 新固件多久没连上 WiFi 就自动回滚 */
#endif
#ifndef OTA_WIFI_ALWAYS_ON
#define OTA_WIFI_ALWAYS_ON 1        /* 1 = 强制 WiFi 常连(切到性能模式) */
#endif

static WebServer svc_server(OTA_SVC_PORT);
static bool svc_routes = false;
static bool svc_progress = false;
static bool svc_started = false;
static volatile bool svc_uploading = false;
static volatile bool svc_failed = false;
static volatile bool svc_done = false;
static bool svc_reboot = false;
static volatile int svc_percent = 0;
static uint32_t svc_reboot_at = 0;
static uint32_t svc_last_retry = 0;
static char svc_ssid[40] = {0};
static char svc_pass[64] = {0};
static char svc_ip[20] = {0};
static AppController *svc_ctrl = NULL;
static volatile uint32_t svc_written = 0;
static volatile uint32_t svc_total = 0;
static bool svc_ui_visible = false;
static volatile bool svc_force_opened = false;
static volatile uint32_t svc_last_data_ms = 0;   /* 最近一次收到数据的时刻 */
static char svc_sha_expect[65] = {0};             /* PC 声明的 SHA256 */
static bool svc_sha_active = false;
static mbedtls_sha256_context svc_sha;
static bool svc_rb_pending = false;               /* 回滚:当前固件待验证 */
static char svc_rb_old[20] = {0};                 /* 回滚目标(旧槽 label) */
static uint8_t svc_rb_old_sub = 0xFF;             /* 回滚目标 subtype(优先用它) */
static uint8_t svc_rb_boots = 0;                  /* 带"待验证"标记的启动次数 */
static uint32_t svc_rb_deadline = 0;
static volatile bool svc_force_pending = false;
static TaskHandle_t svc_task_handle = NULL;

static bool rb_rollback(void);   /* 前置声明:rb_load 里可能提前调用 */

static const char OTA_PAGE_HEAD[] =
    "<!doctype html><meta name=viewport content='width=device-width'>"
    "<h3>HoloCubic OTA</h3>"
    "<form method=post action=/firmware";

static const char OTA_PAGE_TAIL[] =
    " enctype=multipart/form-data>"
    "<input type=file name=firmware required><p>"
    "<button>Upload &amp; Reboot</button></form>";

/* ---------------- 回滚保护 ----------------
 * 升级成功后在新固件里写一个"NVS 待验证"标记(记录旧槽的 subtype + label):
 *   · 60 秒内连上 WiFi → 认为新固件正常,清标记
 *   · 超时仍连不上      → 把 boot 分区切回旧槽并重启(自动回滚)
 *   · 连续启动 3 次仍未成功(说明新固件在崩溃重启) → 立即回滚
 * 这样"能启动但连不上网"和"启动即崩溃"两种坏固件都能退回去。
 */
static void rb_load(void)
{
    Preferences p;
    if (!p.begin("ota", true))
    {
        return;
    }
    svc_rb_pending = p.getBool("pend", false);
    String lbl = p.getString("old", "");
    svc_rb_old_sub = (uint8_t)p.getUChar("sub", 0xFF);
    strncpy(svc_rb_old, lbl.c_str(), sizeof(svc_rb_old) - 1);
    svc_rb_boots = (uint8_t)p.getUChar("boots", 0);
    p.end();

    if (!svc_rb_pending)
    {
        return;
    }

    /* 每次带标记启动都计数:反复重启说明新固件在崩溃,直接回滚 */
    svc_rb_boots = (uint8_t)(svc_rb_boots + 1);
    Preferences w;
    if (w.begin("ota", false))
    {
        w.putUChar("boots", svc_rb_boots);
        w.end();
    }

    if (svc_rb_boots >= 3)
    {
        log_i("OTA: booted %u times with pending flag -> rollback now",
              (unsigned)svc_rb_boots);
        rb_rollback();
        return;
    }

    svc_rb_deadline = millis() + OTA_RB_TIMEOUT_MS;
    log_i("OTA: rollback guard armed (old=%s sub=%02x boots=%u)",
          svc_rb_old, (unsigned)svc_rb_old_sub, (unsigned)svc_rb_boots);
}

static void rb_save(const esp_partition_t *running)
{
    if (running == NULL)
    {
        return;
    }
    Preferences p;
    if (!p.begin("ota", false))
    {
        return;
    }
    p.putBool("pend", true);
    p.putString("old", running->label);
    p.putUChar("sub", (uint8_t)running->subtype);
    p.putUChar("boots", 0);
    p.end();

    strncpy(svc_rb_old, running->label, sizeof(svc_rb_old) - 1);
    svc_rb_old_sub = (uint8_t)running->subtype;
    svc_rb_boots = 0;
    svc_rb_pending = true;
    log_i("OTA: rollback guard saved (old=%s)", running->label);
}

static void rb_clear(void)
{
    Preferences p;
    if (!p.begin("ota", false))
    {
        return;
    }
    p.remove("pend");
    p.remove("old");
    p.remove("sub");
    p.remove("boots");
    p.end();
    svc_rb_pending = false;
    svc_rb_boots = 0;
    log_i("OTA: rollback guard cleared (firmware verified)");
}

static bool rb_rollback(void)
{
    const esp_partition_t *target = NULL;

    /* 1) 优先按 subtype 找(最可靠,不依赖 label 字符串) */
    if (svc_rb_old_sub != 0xFF)
    {
        target = esp_partition_find_first(ESP_PARTITION_TYPE_APP,
                                          (esp_partition_subtype_t)svc_rb_old_sub,
                                          NULL);
    }
    /* 2) 退而按 label 找 */
    if (target == NULL && svc_rb_old[0] != '\0')
    {
        target = esp_partition_find_first(ESP_PARTITION_TYPE_APP,
                                          ESP_PARTITION_SUBTYPE_ANY,
                                          svc_rb_old);
    }
    /* 3) 都不行就选"不是当前运行分区"的那个 app 分区 */
    if (target == NULL)
    {
        const esp_partition_t *run = esp_ota_get_running_partition();
        for (int i = 0; i < 2; ++i)
        {
            const esp_partition_t *p = esp_partition_find_first(
                ESP_PARTITION_TYPE_APP,
                (esp_partition_subtype_t)(ESP_PARTITION_SUBTYPE_APP_OTA_MIN + i),
                NULL);
            if (p != NULL && p != run)
            {
                target = p;
                break;
            }
        }
    }

    if (target == NULL)
    {
        log_i("OTA: rollback target not found, giving up");
        rb_clear();
        return false;
    }

    log_i("OTA: ROLLBACK -> %s", target->label);
    esp_err_t err = esp_ota_set_boot_partition(target);
    rb_clear();
    if (err != ESP_OK)
    {
        log_i("OTA: rollback failed (%d)", (int)err);
        return false;
    }
    delay(120);
    ESP.restart();
    return true;
}
/* 鉴权:编译期 token(本地 ini 定义)。为空则不校验(仅开发用) */
static bool svc_auth(void)
{
#ifdef OTA_TOKEN
    if (strlen(OTA_TOKEN) == 0)
    {
        return true;
    }
    String hdr = svc_server.header("X-OTA-Token");
    if (hdr.length() > 0 && hdr == OTA_TOKEN)
    {
        return true;
    }
    String q = svc_server.arg("t");
    if (q.length() > 0 && q == OTA_TOKEN)
    {
        return true;
    }
    return false;
#else
    return true;
#endif
}

static bool svc_deny(void)
{
    if (svc_auth())
    {
        return false;
    }
    svc_server.send(401, "text/plain", "unauthorized: add X-OTA-Token header\n");
    return true;
}


bool ota_service_wifi_ok(void)
{
    return WiFi.status() == WL_CONNECTED;
}

const char *ota_service_ip(void)
{
    static String ip;
    if (WiFi.status() == WL_CONNECTED)
    {
        ip = WiFi.localIP().toString();
    }
    else if ((WiFi.getMode() & WIFI_MODE_AP) != 0)
    {
        ip = WiFi.softAPIP().toString();
    }
    else
    {
        ip = "";
    }
    strncpy(svc_ip, ip.c_str(), sizeof(svc_ip) - 1);
    svc_ip[sizeof(svc_ip) - 1] = '\0';
    return svc_ip;
}

int ota_service_percent(void) { return svc_percent; }
uint32_t ota_service_written(void) { return svc_written; }
uint32_t ota_service_total(void) { return svc_total; }
void ota_service_ui_visible(bool visible) { svc_ui_visible = visible; }

/* 上传开始时只打标记:真正切 APP 由主循环做(不能在 HTTP 任务里碰 LVGL) */
static void svc_request_ui(void)
{
    if (svc_ctrl == NULL || svc_ui_visible || svc_force_opened)
    {
        return;
    }
    svc_force_pending = true;
}

/* 主循环调用:切到 OTA APP 并把界面显示出来 */
static void svc_apply_ui(void)
{
    if (!svc_force_pending || svc_ctrl == NULL || svc_ui_visible)
    {
        return;
    }
    svc_force_pending = false;
    String saved = svc_ctrl->sys_cfg.auto_start_app;
    svc_ctrl->sys_cfg.auto_start_app = "OTA";
    svc_ctrl->app_auto_start();
    svc_ctrl->sys_cfg.auto_start_app = saved;
    svc_force_opened = true;
    log_i("OTA: switched to OTA app for progress display");
}
bool ota_service_uploading(void) { return svc_uploading; }
bool ota_service_failed(void) { return svc_failed; }
bool ota_service_done(void) { return svc_done; }

static void svc_progress_cb(size_t current, size_t total)
{
    if (total != 0)
    {
        svc_percent = (int)(current * 100ULL / total);
    }
}

static void svc_upload(void)
{
    HTTPUpload &up = svc_server.upload();
    switch (up.status)
    {
    case UPLOAD_FILE_START:
        svc_uploading = true;
        svc_failed = false;
        svc_done = false;
        svc_percent = 0;
        /* 未通过 token 校验的上传一律丢弃 */
        if (!svc_auth())
        {
            svc_failed = true;
            log_i("OTA: rejected unauthorized upload");
            break;
        }
        svc_written = 0;
        svc_total = 0;
        {
            String sz = svc_server.header("X-Firmware-Size");
            long v = sz.toInt();
            if (v > 0)
            {
                svc_total = (uint32_t)v;
            }
        }
        svc_request_ui();
        svc_last_data_ms = millis();
        svc_sha_active = false;
        svc_sha_expect[0] = '\0';
        {
            String sh = svc_server.header("X-Firmware-SHA256");
            sh.trim();
            if (sh.length() == 64)
            {
                sh.toLowerCase();
                strncpy(svc_sha_expect, sh.c_str(), sizeof(svc_sha_expect) - 1);
                mbedtls_sha256_init(&svc_sha);
                mbedtls_sha256_starts_ret(&svc_sha, 0);
                svc_sha_active = true;
                log_i("OTA: sha256 expected");
            }
        }
        log_i("OTA: start %s (%u bytes)", up.filename.c_str(),
              (unsigned)svc_total);
        if (!Update.begin(svc_total ? svc_total : UPDATE_SIZE_UNKNOWN))
        {
            Update.printError(Serial);
            svc_failed = true;
        }
        break;
    case UPLOAD_FILE_WRITE:
        if (!svc_failed && Update.write(up.buf, up.currentSize) != up.currentSize)
        {
            Update.printError(Serial);
            svc_failed = true;
        }
        if (!svc_failed)
        {
            svc_last_data_ms = millis();
            if (svc_sha_active)
            {
                mbedtls_sha256_update_ret(&svc_sha, up.buf, up.currentSize);
            }
            svc_written += up.currentSize;
            if (svc_total > 0)
            {
                uint32_t p = svc_written * 100UL / svc_total;
                svc_percent = (int)(p > 99 ? 99 : p);   /* 100 留到 END */
            }
        }
        break;
    case UPLOAD_FILE_END:
        /* 先校验 SHA256:不一致就放弃,绝不切换启动分区 */
        if (!svc_failed && svc_sha_active)
        {
            unsigned char digest[32];
            char hex[65];
            mbedtls_sha256_finish_ret(&svc_sha, digest);
            for (int i = 0; i < 32; ++i)
            {
                snprintf(hex + i * 2, 3, "%02x", digest[i]);
            }
            hex[64] = '\0';
            svc_sha_active = false;
            if (strcasecmp(hex, svc_sha_expect) != 0)
            {
                log_i("OTA: sha256 MISMATCH -> abort");
                svc_uploading = false;
                svc_failed = true;
                svc_sha_expect[0] = '\0';
                Update.abort();
                break;
            }
            log_i("OTA: sha256 OK");
        }
        /* 记录"当前正在跑的分区"作为回滚目标(必须在 Update.end 之前) */
        {
            char old_label[20] = {0};
            const esp_partition_t *running = esp_ota_get_running_partition();
            if (running != NULL)
            {
                strncpy(old_label, running->label, sizeof(old_label) - 1);
            }
            /* 有 WiFi 配置才启用回滚守护:新固件 60s 内连不上就退回旧槽 */
            if (old_label[0] != '\0' && svc_ssid[0] != '\0')
            {
                rb_save(running);
            }
        }
        if (!svc_failed && Update.end(true))
        {
            svc_uploading = false;
            svc_percent = 100;
            svc_done = true;
            svc_written = svc_total;
            svc_reboot = true;
            svc_reboot_at = millis() + 900UL;
            svc_force_opened = false;
            log_i("OTA: written %u bytes, rebooting", (unsigned)up.totalSize);
        }
        else
        {
            svc_uploading = false;
            svc_failed = true;
            Update.printError(Serial);
            log_i("OTA: write failed");
        }
        break;
    case UPLOAD_FILE_ABORTED:
        svc_uploading = false;
        svc_failed = true;
        svc_force_opened = false;
        Update.end();
        break;
    default:
        break;
    }
}

static void svc_root(void)
{
    if (svc_deny())
    {
        return;
    }
    String body = "HoloCubic OTA service\n";
    body += "GET  /ver      build stamp + uptime\n";
    body += "GET  /update   browser upload form (needs ?t=token)\n";
    body += "POST /firmware multipart firmware upload (needs X-OTA-Token)\n";
    body += "IP: ";
    body += ota_service_ip();
    body += ":8083\n";
    svc_server.send(200, "text/plain", body);
}

static void svc_ver(void)
{
    if (svc_deny())
    {
        return;
    }
    char buf[192];
#ifndef OTA_BUILD_TAG
#define OTA_BUILD_TAG "dev"
#endif
    snprintf(buf, sizeof(buf),
             "build=%s %s\ntag=%s\nuptime_s=%lu\nslot=ota\n"
             "cpu=%uMHz pm=%u wifi=%d\n",
             __DATE__, __TIME__, OTA_BUILD_TAG,
             (unsigned long)(millis() / 1000UL),
             (unsigned)getCpuFrequencyMhz(),
             (unsigned)(svc_ctrl != NULL ? svc_ctrl->sys_cfg.power_mode : 0xFF),
             (int)WiFi.status());
    svc_server.send(200, "text/plain", buf);
}

static void svc_update_page(void)
{
    if (svc_deny())
    {
        return;
    }
    String page = OTA_PAGE_HEAD;
#ifdef OTA_TOKEN
    if (strlen(OTA_TOKEN) > 0)
    {
        page += "?t=";
        page += OTA_TOKEN;
    }
#endif
    page += OTA_PAGE_TAIL;
    svc_server.send(200, "text/html", page);
}

static void svc_register(void)
{
    if (svc_routes)
    {
        return;
    }
    svc_server.on("/", HTTP_GET, svc_root);
    svc_server.on("/ver", HTTP_GET, svc_ver);
    svc_server.on("/update", HTTP_GET, svc_update_page);
    svc_server.on("/firmware", HTTP_POST,
                  []() {
                      if (!svc_auth())
                      {
                          svc_server.send(401, "text/plain",
                                          "unauthorized: add X-OTA-Token header\n");
                          return;
                      }
                      /* 只有真正收到过上传流才算成功,避免空 POST 假成功 */
                      bool ok = svc_done && !Update.hasError() && !svc_failed;
                      svc_server.send(ok ? 200 : 500, "text/plain",
                                      ok ? "OK" : "FAIL");
                  },
                  svc_upload);
    svc_routes = true;
}

/* HTTP 服务跑在独立任务里:WebServer.handleClient() 上传时是阻塞的,
 * 放在主循环会让 LVGL 停摆、进度条无法刷新。 */
static void svc_http_task(void *arg)
{
    for (;;)
    {
        if (svc_started)
        {
            svc_server.handleClient();
        }
        vTaskDelay(pdMS_TO_TICKS(4));
    }
}
static void svc_start(void)
{
    if (svc_started)
    {
        return;
    }
    if (WiFi.status() == WL_CONNECTED)
    {
        WiFi.setSleep(false);
    }
    svc_register();
#ifdef OTA_TOKEN
    /* WebServer 只有 collect 过的头才可通过 header() 读取 */
    static const char *kAuthHeaders[] = {"X-OTA-Token", "X-Firmware-Size",
                                         "X-Firmware-SHA256"};
    svc_server.collectHeaders(kAuthHeaders, 3);
#endif
    svc_server.begin();
    ArduinoOTA.setHostname("holocubic");
#ifdef OTA_TOKEN
    if (strlen(OTA_TOKEN) > 0)
    {
        ArduinoOTA.setPassword(OTA_TOKEN);
    }
#endif
    ArduinoOTA.begin();
    svc_started = true;
    if (svc_task_handle == NULL)
    {
        xTaskCreatePinnedToCore(svc_http_task, "ota_http", 8192, NULL, 2,
                                &svc_task_handle, 0);
    }
    log_i("OTA service up: http://%s:%d", ota_service_ip(), OTA_SVC_PORT);
}

void ota_service_init(AppController *ctrl)
{
    svc_last_retry = millis();
    if (ctrl == NULL)
    {
        return;
    }
    svc_ctrl = ctrl;
    SysUtilConfig *cfg = &ctrl->sys_cfg;

    /* 上一次升级留下"待验证"标记? 需要判断新固件是否健康 */
    rb_load();

#if OTA_WIFI_ALWAYS_ON
    /* WiFi 常连策略:
     * 框架在 power_mode==0(省电)时会 80MHz + 闲置主动断网,
     * 那样"OTA 随时可用"和"回滚健康判据"都不成立。
     * 这里强制切到 power_mode=1(性能模式,240MHz + WiFi 常开)并落盘。 */
    if (cfg->power_mode != 1)
    {
        log_i("OTA: force power_mode 0->1 (WiFi always on)");
        cfg->power_mode = 1;
        ctrl->write_config(cfg);
    }
#endif

#ifdef OTA_PROVISION_SSID
    if (cfg->ssid_0.length() == 0)
    {
        cfg->ssid_0 = OTA_PROVISION_SSID;
        cfg->password_0 = OTA_PROVISION_PASS;
        log_i("OTA: provisioned WiFi '%s'", OTA_PROVISION_SSID);
    }
#endif

    if (cfg->ssid_0.length() == 0)
    {
        log_i("OTA service: no WiFi configured, waiting for AP provisioning");
        return;
    }
    strncpy(svc_ssid, cfg->ssid_0.c_str(), sizeof(svc_ssid) - 1);
    strncpy(svc_pass, cfg->password_0.c_str(), sizeof(svc_pass) - 1);
#ifdef OTA_TEST_BAD_SSID
    /* 回滚测试专用:强制连一个不存在的 AP,让新固件"能启动但连不上网"。
     * 只在本地构建宏开启,默认不编译。 */
    strncpy(svc_ssid, OTA_TEST_BAD_SSID, sizeof(svc_ssid) - 1);
    strncpy(svc_pass, "x", sizeof(svc_pass) - 1);
    log_i("OTA: TEST MODE, bad ssid forced");
#endif

    WiFi.mode(WIFI_STA);
    WiFi.begin(svc_ssid, svc_pass);
    log_i("OTA service: connecting '%s'", svc_ssid);
    /* 给 WiFi 3 秒起步,失败也不阻塞开机 */
    for (int i = 0; i < 30 && WiFi.status() != WL_CONNECTED; ++i)
    {
        delay(100);
    }
    if (WiFi.status() == WL_CONNECTED)
    {
        svc_start();
    }
    else
    {
        log_i("OTA service: WiFi pending, will retry in loop");
    }
}

void ota_service_loop(void)
{
    uint32_t now = millis();

#ifdef OTA_TEST_FORCE_ROLLBACK
    /* 回滚机制专用测试:不管 WiFi 状态,启动 12 秒后强制判定"不健康"并回滚。
     * 只在本地构建宏开启,默认不编译。 */
    {
        static uint32_t t_start = 0;
        if (t_start == 0)
        {
            t_start = now;
        }
        if ((now - t_start) > 12000UL)
        {
            log_i("OTA: TEST force rollback now");
            svc_rb_pending = true;
            rb_rollback();
        }
    }
#endif

    /* ---- 回滚守护:新固件 60s 内连上 WiFi 才算健康 ---- */
    if (svc_rb_pending)
    {
        if (WiFi.status() == WL_CONNECTED)
        {
            rb_clear();
        }
        else if ((int32_t)(now - svc_rb_deadline) >= 0)
        {
            log_i("OTA: new firmware unhealthy (no WiFi in 60s)");
            rb_rollback();
        }
    }

    /* ---- 上传停滞看门狗:15s 没有新数据就断开,避免会话卡死 ---- */
    if (svc_uploading && svc_total > 0 &&
        (now - svc_last_data_ms) > 15000UL)
    {
        log_i("OTA: upload stalled -> abort");
        svc_failed = true;
        svc_uploading = false;
        svc_sha_active = false;
        Update.abort();
        svc_server.client().stop();   /* 让任务里的 read 返回 */
    }

    if (svc_ssid[0] == '\0')
    {
        return;
    }

    if (WiFi.status() != WL_CONNECTED)
    {
        if (now - svc_last_retry > OTA_SVC_WIFI_RETRY_MS)
        {
            svc_last_retry = now;
            log_i("OTA service: retry WiFi");
            WiFi.begin(svc_ssid, svc_pass);
        }
    }
    else if (!svc_started)
    {
        svc_start();
    }

    if (svc_started)
    {
        svc_apply_ui();        /* 上传开始后把界面切到 OTA APP */
        ArduinoOTA.handle();
    }

    if (svc_reboot && (int32_t)(now - svc_reboot_at) >= 0)
    {
        log_i("OTA service: restarting");
        delay(120);
        ESP.restart();
    }
}
