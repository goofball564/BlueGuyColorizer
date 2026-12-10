/* Clay layout and a Canvas2D renderer (render commands -> web/glue.js). */
#define CLAY_IMPLEMENTATION
#include "clay.h"

#include "app.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- web/glue.js ------------------------------------------------------- */
/* CSS-px drawing (glue applies the devicePixelRatio transform). */
extern void  js_begin_frame(double dpr, int r, int g, int b);
extern void  js_rect(float x, float y, float w, float h,
                     float r, float g, float b, float a, float radius);
extern void  js_border(float x, float y, float w, float h,
                       float r, float g, float b, float a, float width, float radius);
extern void  js_text(const char *s, int len, float x, float y, float h,
                     int size, int font, float r, float g, float b, float a);
extern void  js_clip(float x, float y, float w, float h);
extern void  js_unclip(void);
extern void  js_draw_sv(float x, float y, float w, float h, float radius,
                        float hue, float s, float v);
extern void  js_draw_hue(float x, float y, float w, float h, float radius, float hue);
extern float js_measure_text(const char *s, int len, int size, int font);
extern void  js_set_cursor(int pointer);
extern void  js_hex_place(float x, float y, float w, float h);
/* Device-px drawing (crisp preview). */
extern void  js_draw_checker(int x, int y, int w, int h, int cell);
extern void  js_draw_image(int x, int y, int w, int h);

/* ---- Theme ------------------------------------------------------------- */
#define COL(r, g, b) ((Clay_Color){ r, g, b, 255 })
static const Clay_Color C_BG      = COL(0x1E, 0x1F, 0x24);
static const Clay_Color C_PANEL   = COL(0x26, 0x28, 0x2E);
static const Clay_Color C_TEXT    = COL(0xE8, 0xE9, 0xED);
static const Clay_Color C_MUTED   = COL(0x9A, 0x9D, 0xA8);
static const Clay_Color C_EDGE    = COL(0x3A, 0x3D, 0x46);
static const Clay_Color C_ACCENT  = COL(0x3D, 0x7E, 0xF0);
static const Clay_Color C_ACCENT2 = COL(0x5A, 0x93, 0xF5);
static const Clay_Color C_ACCENT3 = COL(0x2F, 0x69, 0xD0);

enum { FONT_REGULAR = 0, FONT_SEMIBOLD = 1 };

static Clay_Dimensions measure_text(Clay_StringSlice text, Clay_TextElementConfig *cfg,
                                    void *user)
{
    (void)user;
    float w = js_measure_text(text.chars, text.length, cfg->fontSize, cfg->fontId);
    return (Clay_Dimensions){ w, cfg->lineHeight ? cfg->lineHeight : cfg->fontSize * 1.25f };
}

static void clay_error(Clay_ErrorData e)
{
    fprintf(stderr, "Clay: %.*s\n", (int)e.errorText.length, e.errorText.chars);
}

void ui_init(void)
{
    uint32_t size = Clay_MinMemorySize();
    Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(size, malloc(size));
    Clay_Initialize(arena, (Clay_Dimensions){ (float)app.css_w, (float)app.css_h },
                    (Clay_ErrorHandler){ clay_error, NULL });
    Clay_SetMeasureTextFunction(measure_text, NULL);
}

static Clay_BoundingBox bbox_of(const char *id, int *found)
{
    Clay_ElementData d = Clay_GetElementData(
        Clay_GetElementId((Clay_String){ .length = (int32_t)strlen(id), .chars = id }));
    if (found) *found = d.found;
    return d.boundingBox;
}

/* Hit test against last frame's layout; fx/fy get the position in 0..1. */
int ui_hit(const char *id, float x, float y, float *fx, float *fy)
{
    int found;
    Clay_BoundingBox b = bbox_of(id, &found);
    if (!found || b.width <= 0 || b.height <= 0) return 0;
    if (fx) *fx = (x - b.x) / b.width;
    if (fy) *fy = (y - b.y) / b.height;
    return x >= b.x && x < b.x + b.width && y >= b.y && y < b.y + b.height;
}

/* ---- Layout ------------------------------------------------------------ */
static void layout(void)
{
    const int narrow = app.css_w < 640;
    const Clay_Color sw = { app.rgb.r, app.rgb.g, app.rgb.b, 255 };

    int export_hover = ui_hit("Export", app.px, app.py, NULL, NULL);
    Clay_Color export_bg = (app.drag == DRAG_EXPORT && export_hover) ? C_ACCENT3
                         : export_hover ? C_ACCENT2 : C_ACCENT;

    CLAY({ .id = CLAY_ID("Root"),
           .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                       .layoutDirection = narrow ? CLAY_TOP_TO_BOTTOM : CLAY_LEFT_TO_RIGHT },
           .backgroundColor = C_BG }) {

        CLAY({ .id = CLAY_ID("PreviewArea"),
               .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                           .padding = CLAY_PADDING_ALL(24) } }) {
            CLAY({ .id = CLAY_ID("Preview"),
                   .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) } },
                   .custom = { .customData = (void *)(intptr_t)UI_PREVIEW } }) {}
        }

        CLAY({ .id = CLAY_ID("Panel"),
               .layout = { .sizing = { narrow ? CLAY_SIZING_GROW(0) : CLAY_SIZING_FIXED(300),
                                       narrow ? CLAY_SIZING_FIT(0) : CLAY_SIZING_GROW(0) },
                           .padding = CLAY_PADDING_ALL(24),
                           .childGap = 16,
                           .layoutDirection = CLAY_TOP_TO_BOTTOM },
               .backgroundColor = C_PANEL }) {

            CLAY_TEXT(CLAY_STRING("BlueGuy Colorizer"),
                      CLAY_TEXT_CONFIG({ .fontSize = 18, .fontId = FONT_SEMIBOLD,
                                         .textColor = C_TEXT }));

            CLAY({ .id = CLAY_ID("SV"),
                   .layout = { .sizing = { CLAY_SIZING_GROW(0),
                                           CLAY_SIZING_FIXED(narrow ? 160 : 252) } },
                   .cornerRadius = CLAY_CORNER_RADIUS(6),
                   .custom = { .customData = (void *)(intptr_t)UI_SV } }) {}

            CLAY({ .id = CLAY_ID("Hue"),
                   .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(18) } },
                   .cornerRadius = CLAY_CORNER_RADIUS(9),
                   .custom = { .customData = (void *)(intptr_t)UI_HUE } }) {}

            CLAY({ .id = CLAY_ID("HexRow"),
                   .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                               .childGap = 12,
                               .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } } }) {
                CLAY({ .id = CLAY_ID("Swatch"),
                       .layout = { .sizing = { CLAY_SIZING_FIXED(36), CLAY_SIZING_FIXED(36) } },
                       .backgroundColor = sw,
                       .cornerRadius = CLAY_CORNER_RADIUS(6),
                       .border = { .color = C_EDGE, .width = CLAY_BORDER_OUTSIDE(1) } }) {}
                CLAY_TEXT(CLAY_STRING("Hex"),
                          CLAY_TEXT_CONFIG({ .fontSize = 14, .textColor = C_MUTED }));
                /* Slot for the real <input>; positioned over it by glue.js. */
                CLAY({ .id = CLAY_ID("HexSlot"),
                       .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(36) } } }) {}
            }

            CLAY({ .id = CLAY_ID("Export"),
                   .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(40) },
                               .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER } },
                   .backgroundColor = export_bg,
                   .cornerRadius = CLAY_CORNER_RADIUS(6) }) {
                CLAY_TEXT(CLAY_STRING("Export PNG"),
                          CLAY_TEXT_CONFIG({ .fontSize = 15, .fontId = FONT_SEMIBOLD,
                                             .textColor = COL(0xFF, 0xFF, 0xFF) }));
            }
        }
    }
}

/* ---- Renderer ---------------------------------------------------------- */
static void draw_preview(Clay_BoundingBox b)
{
    /* Work in device px: largest integer scale that fits, centered. */
    const double d = app.dpr;
    double bx = b.x * d, by = b.y * d, bw = b.width * d, bh = b.height * d;
    double s = fmin(bw / app.img_w, bh / app.img_h);
    if (s >= 1.0) s = floor(s);
    if (s <= 0.0) return;
    int iw = (int)lround(app.img_w * s), ih = (int)lround(app.img_h * s);
    int ix = (int)lround(bx + (bw - iw) / 2), iy = (int)lround(by + (bh - ih) / 2);
    js_draw_checker(ix, iy, iw, ih, (int)lround(8 * d));
    js_draw_image(ix, iy, iw, ih);
}

static void render(Clay_RenderCommandArray cmds)
{
    js_begin_frame(app.dpr, (int)C_BG.r, (int)C_BG.g, (int)C_BG.b);

    for (int32_t i = 0; i < cmds.length; i++) {
        Clay_RenderCommand *c = Clay_RenderCommandArray_Get(&cmds, i);
        Clay_BoundingBox b = c->boundingBox;

        switch (c->commandType) {
        case CLAY_RENDER_COMMAND_TYPE_RECTANGLE: {
            Clay_RectangleRenderData *r = &c->renderData.rectangle;
            js_rect(b.x, b.y, b.width, b.height, r->backgroundColor.r, r->backgroundColor.g,
                    r->backgroundColor.b, r->backgroundColor.a, r->cornerRadius.topLeft);
        } break;
        case CLAY_RENDER_COMMAND_TYPE_BORDER: {
            Clay_BorderRenderData *r = &c->renderData.border;
            /* This UI only uses uniform borders. */
            js_border(b.x, b.y, b.width, b.height, r->color.r, r->color.g, r->color.b,
                      r->color.a, r->width.top, r->cornerRadius.topLeft);
        } break;
        case CLAY_RENDER_COMMAND_TYPE_TEXT: {
            Clay_TextRenderData *t = &c->renderData.text;
            js_text(t->stringContents.chars, t->stringContents.length, b.x, b.y, b.height,
                    t->fontSize, t->fontId, t->textColor.r, t->textColor.g, t->textColor.b,
                    t->textColor.a);
        } break;
        case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START:
            js_clip(b.x, b.y, b.width, b.height);
            break;
        case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END:
            js_unclip();
            break;
        case CLAY_RENDER_COMMAND_TYPE_CUSTOM: {
            Clay_CustomRenderData *r = &c->renderData.custom;
            switch ((intptr_t)r->customData) {
            case UI_PREVIEW: draw_preview(b); break;
            case UI_SV:
                js_draw_sv(b.x, b.y, b.width, b.height, r->cornerRadius.topLeft,
                           app.hsv.h, app.hsv.s, app.hsv.v);
                break;
            case UI_HUE:
                js_draw_hue(b.x, b.y, b.width, b.height, r->cornerRadius.topLeft, app.hsv.h);
                break;
            }
        } break;
        default:
            break;
        }
    }
}

void ui_frame(void)
{
    Clay_SetLayoutDimensions((Clay_Dimensions){ (float)app.css_w, (float)app.css_h });
    Clay_SetPointerState((Clay_Vector2){ app.px, app.py }, app.down);

    Clay_BeginLayout();
    layout();
    Clay_RenderCommandArray cmds = Clay_EndLayout();
    render(cmds);

    /* Keep the <input> over its slot (layout is in CSS px already). */
    int found;
    Clay_BoundingBox slot = bbox_of("HexSlot", &found);
    if (found) js_hex_place(slot.x, slot.y, slot.width, slot.height);

    int clickable = app.drag != DRAG_NONE || ui_hit("SV", app.px, app.py, NULL, NULL) ||
                    ui_hit("Hue", app.px, app.py, NULL, NULL) ||
                    ui_hit("Export", app.px, app.py, NULL, NULL);
    js_set_cursor(clickable);
}
