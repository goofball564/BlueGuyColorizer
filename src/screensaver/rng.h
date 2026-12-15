/* Copied unchanged from https://github.com/goofball564/emote-screensaver
 * (MIT, (c) 2026 goofball564), src/rng.h at commit c8bef5ca7f668389d67d61ac973ecd7a0d8d7e2c. */
/* Small deterministic PRNG (PCG32). Everything random in the program takes an
 * Rng* so tests can use a fixed seed. */
#ifndef EMOTE_RNG_H
#define EMOTE_RNG_H

#include <stdint.h>

typedef struct Rng {
    uint64_t state;
    uint64_t inc;
} Rng;

void rng_seed(Rng *rng, uint64_t seed);

/* Uniform 32-bit value. */
uint32_t rng_u32(Rng *rng);

/* Uniform integer in [0, n). n must be > 0. Unbiased. */
uint32_t rng_below(Rng *rng, uint32_t n);

/* Uniform double in [0, 1). */
double rng_double(Rng *rng);

/* Uniform double in [lo, hi). */
double rng_range(Rng *rng, double lo, double hi);

#endif
