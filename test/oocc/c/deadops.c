/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#112 (A5): the three dead patterns of One Off Doom's column loop taken out: a compare whose flags nothing
** reads ("cmp #$8000", a long's sign worked out before a mask drops it), an AND whose result nothing reads ("and
** #$00FF" after a char's store, A loaded next), and a transfer straight back ("tay; tya", the step BackTransfer).
** Around them what must stay: a compare whose C a branch reads (a long's sign tested, x >= $8000 unsigned), a
** mask whose result is stored, and a value kept in Y over a width change. Bytes moved through pointers, longs
** shifted and masked, signed and unsigned, against figures from the host's arithmetic (Python).
** Each check returns its own number; all pass: 42. expect: 42 */

static unsigned char src[16], dst[16];

/* (v >> 16) & 15: the sign worked out, then masked away */
unsigned top (long v)
{
    return (unsigned) ((v >> 16) & 15);
}

/* the sign of v >> 16 itself, kept */
int negative (long v)
{
    return (v >> 16) < 0;
}

int high (unsigned x)
{
    return x >= 0x8000u;
}

/* each byte through a map, stored, A loaded again next */
void copy (unsigned char* to, const unsigned char* from, const unsigned char* map, unsigned n)
{
    unsigned i;
    for (i = 0; i < n; ++i) {
        to[i] = map[from[i] & 15];
    }
}

/* a byte read, stored twice */
unsigned twice (unsigned char* p, unsigned char* q, const unsigned char* r)
{
    unsigned char c = *r;
    *p = c;
    *q = c;
    return c + 1;
}

int main (void)
{
    unsigned i, sum = 0;
    unsigned char a, b;
    for (i = 0; i < 16; ++i) {
        src[i] = (unsigned char) (i * 29 + 200);
    }
    if (top (0x12345678L) != 4 || top (-1L) != 15 || top (-0x10000L) != 15 || top (0x000F0000L) != 15) return 1;
    if (top ((long) 0x80000000UL) != 0 || top (0x0000FFFFL) != 0) return 2;
    if (!negative (-1L) || negative (0x7FFFFFFFL) || !negative ((long) 0x80000000UL) || negative (0xFFFFL)) return 3;
    if (!high (0x8000u) || high (0x7FFFu) || !high (0xFFFFu) || high (0)) return 4;
    copy (dst, src, src, 16);
    for (i = 0; i < 16; ++i) {
        sum = sum * 31 + dst[i];
    }
    if (sum != 28648u) return 5;
    if (twice (&a, &b, src + 3) != 32 || a != 31 || b != 31) return 6;
    if (twice (&a, &b, src + 2) != 3 || a != 2 || b != 2) return 7;
    return 42;
}
