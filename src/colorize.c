#include "colorize.h"

static inline uint8_t to_u8(float v)
{
    if (v <= 0.0f) return 0;
    if (v >= 1.0f) return 255;
    return (uint8_t)(v * 255.0f + 0.5f);
}

static inline float overlay_body(float C, float D, float a)
{
    float f = (D < 0.5f) ? 2.0f * C * D : 1.0f - 2.0f * (1.0f - C) * (1.0f - D);
    return (a * f + (1.0f - a) * (C + D)) / (2.0f - a);
}

void colorize(const uint8_t *gray, const uint8_t *eyes, uint8_t *out,
              int w, int h, uint8_t r, uint8_t g, uint8_t b)
{
    const float C[3] = { r / 255.0f, g / 255.0f, b / 255.0f };
    const int n = w * h;

    for (int i = 0; i < n; i++) {
        const uint8_t *gp = gray + 4 * i;
        uint8_t *op = out + 4 * i;

        float D = gp[0] / 255.0f;
        float a = gp[3] / 255.0f;

        /* Body: overlay of colorized copy onto gray. */
        float A = a * (2.0f - a);
        float col[3];
        for (int c = 0; c < 3; c++)
            col[c] = overlay_body(C[c], D, a);

        /* Eyes: Porter-Duff src-over, straight alpha. */
        float Ae = eyes ? eyes[4 * i + 3] / 255.0f : 0.0f;
        float Ao = Ae + A * (1.0f - Ae);

        if (Ao <= 0.0f) {
            op[0] = op[1] = op[2] = op[3] = 0;
            continue;
        }
        for (int c = 0; c < 3; c++) {
            float Ce = eyes ? eyes[4 * i + c] / 255.0f : 0.0f;
            op[c] = to_u8((Ce * Ae + col[c] * A * (1.0f - Ae)) / Ao);
        }
        op[3] = to_u8(Ao);
    }
}
