/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(d): switch on char (signed and unsigned), int and long, natively a compare chain: case values at the
** edges, fall-through, default first, last and missing, a sparse and a dense set, nested switches, break and
** continue in a loop. Each check returns its own number; all pass: 42. expect: 42 */
static int sw_int(int v)
{
    switch (v) {
        case 0:       return 1;
        case -1:      return 2;
        case 0x7FFF:  return 3;
        case (int) 0x8000: return 4;
        case 0x100:   return 5;
        case 1:                         /* falls through */
        case 2:       return 6;
        default:      return 99;
    }
}

static int sw_long(long v)
{
    switch (v) {
        default:          return 99;    /* default first */
        case 0:           return 1;
        case -1L:         return 2;
        case 0x10000L:    return 3;
        case 0x1FFFFL:    return 4;
        case (long) 0x80000000UL: return 5;
        case 0xFFFFL:     return 6;
    }
}

static int sw_schar(signed char c)
{
    switch (c) {
        case -128: return 1;
        case -1:   return 2;
        case 127:  return 3;
    }
    return 99;                          /* no default */
}

static int sw_uchar(unsigned char c)
{
    switch (c) {
        case 0:    return 1;
        case 0x80: return 2;
        case 0xFF: return 3;
        default:   return 99;
    }
}

static int dense(unsigned v)
{
    int r = 0;
    switch (v) {
        case 0: r += 1;
        case 1: r += 2;
        case 2: r += 4;
        case 3: r += 8; break;
        case 4: r = 100;
    }
    return r;
}

int main(void)
{
    int i, n;
    if (sw_int(0) != 1 || sw_int(-1) != 2 || sw_int(0x7FFF) != 3 || sw_int((int) 0x8000) != 4) return 1;
    if (sw_int(0x100) != 5 || sw_int(1) != 6 || sw_int(2) != 6 || sw_int(3) != 99 || sw_int(0xFF) != 99) return 2;
    if (sw_long(0) != 1 || sw_long(-1L) != 2 || sw_long(0x10000L) != 3 || sw_long(0x1FFFFL) != 4) return 3;
    if (sw_long((long) 0x80000000UL) != 5 || sw_long(0xFFFFL) != 6) return 4;
    if (sw_long(0xFFFF0000L) != 99 || sw_long(1) != 99 || sw_long(0x10001L) != 99) return 5;
    if (sw_schar(-128) != 1 || sw_schar(-1) != 2 || sw_schar(127) != 3 || sw_schar(0) != 99) return 6;
    if (sw_uchar(0) != 1 || sw_uchar(0x80) != 2 || sw_uchar(0xFF) != 3 || sw_uchar(0x7F) != 99) return 7;
    if (dense(0) != 15 || dense(2) != 12 || dense(3) != 8 || dense(4) != 100 || dense(5) != 0) return 8;
    n = 0;
    for (i = 0; i < 6; ++i) {
        switch (i & 3) {
            case 0: continue;
            case 1: n += 10; break;
            case 2:
                switch (i) { case 2: n += 1; break; default: n += 100; }
                break;
            default: n += 1000;
        }
    }
    if (n != 10 + 1 + 1000 + 10) return 9;
    return 42;
}
