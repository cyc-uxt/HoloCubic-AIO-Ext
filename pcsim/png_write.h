#ifndef PCSIM_PNG_WRITE_H
#define PCSIM_PNG_WRITE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /* Write an RGBA PNG from a 32-bit ARGB8888 pixel buffer (0xAARRGGBB, as
     * produced by SDL_PIXELFORMAT_ARGB8888). The alpha channel is forced to
     * 255 so the resulting screenshot is always fully opaque. */
    int png_write_argb8888(const char *path, const uint32_t *argb,
                           int width, int height);

#ifdef __cplusplus
}
#endif

#endif
