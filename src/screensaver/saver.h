/* Screensaver state: BlueGuy's motion and color. Modeled on emote-screensaver's
 * app.c, minus emote switching. Pure C (no Emscripten); the wasm wrappers are
 * in src/screensaver_wasm.c, and JS does timing, drawing and the DOM.
 * All coordinates are CSS pixels; the body's (x, y) is the top-left of the
 * full 128x112 image, and the box is the visible pixels' bounds inside it. */
#ifndef BLUEGUY_SAVER_H
#define BLUEGUY_SAVER_H

#include <stdint.h>

#include "color.h"
#include "physics.h"
#include "rng.h"

/* Diagonal speed, CSS px per second (about 106 px/s on each axis). */
#define SAVER_SPEED 150.0

typedef struct Saver {
    Rng rng;
    Body body;
    Rect box;
    double w, h; /* bounds */
    ColorPicker picker;
    Rgb8 color; /* what to draw now */
    int started;
} Saver;

/* Random position and diagonal (physics_init), starting in `start`. The first
 * bounce's color is at least 60 degrees from start_hue (the colorizer's hue,
 * which it keeps even for grays). */
void saver_start(Saver *s, uint64_t seed, double w, double h, Rect box, Rgb8 start,
                 double start_hue);

/* New bounds and/or box (scale change); the body is pulled back inside, and
 * position and velocity carry on. */
void saver_resize(Saver *s, double w, double h, Rect box);

/* Advance by dt seconds (clamped by physics_step). On a bounce, picks the next
 * color and returns 1; otherwise returns 0. */
int saver_step(Saver *s, double dt);

#endif
