#ifndef PCSIM_DS_STATE_STUB_H
#define PCSIM_DS_STATE_STUB_H

#include "deepseek_state.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /* Fill a representative DeepSeekState for the PC simulator:
     *   balance 11.78 CNY (1178 cents), granted 2.50, topped 9.28
     *   today 3.38 CNY / 79.5M tokens / 143 calls, cache hit 99.6 %
     *   peak window, next switch in 46 s, rates 0.02 / 1 / 4 CNY per M
     *   model "deepseek-flash", 2 days of history, valid + balance present
     */
    void ds_pcsim_fill_state(DeepSeekState *state);

#ifdef __cplusplus
}
#endif

#endif
