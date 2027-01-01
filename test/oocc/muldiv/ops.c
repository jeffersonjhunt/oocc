/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#293, muldiv_matches_soft (test/oocc/muldiv/run.sh): multiply, divide
** and modulo at 16, 32 and 64 bits, signed and unsigned, over operand
** classes (0, 1, -1, the most negative, the largest, powers of two and
** their neighbours, a divisor of 0, and values from a xorshift sequence),
** each operation written out by the compiler (a variable's and a constant's
** operand; the widths one after another, each with the others' operands
** left in the unit) and each runtime helper called by calls.s. One line a
** class: a fold of its results, by shifts and exclusive ors only, so no
** multiply or divide makes the line. Built plain, it is the software
** helpers' answer; built with -muldiv, the unit's: the two outputs must be
** the same.
*/

#include <stdio.h>

typedef unsigned long long u64;
typedef long long s64;

/* calls.s: each helper called on these, its result in the last */
extern unsigned ha, hb, hr;
extern unsigned long la, lb, lr;
extern u64 qa, qb, qr;
void h_mul16 (void);
void h_udiv16 (void);
void h_umod16 (void);
void h_sdiv16 (void);
void h_smod16 (void);
void h_mul32 (void);
void h_udiv32 (void);
void h_umod32 (void);
void h_sdiv32 (void);
void h_smod32 (void);
void h_mul64 (void);
void h_udiv64 (void);
void h_umod64 (void);
void h_sdiv64 (void);
void h_smod64 (void);

static unsigned long Fold;

static void Mix (unsigned long v)
{
    Fold = ((Fold << 7) | (Fold >> 25)) ^ v;
}

static void Mix64 (u64 v)
{
    Mix ((unsigned long) v);
    Mix ((unsigned long) (v >> 32));
}

static void Say (const char* What)
{
    printf ("%s %08lX\n", What, Fold);
    Fold = 0;
}

/* xorshift32: the operands' sequence, with no multiply */
static unsigned long Seed = 0x2545F491UL;
static unsigned long Next (void)
{
    Seed ^= Seed << 13;
    Seed ^= Seed >> 17;
    Seed ^= Seed << 5;
    return Seed;
}

#define N16 20
#define N32 24
#define N64 26
#define NRAND 16
static unsigned V16[N16 + NRAND] = {
    0, 1, 2, 3, 7, 10, 255, 256, 257, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0xFFFE, 0xFFF9, 12345, 0x1234, 0xFEDC,
    0x0100, 0x00FF
};
static unsigned long V32[N32 + NRAND] = {
    0, 1, 2, 3, 7, 10, 0xFF, 0x100, 0xFFFF, 0x10000, 0x10001, 0x7FFFFFFFUL, 0x80000000UL, 0x80000001UL,
    0xFFFFFFFFUL, 0xFFFFFFFEUL, 0xFFFFFFF9UL, 123456789UL, 0x12345678UL, 0xFEDCBA98UL, 0x00010000UL, 0x0000FFFFUL,
    0x7FFF, 0xFFFF8000UL
};
static u64 V64[N64 + NRAND];

static void Fill (void)
{
    unsigned i;
    static const unsigned long hi[] = {
        0, 0, 0, 0, 0, 0, 0x7FFFFFFFUL, 0x80000000UL, 0x80000000UL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 1,
        0x12345678UL, 0xFEDCBA98UL, 0, 0x7FFFFFFFUL, 0xFFFFFFFFUL, 0x00010000UL, 0, 0x80000000UL, 0x00000001UL,
        0xFFFFFFFFUL, 0, 0x7FFFFFFFUL, 0xFFFFFFFFUL
    };
    static const unsigned long lo[] = {
        0, 1, 2, 3, 7, 10, 0xFFFFFFFFUL, 0, 1, 0xFFFFFFFFUL, 0xFFFFFFFEUL, 0xFFFFFFF9UL, 0, 0x9ABCDEF0UL,
        0x76543210UL, 0xFFFFFFFFUL, 0, 0x80000000UL, 0, 0x80000000UL, 0xFFFFFFFFUL, 0x00000000UL, 0x7FFFFFFFUL,
        1000000007UL, 0xFFFFFFFFUL, 0x12345678UL
    };
    for (i = 0; i < N64; ++i) {
        V64[i] = ((u64) hi[i] << 32) | lo[i];
    }
    for (i = 0; i < NRAND; ++i) {
        unsigned long r = Next ();
        V16[N16 + i] = (unsigned) (r >> (i & 7));
        V32[N32 + i] = Next () >> (i & 15);
        V64[N64 + i] = (((u64) Next () << 32) | Next ()) >> (i * 3);
    }
}

/* The compiler's own code: a variable's operand (the volatile copies keep
** the operations from being worked out at compile time)
*/
static void Ops16 (void)
{
    unsigned i, j;
    for (i = 0; i < N16 + NRAND; ++i) {
        for (j = 0; j < N16 + NRAND; ++j) {
            volatile unsigned a = V16[i], b = V16[j];
            volatile int sa = (int) V16[i], sb = (int) V16[j];
            Mix (a * b);
            Mix ((unsigned) (sa * sb));
            Mix (a / b);
            Mix (a % b);
            Mix ((unsigned) (sa / sb));
            Mix ((unsigned) (sa % sb));
        }
    }
    Say ("ops16");
}

static void Ops32 (void)
{
    unsigned i, j;
    for (i = 0; i < N32 + NRAND; ++i) {
        for (j = 0; j < N32 + NRAND; ++j) {
            volatile unsigned long a = V32[i], b = V32[j];
            volatile long sa = (long) V32[i], sb = (long) V32[j];
            Mix (a * b);
            Mix ((unsigned long) (sa * sb));
            Mix (a / b);
            Mix (a % b);
            Mix ((unsigned long) (sa / sb));
            Mix ((unsigned long) (sa % sb));
        }
    }
    Say ("ops32");
}

static void Ops64 (void)
{
    unsigned i, j;
    for (i = 0; i < N64 + NRAND; ++i) {
        for (j = 0; j < N64 + NRAND; ++j) {
            volatile u64 a = V64[i], b = V64[j];
            volatile s64 sa = (s64) V64[i], sb = (s64) V64[j];
            Mix64 (a * b);
            Mix64 ((u64) (sa * sb));
            Mix64 (a / b);
            Mix64 (a % b);
            Mix64 ((u64) (sa / sb));
            Mix64 ((u64) (sa % sb));
        }
    }
    Say ("ops64");
}

/* A constant's operand: positive, negative, and not a power of two */
static void Consts (void)
{
    unsigned i;
    for (i = 0; i < N16 + NRAND; ++i) {
        volatile unsigned a = V16[i];
        volatile int s = (int) V16[i];
        volatile unsigned char c = (unsigned char) V16[i];
        Mix (a * 1000U);
        Mix (a / 10U);
        Mix (a % 10U);
        Mix (a / 0xFFF9U);
        Mix ((unsigned) (s * -3));
        Mix ((unsigned) (s / 7));
        Mix ((unsigned) (s / -7));
        Mix ((unsigned) (s % 7));
        Mix ((unsigned) (s % -7));
        Mix ((unsigned) (s / (-32767 - 1)));
        Mix ((unsigned) (c * 3));
        Mix ((unsigned) (c / 3));
    }
    Say ("const16");
    for (i = 0; i < N32 + NRAND; ++i) {
        volatile unsigned long a = V32[i];
        volatile long s = (long) V32[i];
        Mix (a * 100000UL);
        Mix (a / 10UL);
        Mix (a % 10UL);
        Mix (a / 0x10001UL);
        Mix ((unsigned long) (s * -3L));
        Mix ((unsigned long) (s / 7L));
        Mix ((unsigned long) (s / -7L));
        Mix ((unsigned long) (s % 7L));
        Mix ((unsigned long) (s % -7L));
        Mix ((unsigned long) (s / -65536L));
        Mix ((unsigned long) (s / (-2147483647L - 1)));
    }
    Say ("const32");
    for (i = 0; i < N64 + NRAND; ++i) {
        volatile u64 a = V64[i];
        volatile s64 s = (s64) V64[i];
        Mix64 (a * 1000000007ULL);
        Mix64 (a / 10ULL);
        Mix64 (a % 10ULL);
        Mix64 (a / 0x100000001ULL);
        Mix64 ((u64) (s * -3LL));
        Mix64 ((u64) (s / 7LL));
        Mix64 ((u64) (s / -7LL));
        Mix64 ((u64) (s % 7LL));
        Mix64 ((u64) (s % -7LL));
        Mix64 ((u64) (s / (-9223372036854775807LL - 1)));
    }
    Say ("const64");
}

/* Compound assignments, to a variable in memory, each from a fresh value */
static void Assigns (void)
{
    unsigned i;
    for (i = 1; i < N32 + NRAND; ++i) {
        volatile u64 uq = V64[i];
        volatile s64 sq = (s64) V64[i];
        volatile unsigned long ul = V32[i];
        volatile long sl = (long) V32[i];
        volatile unsigned u = V16[i];
        volatile int s = (int) V16[i];
        uq *= V64[i - 1];
        sq /= (s64) V64[i - 1] | 9;
        ul *= V32[i - 1];
        sl %= (long) V32[i - 1] | 5;
        u /= V16[i - 1] | 1;
        s *= (int) V16[i - 1];
        Mix64 (uq);
        Mix64 ((u64) sq);
        Mix (ul);
        Mix ((unsigned long) sl);
        Mix (u);
        Mix ((unsigned) s);
    }
    Say ("assign");
}

/* The widths one after another, each with the others' operands left in the unit: a narrower operation must read
** only what it wrote
*/
static void Mixed (void)
{
    unsigned i, j;
    for (i = 0; i < N64 + NRAND; ++i) {
        for (j = 0; j < N64 + NRAND; ++j) {
            volatile u64 a = V64[i], b = V64[j] | 1;
            volatile unsigned long a32 = (unsigned long) V64[i], b32 = (unsigned long) (V64[j] >> 7) | 1;
            volatile unsigned a16 = (unsigned) V64[i], b16 = (unsigned) (V64[j] >> 3) | 1;
            volatile long s32 = (long) a32;
            volatile int s16 = (int) a16;
            Mix64 (a * b);
            Mix (a32 / b32);
            Mix64 (a / b);
            Mix (a16 / b16);
            Mix64 (a % b);
            Mix (a32 % b32);
            Mix (a16 % b16);
            Mix64 (a * a);
            Mix ((unsigned long) (s32 / (long) b32));
            Mix64 (a / b);
            Mix ((unsigned) (s16 / (int) b16));
            Mix (a32 * b32);
            Mix (a16 * b16);
        }
    }
    Say ("mixed");
}

/* The helpers themselves (calls.s), as the library's code and assembly call them */
static void Helpers (void)
{
    unsigned i, j;
    for (i = 0; i < N16 + NRAND; ++i) {
        for (j = 0; j < N16 + NRAND; ++j) {
            ha = V16[i];
            hb = V16[j];
            h_mul16 ();
            Mix (hr);
            h_udiv16 ();
            Mix (hr);
            h_umod16 ();
            Mix (hr);
            h_sdiv16 ();
            Mix (hr);
            h_smod16 ();
            Mix (hr);
        }
    }
    Say ("helpers16");
    for (i = 0; i < N32 + NRAND; ++i) {
        for (j = 0; j < N32 + NRAND; ++j) {
            la = V32[i];
            lb = V32[j];
            h_mul32 ();
            Mix (lr);
            h_udiv32 ();
            Mix (lr);
            h_umod32 ();
            Mix (lr);
            h_sdiv32 ();
            Mix (lr);
            h_smod32 ();
            Mix (lr);
        }
    }
    Say ("helpers32");
    for (i = 0; i < N64 + NRAND; ++i) {
        for (j = 0; j < N64 + NRAND; ++j) {
            qa = V64[i];
            qb = V64[j];
            h_mul64 ();
            Mix64 (qr);
            h_udiv64 ();
            Mix64 (qr);
            h_umod64 ();
            Mix64 (qr);
            h_sdiv64 ();
            Mix64 (qr);
            h_smod64 ();
            Mix64 (qr);
        }
    }
    Say ("helpers64");
}

int main (void)
{
    Fill ();
    Ops16 ();
    Ops32 ();
    Ops64 ();
    Consts ();
    Assigns ();
    Mixed ();
    Helpers ();
    /* and the library's own, through printf's conversions */
    printf ("printf %ld %lu %lld %llu\n", -1234567890L, 4000000000UL, -1234567890123456789LL,
            18446744073709551615ULL);
    return 0;
}
