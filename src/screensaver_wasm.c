/* WebAssembly interface for the screensaver (web/screensaver.js). Thin
 * wrappers around one Saver: C does motion and color choice; JS does timing,
 * drawing and the DOM. No colorizer UI state lives here. */
#include "saver.h"

#include <emscripten.h>
#include <stdint.h>
#include <time.h>

static Saver saver;

static Rect rect(double x, double y, double w, double h) {
    Rect r = {x, y, w, h};
    return r;
}

/* Bounds (w, h) and collision box (bx, by, bw, bh) in CSS px; start color
 * (r, g, b) and the hue the first bounce must move away from. The RNG is
 * seeded from time, like emote-screensaver's main_web.c. */
EMSCRIPTEN_KEEPALIVE void bg_ss_start(double w, double h, double bx, double by, double bw,
                                      double bh, int r, int g, int b, double hue)
{
    uint64_t seed = (uint64_t)time(NULL) ^ (uint64_t)(emscripten_get_now() * 1000.0);
    Rgb8 start = {(uint8_t)r, (uint8_t)g, (uint8_t)b};
    saver_start(&saver, seed, w, h, rect(bx, by, bw, bh), start, hue);
}

EMSCRIPTEN_KEEPALIVE void bg_ss_resize(double w, double h, double bx, double by, double bw,
                                       double bh)
{
    saver_resize(&saver, w, h, rect(bx, by, bw, bh));
}

/* Returns 1 if the color changed (a bounce), else 0. */
EMSCRIPTEN_KEEPALIVE int bg_ss_step(double dt) { return saver_step(&saver, dt); }

EMSCRIPTEN_KEEPALIVE double bg_ss_x(void) { return saver.body.x; }
EMSCRIPTEN_KEEPALIVE double bg_ss_y(void) { return saver.body.y; }

/* Current color as 0xRRGGBB. */
EMSCRIPTEN_KEEPALIVE int bg_ss_rgb(void)
{
    return (saver.color.r << 16) | (saver.color.g << 8) | saver.color.b;
}
