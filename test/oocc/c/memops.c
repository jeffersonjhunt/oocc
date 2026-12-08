/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C3(a): memcpy(), memmove(), memset() and memcmp() in assembly (libsrc/native816/string/), against byte
** loops: lengths 0 to 3 and 257 at even and odd places, overlaps a byte apart and 12 apart in both directions, the
** bytes either side left alone, the values returned, memset's byte from an int above 255, and memcmp's result as
** unsigned chars (0x80 above 0x7F) at the first and the last byte. Each failure returns its own code.
** expect: 42 */
#include <string.h>

#define N 300
static unsigned char a[N], b[N], ref[N];
static const unsigned lens[] = { 0, 1, 2, 3, 257 };

/* the span a case touches, with its guard bytes either side: the length and 20 */
static unsigned span;

static void fill(unsigned char *p, unsigned seed)
{
    unsigned i;
    for (i = 0; i < span; i++) p[i] = (unsigned char)(i * 7 + seed);
}

static int same(const unsigned char *p, const unsigned char *q)
{
    unsigned i;
    for (i = 0; i < span; i++) if (p[i] != q[i]) return 0;
    return 1;
}

/* the reference memmove: through a copy, so any overlap is right */
static void refmove(unsigned char *base, unsigned d, unsigned s, unsigned n)
{
    static unsigned char t[N];
    unsigned i;
    for (i = 0; i < n; i++) t[i] = base[s + i];
    for (i = 0; i < n; i++) base[d + i] = t[i];
}

int main(void)
{
    unsigned k, off, i, n;

    for (k = 0; k < sizeof lens / sizeof lens[0]; k++) {
        n = lens[k];
        span = n + 20;
        for (off = 0; off < 2; off++) {
            /* memcpy: b[off + 5 ...] from a[1 - off ...] */
            fill(a, 1); fill(b, 2); fill(ref, 2);
            for (i = 0; i < n; i++) ref[off + 5 + i] = a[1 - off + i];
            if (memcpy(b + off + 5, a + 1 - off, n) != b + off + 5) return 1;
            if (!same(b, ref)) return 2;

            /* memset: from an int whose low byte is the value */
            fill(b, 3); fill(ref, 3);
            for (i = 0; i < n; i++) ref[off + 3 + i] = 0xA5;
            if (memset(b + off + 3, 0x7A5, n) != b + off + 3) return 3;
            if (!same(b, ref)) return 4;

            /* memmove, overlapping by a byte and by many, each way, and onto itself */
            fill(b, 4); fill(ref, 4);
            refmove(ref, 6 + off, 5, n);
            if (memmove(b + 6 + off, b + 5, n) != b + 6 + off) return 5;
            if (!same(b, ref)) return 6;
            fill(b, 5); fill(ref, 5);
            refmove(ref, 5, 6 + off, n);
            if (memmove(b + 5, b + 6 + off, n) != b + 5) return 7;
            if (!same(b, ref)) return 8;
            fill(b, 6); fill(ref, 6);
            refmove(ref, 14 + off, 2, n);
            if (memmove(b + 14 + off, b + 2, n) != b + 14 + off) return 9;
            if (!same(b, ref)) return 10;
            fill(b, 7); fill(ref, 7);
            refmove(ref, 2, 14 + off, n);
            if (memmove(b + 2, b + 14 + off, n) != b + 2) return 11;
            if (!same(b, ref)) return 12;
            fill(b, 8); fill(ref, 8);
            if (memmove(b + 4, b + 4, n) != b + 4 || !same(b, ref)) return 13;

            /* memcmp: equal, then a difference at the first byte and at the last */
            fill(a, 9); fill(b, 9);
            if (memcmp(a + off, b + off, n) != 0) return 14;
            if (n > 0) {
                a[off] = 0x80; b[off] = 0x7F;
                if (memcmp(a + off, b + off, n) != 1) return 15;
                if (memcmp(b + off, a + off, n) != -1) return 16;
                a[off] = b[off];
                a[off + n - 1] = 0x01; b[off + n - 1] = 0xF0;
                if (memcmp(a + off, b + off, n) != 0x01 - 0xF0) return 17;
                if (n > 1 && memcmp(a + off, b + off, n - 1) != 0) return 18;
            }
        }
    }
    return 42;
}
