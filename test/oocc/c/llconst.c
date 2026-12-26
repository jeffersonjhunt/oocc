/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#123, design revision 3's T3: the constants that tell a compiler holding them in 32 bits from one holding
** them in 64 (src/cc65/ival.h's IValT), each folded (a static initialiser, or #if) and computed at run time:
** - a value against one that differs only in its high word, LLONG_MIN and ULLONG_MAX, and literals over 32 bits
**   in each base (a lost high word, or signedness lost with it);
** - operands of mixed signedness, folded in their common type (R2-2): -1 == 0xFFFFu, -1L < 1u, -1 / 2u;
** - a wrap at the operand's own width: 0xFFFFFFFFUL + 1 is 0, and 0x7FFFFFFFLL + 1 doesn't wrap (a signed long's
**   overflow C leaves undefined: code review CR-4);
** - conversions (R2-3): (int) 0xFFFFu, a signed char made a long long, a long long cut to an unsigned long, and a
**   negative value made a wider unsigned type, which is cut to that width ((unsigned long long) (unsigned long) -1
**   is 0xFFFFFFFF: stage 1 kept all 64 bits);
** - floating constants made integers (R2-4), the integer part over 32 bits;
** - enumerators from long long constants (R2-5);
** - the preprocessor's arithmetic, in 64 bits, its shifts too (code review CR-1);
** - the unsuffixed decimals from 2^31 to 2^32 - 1 (decision 13, code review CR-3): under --standard c99, which
**   test/oocc/run.sh compiles this file with again (-DSTD_C99), they are long long, 8 bytes and signed, and so is
**   2147483648L; by default they are unsigned long, 4 bytes, with a warning.
** CC65.816 compiles this file on OODOS too (test/oodos/cc.sh), where the host's long is 32 bits. expect: 42 */

#include <limits.h>

typedef long long ll;
typedef unsigned long long ull;

#if 0x100000000 / 0x10000 != 0x10000 || 0xFFFFFFFFFFFFFFFF / 0x100000000 != 0xFFFFFFFF || -1 >= 0
#error "the preprocessor's arithmetic is narrower than 64 bits"
#endif
#if 0x7FFFFFFFFFFFFFFF < 0x7FFFFFFF || 18446744073709551615u != 0xFFFFFFFFFFFFFFFF
#error "the preprocessor's constants are cut"
#endif
#if (0x123456789 >> 32) != 1 || (0x8000000000000000 >> 63) != 1 || (1LL << 40) != 0x10000000000
#error "the preprocessor's shifts are narrower than 64 bits"
#endif

enum lle1 { EA = 5LL, EB = -1LL };
enum lle2 { EC = 0xFFFFFFFFLL };

/* Folded */
static const int f_ne = -1LL != 0xFFFFFFFFULL;                     /* 1 */
static const ull f_hi = (ull) 0x100000000LL >> 32;                  /* 1 */
static const ull f_min = (ull) LLONG_MIN;                           /* 0x8000000000000000 */
static const int f_minneg = LLONG_MIN < 0;                          /* 1 */
static const ull f_max = ULLONG_MAX;                                /* all ones */
static const int f_maxbig = ULLONG_MAX > 0xFFFFFFFFULL;             /* 1 */
static const ull f_dec = 18446744073709551615ULL;                   /* all ones */
static const ull f_oct = 01777777777777777777777ULL;                /* all ones */
static const ll f_dec33 = 4294967296;                               /* 2^32, a long long */
static const int f_m1 = -1 == 0xFFFFu;                              /* 1 */
static const int f_m2 = -1L == 0xFFFFFFFFUL;                        /* 1 */
static const unsigned f_m3 = -1 / 2u;                               /* 0x7FFF */
static const unsigned long f_m4 = -1L / 2UL;                        /* 0x7FFFFFFF */
static const int f_m5 = -1L < 1u;                                   /* 1 */
static const int f_m6 = -1LL < 1UL;                                 /* 1 */
static const unsigned long f_w1 = 0xFFFFFFFFUL + 1;                 /* 0 */
static const ll f_w2 = 0x7FFFFFFFLL + 1;                            /* $80000000, positive */
static const int f_c1 = (int) 0xFFFFu < 0;                          /* 1 */
static const ll f_c2 = (ll) (signed char) 0x80;                     /* -128 */
static const unsigned long f_c3 = (unsigned long) 0x1FFFFFFFFULL;   /* 0xFFFFFFFF */
static const ull f_c4 = (ull) (unsigned long) -1;                   /* 0xFFFFFFFF */
static const ull f_c5 = (ull) (unsigned) (signed char) -1;          /* 0xFFFF */
static const ll f_c6 = (ll) (unsigned long) -1;                     /* 0xFFFFFFFF */
static const ll f_fp1 = (ll) 1e10;                                  /* 10000000000 */
static const ull f_fp2 = (ull) 4294967296.0;                        /* 2^32 */
static const ll f_fp3 = (ll) 12345678901.0;                         /* 12345678901 */
static const ll f_fp4 = (ll) -12345678901.5;                        /* -12345678901 */
static const int f_en = EA == 5 && EB == -1 && EC == 0xFFFFFFFFUL && sizeof (EC) == 4;    /* 1 */
#ifdef STD_C99
static const int f_d1 = sizeof (2147483648) == 8 && sizeof (4294967295) == 8 && sizeof (2147483648L) == 8 &&
                        sizeof (2147483647) == 4 && 2147483648 - 2147483649 < 0;              /* 1 */
#else
static const int f_d1 = sizeof (2147483648) == 4 && sizeof (4294967295) == 4 && sizeof (2147483648L) == 4 &&
                        sizeof (2147483647) == 4 && 2147483648 - 2147483649 > 0;              /* 1 */
#endif

/* At run time: the operands in variables, so that the compiler can't fold them */
ll m1 = -1, w = 0x7FFFFFFFLL, ten10;
ull ffff = 0xFFFFFFFFULL, big = 0x100000000ULL;
int im1 = -1;
long lm1 = -1;
unsigned u2 = 2, u1 = 1, uffff = 0xFFFFu;
unsigned long ul2 = 2, ul1 = 1, ulffff = 0xFFFFFFFFUL;
signed char sc80 = (signed char) 0x80;
ull ub = 0x1FFFFFFFFULL;

int main (void)
{
    unsigned long ul;
    ull u;
    if (f_ne != 1 || m1 == (ll) ffff) return 1;
    if (f_hi != 1 || (big >> 32) != 1) return 2;
    if (f_min != 0x8000000000000000ULL || f_minneg != 1) return 3;
    if (f_max != 0xFFFFFFFFFFFFFFFFULL || f_maxbig != 1 || f_dec != f_max || f_oct != f_max) return 4;
    if (f_dec33 != 0x100000000LL || (ull) f_dec33 != big) return 5;
    if (f_m1 != 1 || (im1 == uffff) != 1) return 6;
    if (f_m2 != 1 || (lm1 == ulffff) != 1) return 7;
    if (f_m3 != 0x7FFF || im1 / u2 != 0x7FFF) return 8;
    if (f_m4 != 0x7FFFFFFFUL || lm1 / ul2 != 0x7FFFFFFFUL) return 9;
    if (f_m5 != 1 || (lm1 < u1) != 1) return 10;
    if (f_m6 != 1 || (m1 < ul1) != 1) return 11;
    if (f_w1 != 0 || ulffff + 1 != 0) return 12;
    if (f_w2 != 0x80000000LL || f_w2 < 0 || w + 1 != 0x80000000LL) return 13;
    if (f_c1 != 1 || ((int) uffff < 0) != 1) return 14;
    if (f_c2 != -128 || (ll) sc80 != -128) return 15;
    if (f_c3 != 0xFFFFFFFFUL || (unsigned long) ub != 0xFFFFFFFFUL) return 16;
    ul = (unsigned long) lm1;
    u = ul;
    if (f_c4 != 0xFFFFFFFFULL || u != 0xFFFFFFFFULL) return 17;
    u = (unsigned) sc80;
    if (f_c5 != 0xFFFFULL || u != 0xFF80ULL) return 18;
    if (f_c6 != 0xFFFFFFFFLL) return 19;
    ten10 = 10000000000LL;
    if (f_fp1 != ten10 || f_fp2 != big || f_fp3 != 12345678901LL || f_fp4 != -12345678901LL) return 20;
    if (f_en != 1) return 21;
    if (f_d1 != 1) return 22;
    return 42;
}
