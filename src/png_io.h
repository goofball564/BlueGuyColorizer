#ifndef BLUEGUY_PNG_IO_H
#define BLUEGUY_PNG_IO_H

#include <stddef.h>
#include <stdint.h>

/* Decode a PNG to straight RGBA8 with libspng. No gamma/ICC conversion.
 * Returns malloc'd pixels (caller frees) or NULL on error. */
uint8_t *png_decode_rgba8(const uint8_t *data, size_t size, int *w, int *h);

/* Read and decode a PNG file. */
uint8_t *png_load_rgba8(const char *path, int *w, int *h);

/* Encode RGBA8 pixels as PNG. Returns malloc'd buffer (caller frees)
 * and sets *out_size, or NULL on error. */
uint8_t *png_encode_rgba8(const uint8_t *pixels, int w, int h, size_t *out_size);

#endif
