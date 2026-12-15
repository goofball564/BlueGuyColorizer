/* Tests for src/screensaver/saver.c (BlueGuy's screensaver state). */
#include "saver.h"
#include "test_util.h"

#define W 1280.0
#define H 720.0
#define EPS 1e-9

/* Visible bounds of a 128x112 image at 3x, in CSS px. */
static const Rect BOX = {6.0, 3.0, 360.0, 330.0};
static const Rgb8 START = {0x1b, 0x97, 0xc0};

static int box_inside(const Saver *s) {
    double l = s->body.x + s->box.x, t = s->body.y + s->box.y;
    return l >= -EPS && t >= -EPS && l + s->box.w <= s->w + EPS && t + s->box.h <= s->h + EPS;
}

static int rgb_eq(Rgb8 a, Rgb8 b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

static void test_start(void) {
    for (uint64_t seed = 1; seed <= 50; seed++) {
        Saver s = {0};
        saver_start(&s, seed, W, H, BOX, START, 195.0);
        CHECK(rgb_eq(s.color, START));
        CHECK(box_inside(&s));
        CHECK_NEAR(s.body.vx * s.body.vx + s.body.vy * s.body.vy, SAVER_SPEED * SAVER_SPEED,
                   1e-6);
        CHECK_NEAR(s.body.vx < 0 ? -s.body.vx : s.body.vx, SAVER_SPEED / sqrt(2.0), 1e-9);
    }
}

/* Every bounce changes the color, the first one at least 60 degrees from the
 * start hue, each later one 60 degrees from the previous; no color change
 * without a bounce. */
static void test_color_changes_only_on_bounce(void) {
    for (uint64_t seed = 1; seed <= 20; seed++) {
        Saver s = {0};
        double start_hue = (double)(seed * 37 % 360);
        saver_start(&s, seed, W, H, BOX, START, start_hue);
        double prev_hue = start_hue;
        int bounces = 0;
        for (int i = 0; i < 20000; i++) {
            Rgb8 before = s.color;
            double bx = s.body.vx, by = s.body.vy;
            int changed = saver_step(&s, 1.0 / 60.0);
            int flipped = bx != s.body.vx || by != s.body.vy;
            CHECK_INT_EQ(changed, flipped);
            if (!changed) {
                CHECK(rgb_eq(before, s.color));
                continue;
            }
            bounces++;
            double h, sat, v;
            color_rgb8_to_hsv(s.color, &h, &sat, &v);
            /* Quantization moves the hue a little: allow 1 degree. */
            CHECK(color_hue_distance(h, prev_hue) >= COLOR_MIN_HUE_DIST - 1.0);
            CHECK(sat >= COLOR_MIN_SAT - 0.01 && v >= COLOR_MIN_VAL - 0.01);
            prev_hue = s.picker.prev_hue;
            CHECK(box_inside(&s));
        }
        CHECK(bounces > 10);
    }
}

/* Gray start color: the hue passed in (the colorizer's retained hue) is the
 * one avoided, not gray's meaningless 0. */
static void test_gray_start_uses_given_hue(void) {
    Rgb8 gray = {128, 128, 128};
    for (uint64_t seed = 1; seed <= 30; seed++) {
        Saver s = {0};
        saver_start(&s, seed, 500.0, 400.0, BOX, gray, 120.0);
        int bounced = 0;
        for (int i = 0; i < 1000 && !bounced; i++) {
            bounced = saver_step(&s, 0.1);
        }
        CHECK(bounced);
        double h, sat, v;
        color_rgb8_to_hsv(s.color, &h, &sat, &v);
        CHECK(color_hue_distance(h, 120.0) >= COLOR_MIN_HUE_DIST - 1.0);
    }
}

static void test_resize_clamps_and_carries_on(void) {
    Saver s = {0};
    saver_start(&s, 7, W, H, BOX, START, 195.0);
    s.body.x = 800.0;
    s.body.y = 300.0;
    double vx = s.body.vx, vy = s.body.vy;
    /* Smaller window and a smaller scale (2x instead of 3x). */
    Rect small = {4.0, 2.0, 240.0, 220.0};
    saver_resize(&s, 640.0, 360.0, small);
    CHECK(box_inside(&s));
    CHECK_NEAR(s.body.x, 640.0 - 240.0 - 4.0, EPS);
    CHECK_NEAR(s.body.y, 360.0 - 220.0 - 2.0, EPS);
    CHECK_NEAR(s.body.vx, vx, 0.0);
    CHECK_NEAR(s.body.vy, vy, 0.0);
    /* Inside already: unchanged. */
    s.body.x = 50.0;
    s.body.y = 40.0;
    saver_resize(&s, 640.0, 360.0, small);
    CHECK_NEAR(s.body.x, 50.0, 0.0);
    CHECK_NEAR(s.body.y, 40.0, 0.0);
}

/* Viewport smaller than BlueGuy: pinned, never bounces, no crash. Zero size
 * (hidden) does nothing. */
static void test_tiny_viewport(void) {
    Saver s = {0};
    saver_start(&s, 3, 100.0, 80.0, BOX, START, 195.0);
    for (int i = 0; i < 100; i++) {
        CHECK_INT_EQ(saver_step(&s, 0.1), 0);
    }
    CHECK_NEAR(s.body.x, -BOX.x, EPS);
    CHECK_NEAR(s.body.y, -BOX.y, EPS);
    saver_resize(&s, 0.0, 0.0, BOX);
    CHECK_INT_EQ(saver_step(&s, 0.1), 0);
}

static void test_not_started(void) {
    Saver s = {0};
    s.w = W;
    s.h = H;
    s.box = BOX;
    CHECK_INT_EQ(saver_step(&s, 0.1), 0);
    saver_resize(&s, 10.0, 10.0, BOX);
    CHECK_NEAR(s.body.x, 0.0, 0.0);
}

int main(void) {
    RUN(test_start);
    RUN(test_color_changes_only_on_bounce);
    RUN(test_gray_start_uses_given_hue);
    RUN(test_resize_clamps_and_carries_on);
    RUN(test_tiny_viewport);
    RUN(test_not_started);
    return TEST_EXIT();
}
