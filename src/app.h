#ifndef BLUEGUY_APP_H
#define BLUEGUY_APP_H

#include "picker.h"

#include <stdint.h>

/* What a Clay custom element draws (stored in .custom.customData). */
enum { UI_PREVIEW = 1, UI_SV, UI_HUE };

/* What the pointer is dragging / pressing. */
enum { DRAG_NONE = 0, DRAG_SV, DRAG_HUE, DRAG_EXPORT };

typedef struct {
    /* Images (RGBA8, straight alpha). */
    uint8_t *gray, *eyes, *out;
    int img_w, img_h;

    /* Color state: C owns it. rgb is what gets rendered; hsv drives the picker. */
    HSV hsv;
    RGB8 rgb;
    int color_dirty;

    /* Canvas: layout in CSS px; backing store in device px. */
    double css_w, css_h, dpr;
    int canvas_w, canvas_h;

    /* Pointer, CSS px. */
    float px, py;
    int down, drag;
    int dirty; /* needs relayout + redraw */
} App;

extern App app;

/* ui.c */
void ui_init(void);
void ui_frame(void);                       /* layout + render */
int  ui_hit(const char *id, float x, float y, float *fx, float *fy);

/* main.c */
void app_export(void);

#endif
