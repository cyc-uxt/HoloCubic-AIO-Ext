#ifndef DEEPSEEK_GUI_H
#define DEEPSEEK_GUI_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "lvgl.h"
#include "deepseek_state.h"

    void deepseek_gui_init(void);
    void deepseek_gui_load(void);
    void deepseek_gui_del(void);
    void deepseek_gui_set_page(uint8_t page);
    void deepseek_gui_ball_scale(int direction);
    void deepseek_gui_ball(int direction);
    void deepseek_gui_hud_show(void);
    void deepseek_gui_hud_hide(void);
    void deepseek_gui_update(const DeepSeekState *state, bool wifi_ok,
                             const char *ip);

#ifdef __cplusplus
} /* extern "C" */
#endif

#ifdef __cplusplus
extern "C"
{
#endif

#include "lvgl.h"
    extern const lv_img_dsc_t app_deepseek;

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif
