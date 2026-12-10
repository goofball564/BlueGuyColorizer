#include "png_io.h"

#include <spng.h>
#include <stdio.h>
#include <stdlib.h>

uint8_t *png_decode_rgba8(const uint8_t *data, size_t size, int *w, int *h)
{
    spng_ctx *ctx = spng_ctx_new(0);
    if (!ctx) return NULL;

    uint8_t *pixels = NULL;
    struct spng_ihdr ihdr;
    size_t len;

    if (spng_set_png_buffer(ctx, data, size)) goto fail;
    if (spng_get_ihdr(ctx, &ihdr)) goto fail;
    if (spng_decoded_image_size(ctx, SPNG_FMT_RGBA8, &len)) goto fail;

    pixels = malloc(len);
    if (!pixels) goto fail;

    /* flags = 0: no gamma correction; ICC/gAMA/sRGB chunks are ignored. */
    if (spng_decode_image(ctx, pixels, len, SPNG_FMT_RGBA8, 0)) goto fail;

    *w = (int)ihdr.width;
    *h = (int)ihdr.height;
    spng_ctx_free(ctx);
    return pixels;

fail:
    free(pixels);
    spng_ctx_free(ctx);
    return NULL;
}

uint8_t *png_load_rgba8(const char *path, int *w, int *h)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;

    uint8_t *buf = NULL, *pixels = NULL;
    long size;

    if (fseek(f, 0, SEEK_END) || (size = ftell(f)) <= 0 || fseek(f, 0, SEEK_SET))
        goto done;
    buf = malloc((size_t)size);
    if (!buf || fread(buf, 1, (size_t)size, f) != (size_t)size) goto done;

    pixels = png_decode_rgba8(buf, (size_t)size, w, h);

done:
    free(buf);
    fclose(f);
    return pixels;
}

uint8_t *png_encode_rgba8(const uint8_t *pixels, int w, int h, size_t *out_size)
{
    spng_ctx *ctx = spng_ctx_new(SPNG_CTX_ENCODER);
    if (!ctx) return NULL;

    uint8_t *out = NULL;
    struct spng_ihdr ihdr = {
        .width = (uint32_t)w,
        .height = (uint32_t)h,
        .bit_depth = 8,
        .color_type = SPNG_COLOR_TYPE_TRUECOLOR_ALPHA,
    };
    int err = 0;

    if (spng_set_option(ctx, SPNG_ENCODE_TO_BUFFER, 1)) goto done;
    if (spng_set_ihdr(ctx, &ihdr)) goto done;
    if (spng_encode_image(ctx, pixels, (size_t)w * h * 4, SPNG_FMT_PNG,
                          SPNG_ENCODE_FINALIZE))
        goto done;

    out = spng_get_png_buffer(ctx, out_size, &err);
    if (err) { free(out); out = NULL; }

done:
    spng_ctx_free(ctx);
    return out;
}
