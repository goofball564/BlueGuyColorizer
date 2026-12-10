#include "picker.h"

#include <ctype.h>
#include <math.h>
#include <string.h>

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    c = (char)tolower((unsigned char)c);
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

bool hex_parse(const char *text, RGB8 *out)
{
    if (!text) return false;
    while (isspace((unsigned char)*text)) text++;
    size_t n = strlen(text);
    while (n > 0 && isspace((unsigned char)text[n - 1])) n--;
    if (n > 0 && text[0] == '#') { text++; n--; }

    int d[6];
    if (n != 3 && n != 6) return false;
    for (size_t i = 0; i < n; i++)
        if ((d[i] = hexval(text[i])) < 0) return false;

    if (n == 3) {
        out->r = (uint8_t)(d[0] * 17);
        out->g = (uint8_t)(d[1] * 17);
        out->b = (uint8_t)(d[2] * 17);
    } else {
        out->r = (uint8_t)(d[0] * 16 + d[1]);
        out->g = (uint8_t)(d[2] * 16 + d[3]);
        out->b = (uint8_t)(d[4] * 16 + d[5]);
    }
    return true;
}

void hex_format(RGB8 c, char buf[8])
{
    static const char digits[] = "0123456789ABCDEF";
    const uint8_t v[3] = { c.r, c.g, c.b };
    buf[0] = '#';
    for (int i = 0; i < 3; i++) {
        buf[1 + 2 * i] = digits[v[i] >> 4];
        buf[2 + 2 * i] = digits[v[i] & 15];
    }
    buf[7] = '\0';
}

static uint8_t u8(float v)
{
    v = v * 255.0f + 0.5f;
    return v <= 0.0f ? 0 : v >= 255.0f ? 255 : (uint8_t)v;
}

RGB8 hsv_to_rgb8(HSV c)
{
    float h = fmodf(c.h, 360.0f);
    if (h < 0.0f) h += 360.0f;
    h /= 60.0f;
    int i = (int)h % 6;
    float f = h - floorf(h);
    float p = c.v * (1.0f - c.s);
    float q = c.v * (1.0f - c.s * f);
    float t = c.v * (1.0f - c.s * (1.0f - f));
    float r, g, b;
    switch (i) {
    case 0:  r = c.v; g = t;   b = p;   break;
    case 1:  r = q;   g = c.v; b = p;   break;
    case 2:  r = p;   g = c.v; b = t;   break;
    case 3:  r = p;   g = q;   b = c.v; break;
    case 4:  r = t;   g = p;   b = c.v; break;
    default: r = c.v; g = p;   b = q;   break;
    }
    return (RGB8){ u8(r), u8(g), u8(b) };
}

HSV rgb8_to_hsv(RGB8 c, HSV prev)
{
    float r = c.r / 255.0f, g = c.g / 255.0f, b = c.b / 255.0f;
    float mx = fmaxf(r, fmaxf(g, b));
    float mn = fminf(r, fminf(g, b));
    float d = mx - mn;

    HSV o = { prev.h, 0.0f, mx };
    if (mx <= 0.0f) {           /* black: keep hue and saturation */
        o.s = prev.s;
        return o;
    }
    o.s = d / mx;
    if (d <= 0.0f) return o;    /* gray/white: keep hue */

    float h;
    if (mx == r)      h = (g - b) / d;
    else if (mx == g) h = (b - r) / d + 2.0f;
    else              h = (r - g) / d + 4.0f;
    h *= 60.0f;
    if (h < 0.0f) h += 360.0f;
    o.h = h;
    return o;
}
