/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(b): compares at the signed/unsigned boundary, char and int, and the statements built on them: if, while,
** do, for, &&, ||, ?:, break, continue, goto; loops that count down through 0. Each check returns its own
** number; all pass: 42. expect: 42 */
int imax = 0x7FFF, imin = (int) 0x8000, im1 = -1, i0 = 0, i1 = 1;
unsigned umax = 0xFFFF, u7f = 0x7FFF, u80 = 0x8000;
unsigned char c80 = 0x80, c7f = 0x7F;
signed char sm = -128;

int main(void)
{
    int i, n;
    unsigned u;
    if (!(imin < imax)) return 1;
    if (!(u7f < u80)) return 2;
    if (imax < imin || u80 < u7f) return 3;
    if (!(im1 < i0) || i0 < im1) return 4;
    if (!(umax > i1)) return 5;
    if (!(imin <= imin) || !(imax >= imax) || imin >= imax || u80 <= u7f) return 6;
    if (!(c80 > c7f) || !(sm < c7f)) return 7;
    if (imax == imin || !(imax != imin)) return 8;
    if (!(i1 > i0 && i0 < i1) || (i1 < i0 && i1)) return 9;
    if (!(i0 || i1) || (i0 || i0)) return 10;
    if ((i1 ? 5 : 6) != 5 || (i0 ? 5 : 6) != 6) return 11;
    n = 0;
    for (i = 3; i >= 0; --i) ++n;                   /* counts down through 0 */
    if (n != 4 || i != -1) return 12;
    n = 0;
    for (u = 3; u != 0xFFFF; --u) ++n;
    if (n != 4) return 13;
    n = 0;
    i = 10;
    while (1) {
        if (--i == 5) continue;
        if (i < 2) break;
        ++n;
    }
    if (n != 7 || i != 1) return 14;
    n = 0;
    do { n += 2; } while (n < 9);
    if (n != 10) return 15;
    i = 0;
again:
    if (++i < 5) goto again;
    if (i != 5) return 16;
    if (imin > 0 || imax < 0 || !(imin < 0) || !(imax > 0)) return 17;
    if (im1 > 0 || !(im1 <= 0) || !(i0 >= 0)) return 18;
    return 42;
}
