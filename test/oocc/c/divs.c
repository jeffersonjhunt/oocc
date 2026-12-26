/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#210: div(), ldiv() and lldiv() over a vector set, every sign combination of the operands, remainders of 0,
** and each type's edges: MIN by 1, by 2 and by -2, and MAX by -1 (not MIN by -1, which C leaves undefined). C99
** truncates toward zero. Its output must be the host gcc build's, byte for byte (test/oocc/run.sh and the OODOS run,
** test/oodos/run.sh), which guards a wrong rounding and a wrong struct return: div_t comes back in A and X, ldiv_t
** and lldiv_t by the hidden address. The int and long vectors that print are ones whose values are the same in 16
** and 32 bits (and in 32 and 64), so that the host's build prints them alike; the edges, whose values aren't, print
** "ok" when the result is the one C gives: quot * denom + rem == numer, |rem| < |denom| (tested as -|rem| > -|denom|,
** which doesn't overflow at MIN), rem of numer's sign or 0 (which only truncation toward zero meets), and quot the
** edge's own. expect: 0 */
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>

static const int ivec[][2] = {
    { 7, 2 }, { -7, 2 }, { 7, -2 }, { -7, -2 }, { 6, 3 }, { -6, 3 }, { 6, -3 }, { -6, -3 }, { 0, 5 }, { 0, -5 },
    { 1, 7 }, { -1, 7 }, { 32767, 10 }, { -32767, 10 }, { 32767, -10 }, { -32767 - 1, 7 }, { -32767 - 1, -7 },
    { 255, 256 }, { 1000, 1 }, { -1000, -1 }, { 12345, 123 }, { -12345, -123 }
};
static const long lvec[][2] = {
    { 7L, 2L }, { -7L, 2L }, { 7L, -2L }, { -7L, -2L }, { 100000L, 1000L }, { -100000L, 1000L }, { 0L, -9L },
    { 2147483647L, 10L }, { -2147483647L, 10L }, { 2147483647L, -65536L }, { -2147483647L - 1, 3L },
    { -2147483647L - 1, -3L }, { 65537L, 65536L }, { -65537L, 65536L }, { 1L, 2147483647L }, { 123456789L, -12345L }
};
static const long long llvec[][2] = {
    { 7LL, 2LL }, { -7LL, 2LL }, { 7LL, -2LL }, { -7LL, -2LL }, { 6LL, -3LL }, { 0LL, 11LL },
    { 10000000000LL, 3LL }, { -10000000000LL, 3LL }, { 10000000000LL, -3LL }, { -10000000000LL, -3LL },
    { 0x7FFFFFFFFFFFFFFFLL, 10LL }, { -0x7FFFFFFFFFFFFFFFLL, 10LL }, { 0x123456789ABCDEFLL, 0x100000000LL },
    { -0x123456789ABCDEFLL, 0x100000000LL }, { 4294967296LL, 4294967295LL }, { -4294967296LL, -4294967297LL },
    { -0x7FFFFFFFFFFFFFFFLL - 1, 7LL }, { -0x7FFFFFFFFFFFFFFFLL - 1, -7LL }, { 99LL, 100000000000LL }
};

static int bad;

static void icheck(const char *what, int n, int d, int q)
{
    div_t r = div(n, d);
    int ok = r.quot * d + r.rem == n && (r.rem < 0 ? r.rem : -r.rem) > (d < 0 ? d : -d) &&
             (r.rem == 0 || (r.rem < 0) == (n < 0)) && r.quot == q;
    printf("div %s: %s\n", what, ok ? "ok" : "wrong");
    if (!ok) bad = 1;
}

static void lcheck(const char *what, long n, long d, long q)
{
    ldiv_t r = ldiv(n, d);
    int ok = r.quot * d + r.rem == n && (r.rem < 0 ? r.rem : -r.rem) > (d < 0 ? d : -d) &&
             (r.rem == 0 || (r.rem < 0) == (n < 0)) && r.quot == q;
    printf("ldiv %s: %s\n", what, ok ? "ok" : "wrong");
    if (!ok) bad = 1;
}

static void llcheck(const char *what, long long n, long long d, long long q)
{
    lldiv_t r = lldiv(n, d);
    int ok = r.quot * d + r.rem == n && (r.rem < 0 ? r.rem : -r.rem) > (d < 0 ? d : -d) &&
             (r.rem == 0 || (r.rem < 0) == (n < 0)) && r.quot == q;
    printf("lldiv %s: %s\n", what, ok ? "ok" : "wrong");
    if (!ok) bad = 1;
}

int main(void)
{
    unsigned i;

    for (i = 0; i < sizeof ivec / sizeof ivec[0]; ++i) {
        div_t r = div(ivec[i][0], ivec[i][1]);
        printf("div %d %d: %d %d|%d\n", ivec[i][0], ivec[i][1], r.quot, r.rem, (int) i);
    }
    for (i = 0; i < sizeof lvec / sizeof lvec[0]; ++i) {
        ldiv_t r = ldiv(lvec[i][0], lvec[i][1]);
        printf("ldiv %ld %ld: %ld %ld|%d\n", lvec[i][0], lvec[i][1], r.quot, r.rem, (int) i);
    }
    for (i = 0; i < sizeof llvec / sizeof llvec[0]; ++i) {
        lldiv_t r = lldiv(llvec[i][0], llvec[i][1]);
        printf("lldiv %lld %lld: %lld %lld|%d\n", llvec[i][0], llvec[i][1], r.quot, r.rem, (int) i);
    }
    /* a member of the result straight from the call, and the results as arguments */
    printf("members: %d %ld %lld\n", div(-9, 4).rem, ldiv(-90000L, 7L).quot, lldiv(-90000000000LL, 7LL).rem);
    printf("%d %d %ld %ld|%d\n", div(17, -5).quot, div(17, -5).rem, ldiv(-170000L, 3L).quot,
           ldiv(-170000L, 3L).rem, 42);

    icheck("INT_MIN by 1", INT_MIN, 1, INT_MIN);
    icheck("INT_MIN by 2", INT_MIN, 2, INT_MIN / 2);
    icheck("INT_MIN by -2", INT_MIN, -2, -(INT_MIN / 2));
    icheck("INT_MAX by -1", INT_MAX, -1, -INT_MAX);
    icheck("INT_MAX by INT_MIN", INT_MAX, INT_MIN, 0);
    lcheck("LONG_MIN by 1", LONG_MIN, 1L, LONG_MIN);
    lcheck("LONG_MIN by 2", LONG_MIN, 2L, LONG_MIN / 2);
    lcheck("LONG_MIN by -2", LONG_MIN, -2L, -(LONG_MIN / 2));
    lcheck("LONG_MAX by -1", LONG_MAX, -1L, -LONG_MAX);
    lcheck("LONG_MAX by LONG_MIN", LONG_MAX, LONG_MIN, 0L);
    llcheck("LLONG_MIN by 1", LLONG_MIN, 1LL, LLONG_MIN);
    llcheck("LLONG_MIN by 2", LLONG_MIN, 2LL, LLONG_MIN / 2);
    llcheck("LLONG_MIN by -2", LLONG_MIN, -2LL, -(LLONG_MIN / 2));
    llcheck("LLONG_MAX by -1", LLONG_MAX, -1LL, -LLONG_MAX);
    llcheck("LLONG_MAX by LLONG_MIN", LLONG_MAX, LLONG_MIN, 0LL);
    return bad;
}
