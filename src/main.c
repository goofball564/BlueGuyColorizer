/* WebAssembly interface. Pure functions of the color: no UI state lives here.
 * The current color is owned by web/app.js. */
#include "colorize.h"
#include "png_io.h"

#include <emscripten.h>
#include <stdio.h>
#include <stdlib.h>

static uint8_t *gray, *eyes, *out;
static int img_w, img_h;

static uint8_t *png;
static int png_size;

/* Load the embedded assets and allocate the output buffer (once).
 * Returns the w*h RGBA8 output buffer, or NULL on failure. */
EMSCRIPTEN_KEEPALIVE uint8_t *bg_init(void)
{
    if (out) return out;
    int ew, eh;
    gray = png_load_rgba8("/assets/BlueGuyGrayscale.png", &img_w, &img_h);
    eyes = png_load_rgba8("/assets/BlueGuyEyes.png", &ew, &eh);
    if (!gray || !eyes || ew != img_w || eh != img_h) {
        fprintf(stderr, "failed to load assets\n");
        return NULL;
    }
    out = malloc((size_t)img_w * img_h * 4);
    return out;
}

EMSCRIPTEN_KEEPALIVE int bg_width(void) { return img_w; }
EMSCRIPTEN_KEEPALIVE int bg_height(void) { return img_h; }

/* Fill the output buffer for the given color. */
EMSCRIPTEN_KEEPALIVE void bg_colorize(int r, int g, int b)
{
    colorize(gray, eyes, out, img_w, img_h, (uint8_t)r, (uint8_t)g, (uint8_t)b);
}

/* Encode the full-resolution result for the given color as PNG. Returns a
 * pointer valid until the next call (length via bg_png_size), or NULL.
 * May grow wasm memory: callers must re-create their heap views afterwards. */
EMSCRIPTEN_KEEPALIVE uint8_t *bg_png(int r, int g, int b)
{
    free(png);
    png = NULL;
    png_size = 0;

    bg_colorize(r, g, b);
    size_t size = 0;
    png = png_encode_rgba8(out, img_w, img_h, &size);
    if (png) png_size = (int)size;
    else fprintf(stderr, "PNG encode failed\n");
    return png;
}

EMSCRIPTEN_KEEPALIVE int bg_png_size(void) { return png_size; }
