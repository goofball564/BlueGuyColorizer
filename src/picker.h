#ifndef BLUEGUY_PICKER_H
#define BLUEGUY_PICKER_H

#include <stdbool.h>
#include <stdint.h>

typedef struct { float h, s, v; } HSV;   /* h in [0,360), s,v in [0,1] */
typedef struct { uint8_t r, g, b; } RGB8;

/* Parse "#RRGGBB", "RRGGBB", "#RGB", "RGB"; case-insensitive, surrounding
 * whitespace ignored. Returns false if invalid. */
bool hex_parse(const char *text, RGB8 *out);

/* Write uppercase "#RRGGBB" (buf must hold 8 bytes). */
void hex_format(RGB8 c, char buf[8]);

RGB8 hsv_to_rgb8(HSV c);

/* Convert to HSV, keeping prev.h when saturation is 0 and prev.h/prev.s
 * when value is 0, so the picker doesn't jump. */
HSV rgb8_to_hsv(RGB8 c, HSV prev);

#endif
