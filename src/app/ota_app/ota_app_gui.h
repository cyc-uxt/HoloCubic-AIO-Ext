#ifndef OTA_APP_GUI_H
#define OTA_APP_GUI_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* OTA APP 单页 UI:状态 + 百分比 + 进度条 + 地址提示 */
void ota_gui_init(void);
void ota_gui_load(void);
void ota_gui_del(void);

/* state: 状态文字;percent: 0-100,-1 表示未知 */
void ota_gui_update(const char *state, int percent, uint32_t written,
                    uint32_t total, const char *addr, bool wifi_ok);

#ifdef __cplusplus
}
#endif

#endif
