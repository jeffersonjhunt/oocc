/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#54, ModMask: under -O an unsigned % by a constant 2^k is x & (2^k - 1). Where it must not apply, the
** remainder is C's: a signed dividend (-7 % 8 is -7), a constant not a power of two, 1, a divisor in a variable.
** Where it does, 16 and 32 bits, a char, k from 1 to the width less 1, and %=. (test/oocc/run.sh: under -O the
** unsigned ones call no remainder helper.) Each check returns its own number; all pass: 42. expect: 42 */

static volatile unsigned vu = 0xFFFFu, v7 = 7, v8 = 8;
static volatile unsigned long vl = 0xFFFFFFFFUL;
static volatile int vi = -7;
static volatile long vli = -7L;
static volatile unsigned char vc = 0xFF;

static int not_applied (void)
{
    int i = vi;
    long l = vli;
    unsigned u = vu, d = v8;
    if (i % 8 != -7) return 1;              /* signed: C's, not the mask's 1 */
    if (i % 2 != -1) return 2;
    if (l % 8L != -7L) return 3;
    if (l % 0x10000L != -7L) return 4;
    if (u % 10u != 5u) return 5;             /* not a power of two */
    if (u % 6u != 3u) return 6;
    if (vl % 10UL != 5UL) return 7;
    if (u % 1u != 0u) return 8;              /* 1: 2^0 */
    if (u % d != 7u) return 9;               /* a divisor in a variable */
    if (v7 % 8u != 7u) return 10;
    return 0;
}

static int applied (void)
{
    unsigned u = vu;
    unsigned long l = vl;
    unsigned char c = vc;
    if (u % 2u != 1u) return 1;
    if (u % 8u != 7u) return 2;
    if (u % 0x8000u != 0x7FFFu) return 3;
    if ((u - 1u) % 0x100u != 0xFEu) return 4;
    if (l % 2UL != 1UL) return 5;
    if (l % 0x10000UL != 0xFFFFUL) return 6;
    if (l % 0x20000UL != 0x1FFFFUL) return 7;
    if (l % 0x80000000UL != 0x7FFFFFFFUL) return 8;
    if ((l - 0x10000UL) % 0x10000UL != 0xFFFFUL) return 9;
    if (c % 4u != 3u) return 10;
    if ((unsigned char) (c + 1) % 0x100u != 0u) return 11;
    u = 1000u;
    u %= 64u;
    if (u != 40u) return 12;
    l = 100000UL;
    l %= 0x1000UL;
    if (l != 0x6A0UL) return 13;
    return 0;
}

int main (void)
{
    int r;
    if ((r = not_applied ()) != 0) return r;
    if ((r = applied ()) != 0) return 20 + r;
    return 42;
}
