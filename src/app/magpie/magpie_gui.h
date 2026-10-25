#ifndef MAGPIE_GUI_H
#define MAGPIE_GUI_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "lvgl.h"
#include "magpie_state.h"

    void magpie_gui_init(void);
    void magpie_gui_load(void);
    void magpie_gui_del(void);
    void magpie_gui_set_page(uint8_t page);
    void magpie_gui_update(const MagpieState *state, uint32_t age_s,
                           bool wifi_ok, const char *ip);

#ifdef __cplusplus
} /* extern "C" */
#endif

#ifdef __cplusplus
extern "C"
{
#endif

#include "lvgl.h"
    extern const lv_img_dsc_t app_magpie;

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif
