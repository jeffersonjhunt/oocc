/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#110 (A3, the step LongAdd): a 32-bit add or subtract of longs in stack slots or pseudo-registers, in place
** (frac += step) or to a third, done a word at a time through A. The carry and the borrow across the halves at
** their edges ($FFFF + 1, 0 - 1, $7FFFFFFF + 1, $FFFFFFFF + 1), a long added to itself and to a constant, a sum
** to another long, and a loop's position stepped as One Off Doom's column loop steps it, its sums against the
** host's arithmetic (the same loop in Python). Each check returns its own number; all pass: 42. expect: 42 */

long add (long a, long b)
{
    long s = a;
    s += b;
    return s;
}

unsigned long sub (unsigned long a, unsigned long b)
{
    unsigned long d = a;
    d -= b;
    return d;
}

long twice (long a)
{
    a += a;
    return a;
}

long third (long a, long b)
{
    long c;
    c = a + b;
    return c;
}

/* the column loop's position: the sum of the texel rows it passes, and the last position */
static unsigned rows;
static long last;

void walk (long pos, long step, unsigned n)
{
    unsigned r = 0;
    while (n--) {
        r += (unsigned) ((pos >> 16) & 127);
        pos += step;
    }
    rows = r;
    last = pos;
}

int main (void)
{
    if (add (0x0000FFFFL, 1) != 0x00010000L || add (0x7FFFFFFFL, 1) != (long) 0x80000000UL) return 1;
    if (add (-1L, 1) != 0 || add (0x0001FFFFL, 0x0000FFFFL) != 0x0002FFFEL) return 2;
    if (add (0x12345678L, -0x12345679L) != -1L || add (-0x8000L, -0x8000L) != -0x10000L) return 3;
    if (sub (0x00010000UL, 1) != 0x0000FFFFUL || sub (0, 1) != 0xFFFFFFFFUL) return 4;
    if (sub (0x80000000UL, 1) != 0x7FFFFFFFUL || sub (0x00020000UL, 0x0001FFFFUL) != 1) return 5;
    if (twice (0x0000FFFFL) != 0x0001FFFEL || twice (0x40000000L) != (long) 0x80000000UL || twice (-1L) != -2L) return 6;
    if (third (0xFFFFL, 0xFFFFL) != 0x1FFFEL || third (-0x10000L, 0xFFFFL) != -1L) return 7;
    walk (0x00123456L, 0x00018000L, 168);
    if (rows != 10840u || last != 0x010E3456L) return 8;
    walk (-0x00400000L, -0x00007654L, 1000);
    if (rows != 60719u || last != -0x020E3820L) return 9;
    return 42;
}
