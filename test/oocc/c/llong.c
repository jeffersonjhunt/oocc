/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#123: long long beyond the table's operators: calls and returns (first argument and later ones, by
** value and through a pointer), post- and pre-increment and decrement on every kind of object, the deferred
** ++ and -- of an argument, conversions mixed with narrower types, the truth of a value whose low half is 0,
** a pointer stepped by a long long, a switch on one, static and automatic initialisers, a struct member and an
** array element, compound assignments narrowed into a narrower target, and printf's ll with no long long
** conversions, which must still consume its argument; then the usual conversions between long long and the
** narrower types, conversion to _Bool and the truth of values with only a high word set, i[p], deferred
** operations while rq is live, (in LARGE) pointers made long longs and back, variadic long longs, a call through
** a function pointer, slots mixed with an 8-byte struct, and discarded results; and a divisor of 0, which the
** runtime's helpers answer as the 16- and 32-bit ones do, whatever the dividend's size (code review CR-2): the
** quotient all ones, the remainder the dividend, their signs fixed as for any divisor (rt816ll.s). expect: 42 */

#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef long long ll;
typedef unsigned long long ull;

static ll g = 0x0123456789ABCDEFLL;
static ull zu = 5, uzero = 0, big = 0x8000000000000001ULL;
static ll zs = 5, szero = 0;
static ull ug = 0xFFFFFFFFFFFFFFFFULL;
static ll garr[3] = { 1, -2, 0x100000000LL };
static struct s { char c; ll v; int i; } gs = { 'x', -5, 7 };
static const ll lmax = LLONG_MAX, lmin = LLONG_MIN;
static const ull ulmax = ULLONG_MAX;
static const unsigned char sizes[] = { sizeof (ll), sizeof (ull), sizeof (long long int) };
static int m1 = -1;

static ll first (ll a, int b) { return a + b; }
static ll second (int a, ll b, ll c) { return b - c + a; }
static int narrow (ll a) { return (int) (a >> 48); }
static ll byptr (ll* p) { return (*p)++; }
static void stepall (ll* p) { ++*p; --p[1]; }
static ull ret (ull x) { return x ^ 0x8000000000000000ULL; }
static int sel (ll v)
{
    switch (v) {
        case 0: return 1;
        case 1: return 2;
        case -1: return 3;
        case 0x100000000LL: return 4;
        case 0x7FFFFFFFFFFFFFFFLL: return 5;
        case (ll) 0x8000000000000000ULL: return 6;
        default: return 7;
    }
}
static int count (ll a, ll b, ll c) { return (int) (a + b + c); }

/* Variadic: va_arg (ap, long long) must step 8 bytes; a caller or va_arg that took 4 (a long's slot) reads the
** next argument's halves as this one's */
static ll vsum (int n, ...)
{
    va_list ap;
    ll t = 0;
    va_start (ap, n);
    while (n--) t += va_arg (ap, ll);
    va_end (ap);
    return t;
}
/* An 8-byte struct, then long long, long and long long arguments: each slot its own size, so a wrong slot size
** for either 8-byte kind misplaces every argument after it */
struct s8 { int a, b, c, d; };
static ll mix (struct s8 s, ll a, long b, ll c) { return a + b + c + s.a + s.d; }
/* Through a function pointer (__callr0): the hidden result address must reach the callee in A unchanged */
static ll (*vfp) (int, ...) = vsum;
/* A result discarded: the caller must still make the space and pass its address, or the callee writes through
** whatever A held */
static void drop (ll x) { (void) x; }
static ll pair (ll a, ll b) { return a - b; }
#define FLL ((ll __far *) 0x0A3000L)        /* bank $0A */
static volatile ll high[3] = { 0x100000000LL, 0x1000000000000LL, (ll) 0x8000000000000000ULL };
static volatile unsigned long vul = 0xFFFFFFFFUL;
static volatile unsigned vu = 0xFFFF;
static volatile long vl = -1;
static volatile int vi = -1;
static const unsigned char csizes[] = { sizeof (-1LL + vul), sizeof (vl + 1ULL), sizeof (vi + 1LL) };

static int more (void)
{
    ll a = -1, b;
    ull ua;
    _Bool t;
    int i, n;
    ll arr[3] = { 10, 20, 30 };
    ll* p = arr;

    /* the usual conversions */
    if (!(a < vul)) return 101;                 /* long long holds every unsigned long: signed */
    if ((ull) vi != 0xFFFFFFFFFFFFFFFFULL) return 102;
    ua = 1;
    if (!(ua < vi)) return 103;                 /* the int made unsigned long long */
    if (!(a < vu) || a + vu != 0xFFFE) return 104;
    if (vl < ua || vl + ua != 0) return 105;    /* the long made unsigned long long */
    if (csizes[0] != 8 || csizes[1] != 8 || csizes[2] != 8) return 106;
    if ((vl + ua) - 1 != 0xFFFFFFFFFFFFFFFFULL) return 107;

    /* _Bool, and the truth of values with only a high word set */
    for (i = 0; i < 3; ++i) {
        b = high[i];
        t = b;
        if (!t || (_Bool) b != 1) return 108;
        if (!b) return 109;
        if (!(b ? 1 : 0)) return 110;
        if (!(b && 1) || !(0 || b)) return 111;
        n = 0;
        if (b) n = 1;
        if (n != 1) return 112;
        n = 0;
        while (b) { b = 0; ++n; }
        if (n != 1) return 113;
    }
    b = 0;
    t = b;
    if (t || b || (b ? 1 : 0) || (b && 1)) return 114;

    /* i[p] */
    a = 2;
    if (a[arr] != 30 || a[p] != 30 || (a - 1)[p] != 20) return 115;

    /* deferred operations while rq is live */
    i = 0;
    b = arr[i++];
    if (b != 10 || i != 1) return 116;
    if (pair (b, arr[i++] + a) != 10 - 22 || i != 2) return 117;
    b = arr[i--];
    if (b != 30 || i != 1) return 118;
    b = pair (arr[i--], a);
    if (b != 18 || i != 0) return 119;

    /* through a far pointer, and at a constant address, in bank $0A (RAM in run816, no image's bank in either
    ** model): stored, loaded, and stepped with the old value used
    */
    {
        ll __far* fq = FLL + 1;
        FLL[0] = 0xFFFFFFFFLL;
        if (FLL[0]++ != 0xFFFFFFFFLL || FLL[0] != 0x100000000LL) return 123;
        if (FLL[0]-- != 0x100000000LL || FLL[0] != 0xFFFFFFFFLL) return 124;
        *fq = 0;
        if ((*fq)-- != 0 || *fq != -1 || fq[-1] != 0xFFFFFFFFLL) return 125;
        if (++*fq != 0 || (*fq += 0x100000000LL) != 0x100000000LL) return 126;
        if (pair (*fq, FLL[0]) != 1) return 127;
    }

#ifdef __OOCC_LARGE__
    /* LARGE: a data pointer (24 bits) made a long long is zero-extended, and a long long made a pointer takes
    ** its low 24 bits (spec/abi-65816.md 9.5)
    */
    b = (ll) p;
    if ((b >> 24) != 0 || (long) b != (long) p) return 120;
    p = (ll*) (b | 0x7F000000LL | 0x1200000000LL);
    if (p != arr) return 121;
    ua = (ull) &arr[2];
    if ((ll*) ua != &arr[2]) return 122;
#endif
    return 0;
}

int main (void)
{
    ll a = 5, b, arr[2];
    ull ua;
    ll* p;
    int i, n;
    long l;
    char c;
    unsigned char uc;
    char buf[32];
    struct s ls;

    /* limits */
    if (lmax != 0x7FFFFFFFFFFFFFFFLL || lmin != (ll) 0x8000000000000000ULL || ulmax != 0xFFFFFFFFFFFFFFFFULL) return 1;
    if (sizes[0] != 8 || sizes[1] != 8 || sizes[2] != 8) return 2;
    if (lmin >= 0 || lmax <= 0 || ulmax <= 0) return 3;

    /* calls and returns */
    if (first (g, 1) != 0x0123456789ABCDF0LL) return 4;
    if (second (3, g, 0x0123456789ABCDEELL) != 4) return 5;
    if (narrow (g) != 0x0123) return 6;
    if (ret (ret (g)) != (ull) g || ret (0) != 0x8000000000000000ULL) return 7;
    b = g;
    if (byptr (&b) != g || b != g + 1) return 8;
    arr[0] = 0xFFFFFFFFLL;
    arr[1] = 0x100000000LL;
    stepall (arr);
    if (arr[0] != 0x100000000LL || arr[1] != 0xFFFFFFFFLL) return 9;

    /* post and pre increment and decrement, their values and their objects */
    a = 0xFFFFFFFFLL;
    if (a++ != 0xFFFFFFFFLL || a != 0x100000000LL) return 10;
    if (a-- != 0x100000000LL || a != 0xFFFFFFFFLL) return 11;
    if (++a != 0x100000000LL || --a != 0xFFFFFFFFLL) return 12;
    g = -1;
    if (g++ != -1 || g != 0) return 13;
    if (g-- != 0 || g != -1) return 14;
    garr[1] = 0;
    if (garr[1]-- != 0 || garr[1] != -1) return 15;
    p = &garr[2];
    if ((*p)++ != 0x100000000LL || *p != 0x100000001LL) return 16;
    if ((*p)-- != 0x100000001LL || *p != 0x100000000LL) return 17;
    gs.v = 0;
    if (gs.v-- != 0 || gs.v != -1 || gs.c != 'x' || gs.i != 7) return 18;
    ls = gs;
    if (ls.v++ != -1 || ls.v != 0 || ls.i != 7) return 19;
    ug = 0;
    if (ug-- != 0 || ug != 0xFFFFFFFFFFFFFFFFULL) return 20;

    /* deferred increments of arguments */
    a = 1;
    if (count (a++, a, 0) != 3 || a != 2) return 21;
    b = 10;
    if (count (b--, b--, b) != 27 || b != 8) return 22;

    /* conversions mixed with narrower types */
    i = -2;
    a = i;
    if (a != -2 || (ull) a != 0xFFFFFFFFFFFFFFFEULL) return 23;
    ua = (unsigned) i;
    if (ua != 0xFFFE) return 24;
    l = -0x12345678L;
    a = l + 1LL;
    if (a != -0x12345677LL) return 25;
    a = 0x1234567890LL;
    c = a;
    uc = a;
    if (c != (char) 0x90 || uc != 0x90) return 26;
    n = a;
    if (n != 0x7890) return 27;
    l = a;
    if (l != 0x34567890L) return 28;
    if (i + a != 0x123456788ELL) return 29;
    if ((ull) i + 1 != 0xFFFFFFFFFFFFFFFFULL) return 30;
    if (m1 < 0ULL) return 31;   /* -1 made unsigned long long */

    /* truth of a value whose low 32 bits are 0 */
    a = 0x100000000LL;
    if (!a) return 32;
    if (a == 0) return 33;
    n = 0;
    while (a) { a <<= 8; ++n; }
    if (n != 4) return 34;
    a = (ll) 0x8000000000000000ULL;
    if (!a || !(a && 1) || (a ? 0 : 1)) return 35;

    /* a pointer stepped by a long long */
    a = 1;
    p = garr + a;
    if (*p != -1) return 36;
    p = &garr[2] - a;
    if (p != &garr[1]) return 37;
    p += a;
    if (p != &garr[2]) return 38;
    p = a + garr;
    if (a + p != &garr[2] || p - a != garr || garr[a] != -1 || p[-a] != 1 || (p - 1)[a] != -1) return 47;
    if (garr[(ll) 0x100000000LL + 1 - 0x100000000LL] != -1) return 48;

    /* switch */
    if (sel (0) != 1 || sel (1) != 2 || sel (-1) != 3 || sel (0x100000000LL) != 4 || sel (LLONG_MAX) != 5 ||
        sel (LLONG_MIN) != 6 || sel (2) != 7 || sel (0x100000001LL) != 7) return 39;

    /* compound assignments into narrower targets, done in long long */
    n = 7;
    n += 0x100000000LL;
    if (n != 7) return 40;
    l = 1;
    l -= 0x100000002LL;
    if (l != -1) return 41;
    n = 1;
    n <<= 3LL;
    if (n != 8) return 42;
    a = 1;
    a <<= 40;
    if (a != 0x10000000000LL) return 43;
    a >>= i + 42;   /* 40 */
    if (a != 1) return 44;

    /* printf's ll (oocc#216): a long long passed to it links its 64-bit conversions (the compiler's import), its 8
    ** bytes consumed; without them it was printed as it stands (stage 1), as test/oocc/c/libchoices.c checks still,
    ** a program that passes none */
    sprintf (buf, "%lld %d", 0x1111111122222222LL, 42);
    if (strcmp (buf, "1229782938533634594 42") != 0) return 45;
    sprintf (buf, "%d %llx %s", 1, (ull) 7, "ok");
    if (strcmp (buf, "1 7 ok") != 0) return 46;

    if ((n = more ()) != 0) return n;

    /* variadic long longs, a call through a pointer, mixed slots, and discarded results */
    {
        struct s8 s8v = { 1, 2, 3, 4 };
        if (vsum (3, 1LL, 0x100000000LL, -2LL) != 0xFFFFFFFFLL) return 128;
        if (vfp (2, 5LL, 6LL) != 11) return 129;
        if (mix (s8v, 10, 20L, 0x100000000LL) != 0x100000023LL) return 130;
        vsum (1, 7LL);
        drop (vsum (1, 7LL));
        if (vsum (1, 7LL) != 7) return 131;
    }

    /* a divisor of 0: the dividends small and large, so that the helper's skip of a dividend's top zero words
    ** can't change the answer */
    if (zu / uzero != ULLONG_MAX || 0x123456789ULL / uzero != ULLONG_MAX) return 132;
    if (big / uzero != ULLONG_MAX || zu % uzero != 5 || big % uzero != big) return 133;
    if (zs / szero != -1 || zs % szero != 5) return 134;
    if (-zs / szero != 1 || -zs % szero != -5) return 135;

    return 42;
}
