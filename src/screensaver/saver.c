#include "saver.h"

#include <stddef.h>

void saver_start(Saver *s, uint64_t seed, double w, double h, Rect box, Rgb8 start,
                 double start_hue) {
    rng_seed(&s->rng, seed);
    s->w = w;
    s->h = h;
    s->box = box;
    physics_init(&s->body, box, w, h, SAVER_SPEED, &s->rng);

    /* Black has no hue to avoid. Seed "previous hue" with the start color's,
     * so the first bounce is a visible change too. */
    Rgb8 black = {0, 0, 0};
    color_picker_init(&s->picker, black);
    s->picker.have_prev = 1;
    s->picker.prev_hue = start_hue;
    s->color = start;
    s->started = 1;
}

void saver_resize(Saver *s, double w, double h, Rect box) {
    s->w = w;
    s->h = h;
    s->box = box;
    if (s->started && w > 0.0 && h > 0.0) {
        physics_clamp(&s->body, box, w, h);
    }
}

int saver_step(Saver *s, double dt) {
    if (!s->started || !(s->w > 0.0) || !(s->h > 0.0)) {
        return 0;
    }
    if (physics_step(&s->body, s->box, s->w, s->h, dt, NULL, NULL)) {
        s->color = color_pick(&s->picker, &s->rng).rgb;
        return 1;
    }
    return 0;
}
