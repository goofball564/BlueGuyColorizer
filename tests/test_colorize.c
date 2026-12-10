/* Native reference test: colorize() must match Magick.NET outputs within ±1. */
#include "colorize.h"
#include "png_io.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef SOURCE_DIR
#define SOURCE_DIR "."
#endif

#define TOLERANCE 1

typedef struct {
    const char *file;
    uint8_t r, g, b;
} RefCase;

static const RefCase cases[] = {
    { "WhiteGuy.png",   0xFF, 0xFF, 0xFF },
    { "RedGuy.png",     0xFF, 0x00, 0x00 },
    { "GreenGuy.png",   0x00, 0xFF, 0x00 },
    { "MagentaGuy.png", 0xFF, 0x00, 0xFF },
};

static uint8_t *load(const char *rel, int *w, int *h)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", SOURCE_DIR, rel);
    uint8_t *p = png_load_rgba8(path, w, h);
    if (!p) fprintf(stderr, "failed to load %s\n", path);
    return p;
}

int main(void)
{
    int gw, gh, ew, eh;
    uint8_t *gray = load("assets/BlueGuyGrayscale.png", &gw, &gh);
    uint8_t *eyes = load("assets/BlueGuyEyes.png", &ew, &eh);
    if (!gray || !eyes) return 1;
    if (gw != ew || gh != eh) {
        fprintf(stderr, "asset size mismatch: %dx%d vs %dx%d\n", gw, gh, ew, eh);
        return 1;
    }

    const int n = gw * gh;
    uint8_t *out = malloc((size_t)n * 4);
    int failed = 0;

    for (size_t k = 0; k < sizeof cases / sizeof cases[0]; k++) {
        const RefCase *tc = &cases[k];
        char rel[256];
        snprintf(rel, sizeof rel, "tests/reference/%s", tc->file);

        int rw, rh;
        uint8_t *ref = load(rel, &rw, &rh);
        if (!ref) { failed = 1; continue; }
        if (rw != gw || rh != gh) {
            fprintf(stderr, "%s: size %dx%d, expected %dx%d\n", tc->file, rw, rh, gw, gh);
            free(ref); failed = 1; continue;
        }

        colorize(gray, eyes, out, gw, gh, tc->r, tc->g, tc->b);

        int maxerr[4] = { 0 }, bad = 0, shown = 0;
        for (int i = 0; i < n; i++) {
            int pix_bad = 0;
            for (int c = 0; c < 4; c++) {
                int d = abs((int)out[4 * i + c] - (int)ref[4 * i + c]);
                if (d > maxerr[c]) maxerr[c] = d;
                if (d > TOLERANCE) pix_bad = 1;
            }
            if (pix_bad) {
                bad++;
                if (shown++ < 5) {
                    const uint8_t *o = out + 4 * i, *r = ref + 4 * i, *g = gray + 4 * i;
                    fprintf(stderr,
                            "  (%3d,%3d) gray=%3d/a%3d got %3d,%3d,%3d,%3d want %3d,%3d,%3d,%3d\n",
                            i % gw, i / gw, g[0], g[3],
                            o[0], o[1], o[2], o[3], r[0], r[1], r[2], r[3]);
                }
            }
        }

        printf("%-15s #%02X%02X%02X  max err R%d G%d B%d A%d  mismatches %d/%d  %s\n",
               tc->file, tc->r, tc->g, tc->b,
               maxerr[0], maxerr[1], maxerr[2], maxerr[3], bad, n,
               bad ? "FAIL" : "ok");
        if (bad) failed = 1;
        free(ref);
    }

    /* Round-trip the encoder: encode -> decode must be lossless. */
    {
        colorize(gray, eyes, out, gw, gh, 0x12, 0x34, 0x56);
        size_t sz = 0;
        uint8_t *png = png_encode_rgba8(out, gw, gh, &sz);
        int dw = 0, dh = 0;
        uint8_t *back = png ? png_decode_rgba8(png, sz, &dw, &dh) : NULL;
        int ok = back && dw == gw && dh == gh && memcmp(back, out, (size_t)n * 4) == 0;
        printf("%-15s %zu bytes  %s\n", "encode/decode", sz, ok ? "ok" : "FAIL");
        if (!ok) failed = 1;
        free(png);
        free(back);
    }

    free(out);
    free(gray);
    free(eyes);
    printf(failed ? "FAILED\n" : "ALL PASSED\n");
    return failed;
}
