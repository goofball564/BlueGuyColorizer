#ifndef BLUEGUY_COLORIZE_H
#define BLUEGUY_COLORIZE_H

#include <stdint.h>

/*
 * Recolor BlueGuy. Pure C, no dependencies.
 *
 * gray : w*h RGBA8 grayscale body (R channel used as D, A as alpha)
 * eyes : w*h RGBA8 overlay composited src-over on top (may be NULL)
 * out  : w*h RGBA8 result (straight, non-premultiplied alpha)
 * r,g,b: picked color
 *
 * Reproduces ImageMagick: Colorize(color,100%) copy, Overlay onto gray,
 * then eyes src-over. Plain sRGB values, no linearization.
 */
void colorize(const uint8_t *gray, const uint8_t *eyes, uint8_t *out,
              int w, int h, uint8_t r, uint8_t g, uint8_t b);

#endif
