/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#109 (A1, the step FarIndex): p[i], p a pointer (far in LARGE) and i known to be from 0 to $7FFF (an AND
** with a constant below $8000, as a char read is extended, or "& 127" on a long), read through p itself by Y,
** not by p + i built on the stack. One Off Doom's column loop is the case: a texel at a 16.16 position, then its
** colour from a map, both indexed so, the destination a row on. Indexes at 0, at the top of the AND (127, 255),
** and from longs whose high words aren't 0 (the AND drops them); and an index that may be negative, -1 ($FFFF in
** 16 bits), which must still read the byte before p (the add wraps in p's bank; an index by Y would reach the next
** bank's). The figures checked were worked out on the host, the same loops in Python's arithmetic.
** Each check returns its own number; all pass: 42. expect: 42 */

static unsigned char tex[128];
static unsigned char map[256];
static unsigned char out[168 * 16];
static unsigned char mid[64];

void column (unsigned char* to, const unsigned char* t, const unsigned char* m, unsigned n, long pos, long step)
{
    while (n--) {
        *to = m[t[(pos >> 16) & 127]];
        to += 16;
        pos += step;
    }
}

unsigned texel (const unsigned char* t, long pos)
{
    return t[(pos >> 16) & 127];
}

unsigned colour (const unsigned char* m, const unsigned char* t, unsigned k)
{
    return m[t[k & 127]];
}

unsigned before (const unsigned char* p, int i)
{
    return p[i];
}

/* 16-bit sums of out's bytes, plain and each times its place */
static unsigned sum, weighted;

static void sums (void)
{
    unsigned i;
    sum = weighted = 0;
    for (i = 0; i < sizeof (out); ++i) {
        sum += out[i];
        weighted += out[i] * (i + 1);
    }
}

int main (void)
{
    unsigned i;
    for (i = 0; i < 128; ++i) {
        tex[i] = (unsigned char) (i * 37 + 11);
    }
    tex[5] = 255;
    tex[6] = 0;
    for (i = 0; i < 256; ++i) {
        map[i] = (unsigned char) ((255 - i) ^ (i >> 3));
    }
    for (i = 0; i < 64; ++i) {
        mid[i] = (unsigned char) (i ^ 0x5A);
    }

    /* the texel: index 0, 127, and from a long's high word, negative too */
    if (texel (tex, 0) != 11 || texel (tex, 0x007F0000L) != 102 || texel (tex, 0x12340000L) != 143) return 1;
    if (texel (tex, -1L) != 102 || texel (tex, -0x10000L) != 102 || texel (tex, 0x00808000L) != 11) return 2;
    /* the colour of a texel: indexes 255 and 0 into the map */
    if (colour (map, tex, 5) != 31 || colour (map, tex, 6) != 255 || colour (map, tex, 133) != 31) return 3;
    if (colour (map, tex, 0) != 245 || colour (map, tex, 127) != 149) return 4;
    /* an index that may be negative: -1 reads the byte before p, in p's bank */
    if (before (mid + 32, -1) != (31 ^ 0x5A) || before (mid + 1, -1) != 0x5A || before (mid + 32, 0) != (32 ^ 0x5A)) return 5;
    if (before (mid + 63, -63) != 0x5A || before (mid, 63) != (63 ^ 0x5A)) return 6;

    /* the column, a step down and a step up through the texture */
    column (out, tex, map, 168, 0x00123456L, 0x00018000L);
    sums ();
    if (sum != 21293u || weighted != 12093u) return 7;
    column (out + 7, tex, map, 168, -0x00400000L, -0x00007654L);
    sums ();
    if (sum != 42881u || weighted != 32701u) return 8;
    return 42;
}
