/* Unit tests for hex parsing and HSV conversion. */
#include "picker.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond, ...) do { \
    if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
                   printf(__VA_ARGS__); printf("\n"); } } while (0)

static void parse_ok(const char *s, uint8_t r, uint8_t g, uint8_t b)
{
    RGB8 c = { 1, 2, 3 };
    bool ok = hex_parse(s, &c);
    CHECK(ok && c.r == r && c.g == g && c.b == b,
          "hex_parse(\"%s\") -> %d %02X%02X%02X", s, ok, c.r, c.g, c.b);
}

static void parse_bad(const char *s)
{
    RGB8 c;
    CHECK(!hex_parse(s, &c), "hex_parse(\"%s\") should fail", s);
}

static int feq(float a, float b) { return fabsf(a - b) < 1e-3f; }

int main(void)
{
    parse_ok("#FF8800", 0xFF, 0x88, 0x00);
    parse_ok("ff8800", 0xFF, 0x88, 0x00);
    parse_ok("#f80", 0xFF, 0x88, 0x00);
    parse_ok("F80", 0xFF, 0x88, 0x00);
    parse_ok("  #aBc123 \t", 0xAB, 0xC1, 0x23);
    parse_ok(" abc ", 0xAA, 0xBB, 0xCC);
    parse_bad("");
    parse_bad("#");
    parse_bad("#12");
    parse_bad("#1234");
    parse_bad("#12345");
    parse_bad("#1234567");
    parse_bad("#GG0000");
    parse_bad("##FFF");
    parse_bad("# FFF");
    parse_bad("FF 000");

    char buf[8];
    hex_format((RGB8){ 0xAB, 0x0C, 0xFF }, buf);
    CHECK(strcmp(buf, "#AB0CFF") == 0, "hex_format -> %s", buf);

    /* Round-trip every primary/secondary and a few others through HSV. */
    const RGB8 samples[] = {
        { 255, 0, 0 }, { 0, 255, 0 }, { 0, 0, 255 }, { 255, 255, 0 },
        { 0, 255, 255 }, { 255, 0, 255 }, { 18, 52, 86 }, { 200, 100, 50 },
        { 1, 2, 3 }, { 254, 253, 1 },
    };
    HSV zero = { 0, 0, 0 };
    for (size_t i = 0; i < sizeof samples / sizeof samples[0]; i++) {
        RGB8 c = samples[i];
        RGB8 back = hsv_to_rgb8(rgb8_to_hsv(c, zero));
        CHECK(back.r == c.r && back.g == c.g && back.b == c.b,
              "round trip %02X%02X%02X -> %02X%02X%02X",
              c.r, c.g, c.b, back.r, back.g, back.b);
    }

    HSV red = rgb8_to_hsv((RGB8){ 255, 0, 0 }, zero);
    CHECK(feq(red.h, 0) && feq(red.s, 1) && feq(red.v, 1), "red hsv");
    HSV cyan = rgb8_to_hsv((RGB8){ 0, 255, 255 }, zero);
    CHECK(feq(cyan.h, 180), "cyan hue %f", cyan.h);

    /* Gray keeps hue, takes s=0 and its value. */
    HSV prev = { 210.0f, 0.7f, 0.4f };
    HSV gray = rgb8_to_hsv((RGB8){ 128, 128, 128 }, prev);
    CHECK(feq(gray.h, 210) && feq(gray.s, 0) && feq(gray.v, 128 / 255.0f),
          "gray -> %f %f %f", gray.h, gray.s, gray.v);
    HSV white = rgb8_to_hsv((RGB8){ 255, 255, 255 }, prev);
    CHECK(feq(white.h, 210) && feq(white.s, 0) && feq(white.v, 1), "white");

    /* Black keeps hue and saturation. */
    HSV black = rgb8_to_hsv((RGB8){ 0, 0, 0 }, prev);
    CHECK(feq(black.h, 210) && feq(black.s, 0.7f) && feq(black.v, 0),
          "black -> %f %f %f", black.h, black.s, black.v);

    printf(failures ? "%d FAILED\n" : "ALL PASSED\n", failures);
    return failures != 0;
}
