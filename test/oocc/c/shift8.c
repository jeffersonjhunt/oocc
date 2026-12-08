/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the r0 pointer stage (plans/r0-pointer.md, step 4): -O's ShiftEight (src/cc65/codeopt816.c) makes the
** first eight of eight or more "asl a" or "lsr a" a byte swap and a mask (xba; and #$FF00, xba; and #$00FF), the
** shifts past eight kept after. Ints and unsigned ints shifted left and right by 7 to 15 (a signed right shift is
** left as it is, checked beside), the result's N/Z branched on, from values with every bit pattern near the byte
** boundary. Each check returns its own number; all pass: 42.
** Seen to fail with -O against compilers broken in a scratch copy (plans/r0-pointer.md, progress): the shifts past
** eight dropped (1), and the masks swapped (1). Its C guard (exactly eight shifts, C read after) isn't seen
** failing: no template reads C after a shift.
** expect: 42 */

static unsigned shl(unsigned v, int n)
{
    switch (n) {
    case 7: return v << 7;
    case 8: return v << 8;
    case 9: return v << 9;
    case 12: return v << 12;
    default: return v << 15;
    }
}
static unsigned shr(unsigned v, int n)
{
    switch (n) {
    case 7: return v >> 7;
    case 8: return v >> 8;
    case 9: return v >> 9;
    case 12: return v >> 12;
    default: return v >> 15;
    }
}
static int sar(int v, int n)
{
    switch (n) {
    case 8: return v >> 8;
    default: return v >> 9;
    }
}
static int zero8(unsigned v) { if ((v << 8) == 0) return 1; return 0; }
static int neg8(unsigned v) { if ((int) (v << 8) < 0) return 1; return 0; }
static int zeror8(unsigned v) { if ((v >> 8) == 0) return 1; return 0; }

static const unsigned vals[] = { 0x0000, 0x0001, 0x007F, 0x0080, 0x00FF, 0x0100, 0x1234, 0x7FFF, 0x8000, 0x80FF,
                                 0xFF00, 0xFFFF };
static const int counts[] = { 7, 8, 9, 12, 15 };

int main(void)
{
    unsigned i, j;
    for (i = 0; i < sizeof (vals) / sizeof (vals[0]); ++i) {
        unsigned v = vals[i];
        for (j = 0; j < sizeof (counts) / sizeof (counts[0]); ++j) {
            int n = counts[j];
            unsigned l = v, r = v;
            int k;
            for (k = 0; k < n; ++k) {
                l = l + l;
                r = r / 2;
            }
            if (shl (v, n) != l) return 1;
            if (shr (v, n) != r) return 2;
        }
        if (sar ((int) v, 8) != ((v & 0x8000)? (int) (v / 256 | 0xFF00) : (int) (v / 256))) return 3;
        if (sar ((int) v, 9) != ((v & 0x8000)? (int) (v / 512 | 0xFF80) : (int) (v / 512))) return 4;
        if (zero8 (v) != ((v & 0xFF) == 0)) return 5;
        if (neg8 (v) != ((v & 0x80) != 0)) return 6;
        if (zeror8 (v) != (v < 0x100)) return 7;
    }
    return 42;
}
