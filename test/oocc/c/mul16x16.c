/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#113 (B1): a 32-bit multiply whose operands both fit in 16 bits (high words 0) takes the runtime's 16 x 16
** -> 32 multiply; any other, the 32 x 32. Operands at the edges: 0, 1, $8000 and $FFFF each way ($FFFF * $FFFF
** is $FFFE0001), one past ($10000, either side), -1 (high word $FFFF), and the four products of a 16.16 multiply's
** halves (One Off Doom's packet) summed as it sums them; the figures from the host's arithmetic (Python's).
** Each check returns its own number; all pass: 42. expect: 42 */

unsigned long mul (unsigned long a, unsigned long b)
{
    return a * b;
}

long smul (long a, long b)
{
    return a * b;
}

/* (x * y) >> 16, to 32 bits, from the 16-bit halves */
unsigned long middle (unsigned long x, unsigned long y)
{
    unsigned long xlo = x & 0xFFFFu, xhi = x >> 16, ylo = y & 0xFFFFu, yhi = y >> 16;
    return ((xlo * ylo) >> 16) + xlo * yhi + xhi * ylo + ((xhi * yhi) << 16);
}

int main (void)
{
    if (mul (0xFFFFUL, 0xFFFFUL) != 0xFFFE0001UL || mul (0, 0xFFFFUL) != 0 || mul (0xFFFFUL, 0) != 0) return 1;
    if (mul (1, 0xFFFFUL) != 0xFFFFUL || mul (0xFFFFUL, 1) != 0xFFFFUL || mul (1, 1) != 1) return 2;
    if (mul (0x8000UL, 0x8000UL) != 0x40000000UL || mul (0x8000UL, 0xFFFFUL) != 0x7FFF8000UL) return 3;
    if (mul (0x1234UL, 0x5678UL) != 0x06260060UL || mul (0xFFFEUL, 0x0003UL) != 0x0002FFFAUL) return 4;
    if (mul (0x10000UL, 0xFFFFUL) != 0xFFFF0000UL || mul (0xFFFFUL, 0x10000UL) != 0xFFFF0000UL) return 5;
    if (mul (0x10001UL, 0xFFFFUL) != 0xFFFFFFFFUL || mul (0x12345678UL, 0x9ABCDEF0UL) != 0x242D2080UL) return 6;
    if (smul (-1L, -1L) != 1 || smul (-1L, 0xFFFFL) != -0xFFFFL || smul (0xFFFFL, -2L) != -0x1FFFEL) return 7;
    if (smul (-0x8000L, 0x8000L) != -0x40000000L || smul (300, 200) != 60000L) return 8;
    if (middle (0xFFFFFFFFUL, 0xFFFFFFFFUL) != 0xFFFE0000UL || middle (0x00010000UL, 0x12345678UL) != 0x12345678UL) return 9;
    if (middle (0x0000FFFFUL, 0x0000FFFFUL) != 0x0000FFFEUL || middle (0x00018000UL, 0x00028000UL) != 0x0003C000UL) return 10;
    if (middle (0x7FFFFFFFUL, 0x00000003UL) != 0x00017FFFUL || middle (0xDEADBEEFUL, 0x0BADF00DUL) != 0xC36C7E55UL) return 11;
    return 42;
}
