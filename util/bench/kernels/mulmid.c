/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* bench: a 16.16 fixed-point multiply from 16-bit halves (oocc#108), written for oocc from the description in One
** Off Doom's work packet. No 64-bit type: the middle 32 bits of the 64-bit product of two magnitudes are built
** from the four products of their 16-bit halves, each of two values below 65,536, and the sign put back after.
** 600 products of operands across the whole range; it prints a checksum of them. The same source built by the
** host's C compiler prints the same (bench.py checks it), and there (BENCH_HOST) each product is checked against
** the host's 64-bit arithmetic as well.
*/

#include <stdint.h>
#include <stdio.h>

#define CALLS   600

/* (x * y) >> 16, to 32 bits, x and y unsigned */
static uint32_t middle (uint32_t x, uint32_t y)
{
    uint32_t xlo = x & 0xFFFFu;
    uint32_t xhi = x >> 16;
    uint32_t ylo = y & 0xFFFFu;
    uint32_t yhi = y >> 16;
    return ((xlo * ylo) >> 16) + xlo * yhi + xhi * ylo + ((xhi * yhi) << 16);
}

int32_t fixmul (int32_t a, int32_t b)
{
    uint32_t m = middle (a < 0? 0u - (uint32_t) a : (uint32_t) a, b < 0? 0u - (uint32_t) b : (uint32_t) b);
    return ((a < 0) != (b < 0))? (int32_t) (0u - m) : (int32_t) m;
}

/* the operands' magnitudes: below 2^31 down to below 2^8 */
static const uint32_t span[8] = {
    0x7FFFFFFFUL, 0x0FFFFFFFUL, 0x00FFFFFFUL, 0x000FFFFFUL, 0x0001FFFFUL, 0x0000FFFFUL, 0x00000FFFUL, 0x000000FFUL
};

static uint16_t seed = 0x5EED;

static uint16_t next (void)
{
    /* xorshift: no multiply, which would weigh in the figures */
    seed ^= (uint16_t) (seed << 7);
    seed ^= (uint16_t) (seed >> 9);
    seed ^= (uint16_t) (seed << 8);
    return seed;
}

int main (void)
{
    unsigned i;
    uint32_t sum = 0, mix = 0;

    for (i = 0; i < CALLS; ++i) {
        /* magnitudes from a fraction to thousands, either sign: as a renderer's scales and distances */
        uint32_t hi = next ();
        int32_t a = (int32_t) ((hi << 16 | next ()) & span[i & 7]);
        int32_t b, r;
        hi = next ();
        b = (int32_t) ((hi << 16 | next ()) & span[(i >> 3) & 7]);
        if (i & 1) {
            a = -a;
        }
        if (i & 2) {
            b = -b;
        }
        r = fixmul (a, b);
#ifdef BENCH_HOST
        if ((uint32_t) r != (uint32_t) (((int64_t) a * b) / 65536)) {  /* C99's / is to 0, as the magnitudes are */
            printf ("mulmid: %ld * %ld gave %ld\n", (long) a, (long) b, (long) r);
        }
#endif
        sum += (uint32_t) r;
        mix = (mix << 3 | mix >> 29) ^ (uint32_t) r;
    }
    printf ("mulmid: %u products, sum %08lX, mix %08lX\n", CALLS, (unsigned long) sum, (unsigned long) mix);
    return 0;
}
