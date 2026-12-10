/* Web entry point: state, input, hex field bridge, main loop. */
#include "app.h"
#include "colorize.h"
#include "png_io.h"

#include <emscripten.h>
#include <emscripten/html5.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* web/glue.js */
extern void js_init(void);
extern void js_upload_image(const uint8_t *rgba, int w, int h);
extern void js_hex_set(const char *text);
extern void js_download(const uint8_t *data, int size, const char *filename);

App app;

static float clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }

/* Picker changed HSV: derive RGB, push text to the field (glue skips it
 * while the field is focused). */
static void set_hsv(HSV c)
{
    app.hsv = c;
    RGB8 rgb = hsv_to_rgb8(c);
    char hex[8];
    hex_format(rgb, hex);
    js_hex_set(hex);
    if (rgb.r != app.rgb.r || rgb.g != app.rgb.g || rgb.b != app.rgb.b) {
        app.rgb = rgb;
        app.color_dirty = 1;
    }
    app.dirty = 1;
}

/* Hex field changed RGB: derive HSV keeping hue (s=0) / hue+sat (v=0). */
static void set_rgb(RGB8 c)
{
    app.hsv = rgb8_to_hsv(c, app.hsv);
    app.rgb = c;
    app.color_dirty = 1;
    app.dirty = 1;
}

/* ---- Pointer (called from glue.js; CSS px relative to canvas) ---------- */
static void apply_drag(void)
{
    float fx, fy;
    HSV c = app.hsv;
    if (app.drag == DRAG_SV) {
        ui_hit("SV", app.px, app.py, &fx, &fy);
        c.s = clamp01(fx);
        c.v = 1.0f - clamp01(fy);
        set_hsv(c);
    } else if (app.drag == DRAG_HUE) {
        ui_hit("Hue", app.px, app.py, &fx, &fy);
        c.h = clamp01(fx) * 360.0f;
        set_hsv(c);
    }
}

EMSCRIPTEN_KEEPALIVE void on_pointer(float x, float y, int type)
{
    app.px = x;
    app.py = y;
    app.dirty = 1;

    if (type == 0) { /* down */
        app.down = 1;
        if (ui_hit("SV", x, y, NULL, NULL))          app.drag = DRAG_SV;
        else if (ui_hit("Hue", x, y, NULL, NULL))    app.drag = DRAG_HUE;
        else if (ui_hit("Export", x, y, NULL, NULL)) app.drag = DRAG_EXPORT;
        apply_drag();
    } else if (type == 1) { /* move */
        apply_drag();
    } else { /* up / cancel */
        if (type == 2 && app.drag == DRAG_EXPORT && ui_hit("Export", x, y, NULL, NULL))
            app_export();
        app.down = 0;
        app.drag = DRAG_NONE;
    }
}

/* ---- Hex field bridge ---------------------------------------------------
 * JS writes the field text into hex_buffer(), then calls one of these.
 * C owns the color; JS only gets normalized text back. */
static char hex_text[64];
static char hex_out[8];

EMSCRIPTEN_KEEPALIVE char *hex_buffer(void) { return hex_text; }
EMSCRIPTEN_KEEPALIVE int   hex_buffer_size(void) { return (int)sizeof hex_text; }

/* While typing: apply if valid. Returns 1 if valid. */
EMSCRIPTEN_KEEPALIVE int hex_input(void)
{
    RGB8 c;
    if (!hex_parse(hex_text, &c)) return 0;
    if (c.r != app.rgb.r || c.g != app.rgb.g || c.b != app.rgb.b) set_rgb(c);
    return 1;
}

/* Enter / blur: apply if valid; return the current color as "#RRGGBB"
 * (normalized input, or a revert if invalid). */
EMSCRIPTEN_KEEPALIVE const char *hex_commit(void)
{
    hex_input();
    hex_format(app.rgb, hex_out);
    return hex_out;
}

/* Escape: current color, unchanged. */
EMSCRIPTEN_KEEPALIVE const char *hex_current(void)
{
    hex_format(app.rgb, hex_out);
    return hex_out;
}

/* ---- Export ------------------------------------------------------------ */
void app_export(void)
{
    /* Full-resolution result for the current color, encoded in C. */
    colorize(app.gray, app.eyes, app.out, app.img_w, app.img_h,
             app.rgb.r, app.rgb.g, app.rgb.b);

    size_t size = 0;
    uint8_t *png = png_encode_rgba8(app.out, app.img_w, app.img_h, &size);
    if (!png) {
        fprintf(stderr, "PNG encode failed\n");
        return;
    }

    char name[32];
    snprintf(name, sizeof name, "blueguy_%02x%02x%02x.png", app.rgb.r, app.rgb.g, app.rgb.b);
    js_download(png, (int)size, name); /* JS copies the bytes before returning */
    free(png);
}

/* ---- Main loop --------------------------------------------------------- */
/* Size the backing store to CSS size * devicePixelRatio. Polled each frame:
 * catches window resizes and DPR changes (zoom, moving monitors). */
static void sync_canvas_size(void)
{
    double css_w, css_h;
    emscripten_get_element_css_size("#canvas", &css_w, &css_h);
    double dpr = emscripten_get_device_pixel_ratio();
    int w = (int)lround(css_w * dpr), h = (int)lround(css_h * dpr);
    if (w == app.canvas_w && h == app.canvas_h && dpr == app.dpr) return;
    app.css_w = css_w;
    app.css_h = css_h;
    app.dpr = dpr;
    app.canvas_w = w;
    app.canvas_h = h;
    emscripten_set_canvas_element_size("#canvas", w, h);
    app.dirty = 1;
}

static void frame(void)
{
    sync_canvas_size();

    if (app.color_dirty) {
        colorize(app.gray, app.eyes, app.out, app.img_w, app.img_h,
                 app.rgb.r, app.rgb.g, app.rgb.b);
        js_upload_image(app.out, app.img_w, app.img_h);
        app.color_dirty = 0;
        app.dirty = 1;
    }
    if (app.dirty) {
        app.dirty = 0;
        ui_frame();
    }
}

int main(void)
{
    int ew, eh;
    app.gray = png_load_rgba8("/assets/BlueGuyGrayscale.png", &app.img_w, &app.img_h);
    app.eyes = png_load_rgba8("/assets/BlueGuyEyes.png", &ew, &eh);
    if (!app.gray || !app.eyes || ew != app.img_w || eh != app.img_h) {
        fprintf(stderr, "failed to load assets\n");
        return 1;
    }
    app.out = malloc((size_t)app.img_w * app.img_h * 4);
    app.px = app.py = -1;

    js_init();
    sync_canvas_size();
    ui_init();

    /* Initial color: BlueGuy blue. */
    RGB8 start = { 0x3A, 0x7B, 0xD5 };
    set_rgb(start);
    char hex[8];
    hex_format(start, hex);
    js_hex_set(hex);

    emscripten_set_main_loop(frame, 0, 0); /* 0 fps = requestAnimationFrame */
    return 0;
}
