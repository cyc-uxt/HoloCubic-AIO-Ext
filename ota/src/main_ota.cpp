/* OTA 试验固件入口(仅 ota/platformio_ota.ini 环境编译,不进仓库)。
 *
 * 功能:
 *   - WiFi STA 连接(与设备常用凭据一致的 SSID/密码可在编译期覆盖)
 *   - ArduinoOTA:支持 pio run -t upload --upload-port <IP> 方式网络烧录
 *   - HTTPUpdateServer(经典 /update 页):PC 端直接 POST firmware.bin 即可升级
 *     curl -F "firmware=@firmware.bin" http://<ip>:8083/update
 *
 * 分区:ota/FLASH_OTA_8MB.csv(app0/app1 双 3.25MB),首次须 USB 刷入。
 */
#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <WebServer.h>
#include <HTTPUpdateServer.h>
#include <ESPmDNS.h>

#ifndef OTA_WIFI_SSID
#define OTA_WIFI_SSID "your-ssid"
#endif
#ifndef OTA_WIFI_PASS
#define OTA_WIFI_PASS "your-password"
#endif
#define OTA_HTTP_PORT 8083
#define OTA_HOSTNAME "holocubic"

static WebServer http(OTA_HTTP_PORT);
static HTTPUpdateServer httpUpdater;

static void wifi_connect(void)
{
    WiFi.mode(WIFI_STA);
    WiFi.begin(OTA_WIFI_SSID, OTA_WIFI_PASS);
    Serial.printf("[ota] connecting to %s", OTA_WIFI_SSID);
    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 20000UL)
    {
        delay(200);
        Serial.print('.');
    }
    if (WiFi.status() == WL_CONNECTED)
    {
        Serial.printf("\n[ota] IP %s\n", WiFi.localIP().toString().c_str());
    }
    else
    {
        Serial.println("\n[ota] wifi failed; OTA waiting on retry loop");
    }
}

void setup(void)
{
    Serial.begin(115200);
    wifi_connect();

    ArduinoOTA.setHostname(OTA_HOSTNAME);
    ArduinoOTA.begin();

    if (MDNS.begin(OTA_HOSTNAME))
    {
        MDNS.addService("http", "tcp", OTA_HTTP_PORT);
    }

    /* 经典 web-updates 页,任何浏览器皆可:GET 展示表单,POST 收 bin */
    httpUpdater.setup(&http, "/update");
    http.on("/", HTTP_GET, []() {
        String ip = WiFi.localIP().toString();
        http.send(200, "text/plain",
                  "HoloCubic OTA bridge\n"
                  "Upload: POST /update (multipart) or /firmware (raw)\n"
                  "Ping:   GET /ping\n");
    });
    /* PC 脚本用的原始 bin 直传:POST body 即固件流 */
    http.on("/firmware", HTTP_POST,
            []() { http.send(200, "text/plain", "OK"); },
            []() {
                HTTPUpload &up = http.upload();
                static bool started = false;
                if (up.status == UPLOAD_FILE_START)
                {
                    started = true;
                    Serial.printf("[ota] update begin: %s\n", up.filename.c_str());
                    if (!Update.begin(UPDATE_SIZE_UNKNOWN))
                    {
                        Serial.println("[ota] Update.begin failed");
                    }
                }
                else if (started && up.status == UPLOAD_FILE_WRITE)
                {
                    size_t n = Update.write(up.buf, up.currentSize);
                    if (n != up.currentSize)
                    {
                        Serial.println("[ota] write mismatch");
                    }
                }
                else if (started && up.status == UPLOAD_FILE_END)
                {
                    bool ok = Update.end(true);
                    Serial.printf("[ota] end: %s, %u bytes\n",
                                  ok ? "OK" : "FAIL", up.totalSize);
                    if (!ok)
                    {
                        Update.printError(Serial);
                    }
                }
                else if (started && up.status == UPLOAD_FILE_ABORTED)
                {
                    Serial.println("[ota] aborted");
                    Update.end();
                }
            });
    http.begin();

    Serial.println("[ota] ready (ArduinoOTA + :8083/update)");
}

void loop(void)
{
    ArduinoOTA.handle();
    http.handleClient();
    if (WiFi.status() != WL_CONNECTED)
    {
        static uint32_t last = 0;
        if (millis() - last > 5000UL)
        {
            last = millis();
            wifi_connect();
        }
    }
    delay(2);
}
