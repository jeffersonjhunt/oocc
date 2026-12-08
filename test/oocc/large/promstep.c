/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the r0 stage's step 3 (plans/r0-loop.md): pointers -O's PromoteSlots keeps in r4-r7, in the large data
** model, used where they are ([r4], [r4],y) and stepped on their low word (spec 9.5: inc r4, or clc; adc), walked to
** one past the end of an object that ends at its bank's second-last byte, $03FFFE (as ptrstep.c's), so that one
** past its end is $03FFFF, the bank kept; and back. The pointers are arguments (copied into r4-r7 at the entry,
** both words) and locals, bytes and longs, with constant subscripts (through [r4],y) beside the steps. Each check
** returns its own number; all pass: 42.
** Seen to fail with -O against passes broken in a scratch copy (plans/r0-loop.md, progress). expect: 42 */

#define EDGE ((unsigned char *) 0x03FF02L)  /* 253 bytes to $03FFFE: one past the end is $03FFFF */
#define EDGEN 253
#define LEDGE ((long *) 0x03FF7FL)          /* 32 longs to $03FFFE */

static int bank(const void *p) { return (int) ((unsigned long) p >> 16); }
static unsigned low(const void *p) { return (unsigned) (unsigned long) p; }

static const unsigned char *last;

/* an argument walked to the end, compared with it each step */
static unsigned long sumto(const unsigned char *p, const unsigned char *end)
{
    unsigned long s = 0;
    while (p != end) {
        s += *p++;
    }
    last = p;
    return s;
}

/* a local walked with p[0] and p[1] (a constant subscript, by Y), two at a time */
static unsigned pairs(const unsigned char *from, int n)
{
    const unsigned char *p = from;
    unsigned s = 0;
    while (n > 1) {
        s += p[0] * 2u + p[1];
        p += 2;
        n -= 2;
    }
    if (n) {
        s += *p++;
    }
    last = p;
    return s;
}

/* and back from the end */
static unsigned down(const unsigned char *end, int n)
{
    unsigned s = 0;
    while (n--) {
        s += *--end;
    }
    last = end;
    return s;
}

/* longs, a step of 4 */
static long lsum(long *p, int n)
{
    long s = 0;
    long *q = p;
    while (n--) {
        s += *q++;
    }
    last = (const unsigned char *) q;
    return s;
}

int main(void)
{
    int i;
    unsigned char *end = EDGE + EDGEN;
    for (i = 0; i < EDGEN; ++i) EDGE[i] = (unsigned char) (i + 1);
    if (bank (end) != 3 || low (end) != 0xFFFF) return 1;

    /* 1 + 2 + ... + 253 = 32131 */
    if (sumto (EDGE, end) != 32131UL) return 2;
    if (last != end || bank (last) != 3 || low (last) != 0xFFFF) return 3;
    if (sumto (end - 10, end) != 2485UL || last != end) return 4;

    /* the pairs (1, 2), (3, 4), ... (251, 252): 2 * (1 + 3 + ... + 251) + (2 + ... + 252), then 253 */
    if (pairs (EDGE, EDGEN) != 2u * 15876u + 16002u + 253u) return 5;
    if (last != end || bank (last) != 3 || low (last) != 0xFFFF) return 6;

    if (down (end, EDGEN) != 32131U) return 7;
    if (last != EDGE || bank (last) != 3) return 8;

    for (i = 0; i < 32; ++i) LEDGE[i] = 0x10001L * i;
    if (lsum (LEDGE, 32) != 0x10001L * 496) return 9;
    if ((long *) last != LEDGE + 32 || bank (last) != 3 || low (last) != 0xFFFF) return 10;
    return 42;
}
