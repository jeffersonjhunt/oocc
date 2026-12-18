/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#54: the 32-bit divide and modulo (rt816.s's udiv32) take a word at a time when the divisor is 1 to $FFFF.
** Each quotient and remainder, unsigned and signed, is checked against long division done here by shifts and
** subtractions alone: divisors past 16 bits (the 32-bit loop, where the word path must not apply), 0 (the runtime's
** documented $FFFFFFFF and the dividend), and 16-bit ones with a high word below, at and above the divisor (the
** word path's two halves). Each check returns its own number; all pass: 42. expect: 42 */

static unsigned long q0, r0;

/* Long division, a bit at a time, by no runtime helper: q0 and r0 */
static void ref (unsigned long n, unsigned long d)
{
    unsigned long r = 0, q = 0;
    unsigned i;
    if (d == 0) {
        q0 = 0xFFFFFFFFUL;
        r0 = n;
        return;
    }
    for (i = 0; i < 32; ++i) {
        r = (r << 1) | (n >> 31);
        n <<= 1;
        q <<= 1;
        if (r >= d) {
            r -= d;
            q |= 1;
        }
    }
    q0 = q;
    r0 = r;
}

static unsigned long seed = 12345;

static unsigned long next (void)
{
    seed = seed * 1103515245UL + 12345UL;
    return seed;
}

/* volatile, so that no division here is folded by the compiler */
static volatile unsigned long vn, vd;

static int check (unsigned long n, unsigned long d)
{
    long sn, sd;
    vn = n;
    vd = d;
    ref (n, d);
    if (vn / vd != q0 || vn % vd != r0) {
        return 1;
    }
    sn = (long) n;
    sd = (long) d;
    if (d != 0 && !(sn == (long) 0x80000000UL && sd == -1)) {
        /* signed: toward zero, the remainder with the dividend's sign */
        unsigned long an = sn < 0 ? 0UL - n : n, ad = sd < 0 ? 0UL - d : d;
        long q, r;
        ref (an, ad);
        q = (sn < 0) != (sd < 0) ? -(long) q0 : (long) q0;
        r = sn < 0 ? -(long) r0 : (long) r0;
        if ((long) vn / (long) vd != q || (long) vn % (long) vd != r) {
            return 2;
        }
    }
    return 0;
}

static const unsigned long fixed[][2] = {
    { 0x12345678UL, 0x10000UL },       /* past 16 bits: the 32-bit loop */
    { 0xFFFFFFFFUL, 0x10001UL },
    { 0x80000000UL, 0xFFFFFFFFUL },
    { 0x7FFFFFFFUL, 0x12345UL },
    { 1000UL, 0UL },                   /* 0: $FFFFFFFF and the dividend, as before */
    { 0x12345678UL, 0UL },
    { 0x0000FFFFUL, 10UL },            /* 16-bit: the high word below the divisor */
    { 0x00000009UL, 10UL },
    { 0x0009FFFFUL, 10UL },
    { 0x000A0000UL, 10UL },            /* at it */
    { 0xFFFFFFFFUL, 10UL },            /* above it */
    { 0xFFFFFFFFUL, 0xFFFFUL },
    { 0xFFFEFFFFUL, 0xFFFFUL },
    { 0xFFFFFFFFUL, 1UL },
    { 0x8000FFFFUL, 0x8001UL },        /* a step's remainder past 16 bits */
    { 0xFFFF0000UL, 0x8000UL },
    { 0x80000000UL, 3UL },             /* signed: LONG_MIN */
    { 0xFFFFFFF9UL, 2UL },             /* -7 */
};

int main (void)
{
    unsigned i;
    unsigned long n, d;
    for (i = 0; i < sizeof fixed / sizeof fixed[0]; ++i) {
        if (check (fixed[i][0], fixed[i][1])) {
            return 1;
        }
    }
    for (i = 0; i < 200; ++i) {
        n = next ();
        d = next ();
        switch (i & 3) {
        case 0: d &= 0xFFFFUL; break;              /* 16 bits */
        case 1: d &= 0xFFUL; n &= 0xFFFFFUL; break; /* small, and a high word near the divisor */
        case 2: break;                             /* past 16 bits */
        case 3: d = (d & 0xFFFFUL) | 0x10000UL; break;
        }
        if (check (n, d)) {
            return 2;
        }
    }
    return 42;
}
