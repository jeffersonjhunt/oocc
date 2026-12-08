/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C3(e): the templates of liboofs's CRC loop (plans/c3-optimiser.md), by what the code computes; run.sh runs
** it without -O and, in the gate's second run, with it.
** - A long's XOR, OR and AND with its left operand on the stack, the right one a byte read through a pointer, an
**   unsigned int and a signed int and char made long (the high word 0, and not), a long, and the operands the other
**   way round; four left values (the high word set, clear, all ones, and the top and bottom bits), every result's
**   two words checked against constants (logic0-logic3 are generated: plans/c3-optimiser.md, C3(e)).
** - A long local's and static's statement ++, --, += and -= of constants (high word 0 or not, a carry or borrow
**   between the words or none), and n-- and n++ tested as they step, from 0, 1, $FFFF, $10000, $10001,
**   $FFFFFFFF and $12345678.
** - An XOR whose right operand is a ?: of a long and a byte, the byte's branch last: its LDX #0 is not the
**   other branch's X.
** - The value of a long's ++n, --n, n += 1 and n -= 1 used (x = ...), locally and statically, from the same
**   seven values: LongStep, which leaves A and X undefined, must not take a step whose value is wanted.
** - A long's add of a byte, both ways round, with and without a carry into the high word: OnStack's high-word-0
**   form is for AND, OR and XOR only (an add's high word takes the carry).
** - while (n--) over $10001 counts, and CRC-32 and CRC-32C of "123456789" in liboofs's shape.
** expect: 42 */
unsigned long gn;
unsigned long tab[256];

static int logic0(unsigned long l, const unsigned char* p, unsigned u, int s, signed char sc, unsigned long l2)
{
    /* l = $12345678 */
    if ((l ^ *p) != 0x123456DDUL) return 43;
    if ((l | *p) != 0x123456FDUL) return 44;
    if ((l & *p) != 0x00000020UL) return 45;
    if ((l ^ u) != 0x1234E897UL) return 46;
    if ((l | u) != 0x1234FEFFUL) return 47;
    if ((l & u) != 0x00001668UL) return 48;
    if ((l ^ s) != 0xEDCBA986UL) return 49;
    if ((l & s) != 0x12345678UL) return 50;
    if ((l ^ sc) != 0xEDCBA985UL) return 51;
    if ((l | sc) != 0xFFFFFFFDUL) return 52;
    if ((l ^ l2) != 0x1D3B444CUL) return 53;
    if ((l & l2) != 0x02041230UL) return 54;
    if ((l | l2) != 0x1F3F567CUL) return 55;
    if ((*p ^ l) != 0x123456DDUL) return 56;
    if ((u & l) != 0x00001668UL) return 57;
    return 0;
}

static int logic1(unsigned long l, const unsigned char* p, unsigned u, int s, signed char sc, unsigned long l2)
{
    /* l = $00005678 */
    if ((l ^ *p) != 0x000056DDUL) return 58;
    if ((l | *p) != 0x000056FDUL) return 59;
    if ((l & *p) != 0x00000020UL) return 60;
    if ((l ^ u) != 0x0000E897UL) return 61;
    if ((l | u) != 0x0000FEFFUL) return 62;
    if ((l & u) != 0x00001668UL) return 63;
    if ((l ^ s) != 0xFFFFA986UL) return 64;
    if ((l & s) != 0x00005678UL) return 65;
    if ((l ^ sc) != 0xFFFFA985UL) return 66;
    if ((l | sc) != 0xFFFFFFFDUL) return 67;
    if ((l ^ l2) != 0x0F0F444CUL) return 68;
    if ((l & l2) != 0x00001230UL) return 69;
    if ((l | l2) != 0x0F0F567CUL) return 70;
    if ((*p ^ l) != 0x000056DDUL) return 71;
    if ((u & l) != 0x00001668UL) return 72;
    return 0;
}

static int logic2(unsigned long l, const unsigned char* p, unsigned u, int s, signed char sc, unsigned long l2)
{
    /* l = $FFFF0000 */
    if ((l ^ *p) != 0xFFFF00A5UL) return 73;
    if ((l | *p) != 0xFFFF00A5UL) return 74;
    if ((l & *p) != 0x00000000UL) return 75;
    if ((l ^ u) != 0xFFFFBEEFUL) return 76;
    if ((l | u) != 0xFFFFBEEFUL) return 77;
    if ((l & u) != 0x00000000UL) return 78;
    if ((l ^ s) != 0x0000FFFEUL) return 79;
    if ((l & s) != 0xFFFF0000UL) return 80;
    if ((l ^ sc) != 0x0000FFFDUL) return 81;
    if ((l | sc) != 0xFFFFFFFDUL) return 82;
    if ((l ^ l2) != 0xF0F01234UL) return 83;
    if ((l & l2) != 0x0F0F0000UL) return 84;
    if ((l | l2) != 0xFFFF1234UL) return 85;
    if ((*p ^ l) != 0xFFFF00A5UL) return 86;
    if ((u & l) != 0x00000000UL) return 87;
    return 0;
}

static int logic3(unsigned long l, const unsigned char* p, unsigned u, int s, signed char sc, unsigned long l2)
{
    /* l = $80000001 */
    if ((l ^ *p) != 0x800000A4UL) return 88;
    if ((l | *p) != 0x800000A5UL) return 89;
    if ((l & *p) != 0x00000001UL) return 90;
    if ((l ^ u) != 0x8000BEEEUL) return 91;
    if ((l | u) != 0x8000BEEFUL) return 92;
    if ((l & u) != 0x00000001UL) return 93;
    if ((l ^ s) != 0x7FFFFFFFUL) return 94;
    if ((l & s) != 0x80000000UL) return 95;
    if ((l ^ sc) != 0x7FFFFFFCUL) return 96;
    if ((l | sc) != 0xFFFFFFFDUL) return 97;
    if ((l ^ l2) != 0x8F0F1235UL) return 98;
    if ((l & l2) != 0x00000000UL) return 99;
    if ((l | l2) != 0x8F0F1235UL) return 100;
    if ((*p ^ l) != 0x800000A4UL) return 101;
    if ((u & l) != 0x00000001UL) return 102;
    return 0;
}

static int steps(unsigned long v)
/* 0, or the number of the check that failed */
{
    unsigned long n;
    int t;
    n = v; n--; if (n != v - 1) return 1;
    gn = v; gn--; if (gn != v - 1) return 2;
    n = v; n++; if (n != v + 1) return 3;
    gn = v; gn++; if (gn != v + 1) return 4;
    n = v; n -= 5; if (n != v - 5) return 5;
    gn = v; gn += 5; if (gn != v + 5) return 6;
    n = v; n += 0xFFFF; if (n != v + 0xFFFF) return 7;
    gn = v; gn -= 0xFFFF; if (gn != v - 0xFFFF) return 8;
    n = v; n += 0x10001; if (n != v + 0x10001) return 9;
    gn = v; gn -= 0x10001; if (gn != v - 0x10001) return 10;
    n = v; t = 0; if (n--) t = 1; if (t != (v != 0) || n != v - 1) return 11;
    gn = v; t = 0; if (gn--) t = 1; if (t != (v != 0) || gn != v - 1) return 12;
    n = v; t = 0; if (n++) t = 1; if (t != (v != 0) || n != v + 1) return 13;
    gn = v; t = 0; if (gn++) t = 1; if (t != (v != 0) || gn != v + 1) return 14;
    return 0;
}

static int values(unsigned long v)
/* 0, or the number of the check that failed: each step's value used */
{
    unsigned long n, x;
    n = v; x = ++n; if (x != v + 1 || n != v + 1) return 1;
    gn = v; x = --gn; if (x != v - 1 || gn != v - 1) return 2;
    n = v; x = (n += 1); if (x != v + 1 || n != v + 1) return 3;
    gn = v; x = (gn -= 1); if (x != v - 1 || gn != v - 1) return 4;
    return 0;
}

static unsigned long addb(unsigned long l, const unsigned char* p) { return l + *p; }
static unsigned long badd(unsigned long l, const unsigned char* p) { return *p + l; }

static unsigned long pick(int t, unsigned long l, unsigned long l2, const unsigned char* p)
{
    return l ^ (t? l2 : *p);
}

static void mktab(unsigned long poly)
{
    unsigned i, k;
    unsigned long c;
    for (i = 0; i < 256; i++) {
        c = i;
        for (k = 0; k < 8; k++) {
            c = (c & 1)? (c >> 1) ^ poly : c >> 1;
        }
        tab[i] = c;
    }
}

static unsigned long crc(unsigned long c, const unsigned char* p, unsigned long n)
/* liboofs's oofs_crc32c, its table this file's */
{
    c = ~c;
    while (n--)
        c = (c >> 8) ^ tab[(c ^ *p++) & 0xFF];
    return ~c;
}

static const unsigned long starts[7] = {
    0, 1, 0xFFFFUL, 0x10000UL, 0x10001UL, 0xFFFFFFFFUL, 0x12345678UL
};

int main(void)
{
    static const unsigned char digits[] = "123456789";
    unsigned char b = 0xA5;
    unsigned long n, k;
    int i, r;

    if ((r = logic0(0x12345678UL, &b, 0xBEEF, -2, -3, 0x0F0F1234UL)) != 0) return r;
    if ((r = logic1(0x00005678UL, &b, 0xBEEF, -2, -3, 0x0F0F1234UL)) != 0) return r;
    if ((r = logic2(0xFFFF0000UL, &b, 0xBEEF, -2, -3, 0x0F0F1234UL)) != 0) return r;
    if ((r = logic3(0x80000001UL, &b, 0xBEEF, -2, -3, 0x0F0F1234UL)) != 0) return r;
    for (i = 0; i < 7; i++) {
        if ((r = steps(starts[i])) != 0) return 103 + 16 * i + r - 1;
    }
    for (i = 0; i < 7; i++) {
        if ((r = values(starts[i])) != 0) return 1 + 4 * i + r - 1;
    }
    b = 0xFF;
    if (addb(0x1FFFFUL, &b) != 0x200FEUL) return 216;
    if (badd(0x1FFFFUL, &b) != 0x200FEUL) return 217;
    b = 0x10;
    if (addb(0x12345678UL, &b) != 0x12345688UL) return 218;
    if (badd(0x12345678UL, &b) != 0x12345688UL) return 219;
    b = 0xA5;
    if (pick(1, 0x12345678UL, 0x0F0F1234UL, &b) != 0x1D3B444CUL) return 214;
    if (pick(0, 0x12345678UL, 0x0F0F1234UL, &b) != 0x123456DDUL) return 215;
    n = 0x10001UL;
    k = 0;
    while (n--) k++;
    if (k != 0x10001UL) return 220;
    if (n != 0xFFFFFFFFUL) return 221;
    mktab(0xEDB88320UL);
    if (crc(0, digits, 9) != 0xCBF43926UL) return 222;
    mktab(0x82F63B78UL);
    if (crc(0, digits, 9) != 0xE3069283UL) return 223;
    return 42;
}
