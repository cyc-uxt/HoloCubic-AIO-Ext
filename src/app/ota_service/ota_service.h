#ifndef OTA_SERVICE_H
#define OTA_SERVICE_H

#include "common.h"
#include "sys/interface.h"
#include "sys/app_controller.h"

/* 系统级 OTA 服务:开机即连 WiFi 并监听 :8083,与具体 APP 无关。
 * 这样无论当前在哪个 APP(或主菜单),都可以随时通过 WiFi 升级整机固件。 */
void ota_service_init(AppController *ctrl);
void ota_service_loop(void);

bool ota_service_wifi_ok(void);
const char *ota_service_ip(void);
int ota_service_percent(void);
uint32_t ota_service_written(void);
uint32_t ota_service_total(void);
bool ota_service_uploading(void);
bool ota_service_failed(void);
bool ota_service_done(void);

/* OTA APP 进入/退出时告知服务,用于避免重复强制切页 */
void ota_service_ui_visible(bool visible);

#endif
