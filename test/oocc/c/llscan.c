/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#216 (design section 5): scanf's 64-bit conversions and strtoll, strtoull, strtoimax and strtoumax. Each
** vector value (test/oocc/gen/llong_table.py's VALUES) is printed in every base and read back by %lld %llu %llx
** %llo %lli %jd and SCNd64, and by the four functions in bases 10, 16, 8, 36 and 0, and must come back the same; an
** int read after each must be the one written, which it wouldn't be if a conversion stored other than 8 bytes or
** took the wrong argument. Then each function's limits and one past them, which must give the limit, ERANGE and
** the end of the digits; and %lln, %*lld and %jn. It prints what it read, which must be the host gcc build's, byte
** for byte (test/oocc/run.sh, test/oo2/lib.sh, test/oodos/run.sh), and returns the first check that failed.
** expect: 0 cycles: 400000000 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include <limits.h>
#include <errno.h>
#include <string.h>

static const unsigned long long values[] = {
    0, 1, 0xFFFFFFFFFFFFFFFFULL, 2, 7, 0xFFFFFFFFFFFFFFF9ULL, 0x8000000000000000ULL, 0x7FFFFFFFFFFFFFFFULL,
    0x8000ULL, 0x7FFFULL, 0x10000ULL, 0xFFFFULL, 0x80000000ULL, 0x7FFFFFFFULL, 0x100000000ULL, 0xFFFFFFFFULL,
    0x800000000000ULL, 0x7FFFFFFFFFFFULL, 0x1000000000000ULL, 0xFFFFFFFFFFFFULL,
    0x0000FFFF0000FFFFULL, 0xFFFF0000FFFF0000ULL, 0x123456789ABCDEF0ULL, 0xEDCBA98765432110ULL
};

/* v in base b, as strtoull reads it (no sign) */
static void inbase(char *s, unsigned long long v, unsigned b)
{
    char t[72];
    int n = 0;
    do {
        t[n++] = "0123456789abcdefghijklmnopqrstuvwxyz"[v % b];
        v /= b;
    } while (v != 0);
    while (n > 0) {
        *s++ = t[--n];
    }
    *s = '\0';
}

static int fail;
static void check(int ok, int n)
{
    if (!ok && fail == 0) {
        fail = n;
    }
}

/* the limits: s read by each function must give want, ERANGE (or not) and stop at end */
static void limit(const char *s, int fn, unsigned long long want, int erange, int n)
{
    char *end;
    unsigned long long got;
    errno = 0;
    switch (fn) {
        case 0: got = (unsigned long long) strtoll(s, &end, 0); break;
        case 1: got = strtoull(s, &end, 0); break;
        case 2: got = (unsigned long long) strtoimax(s, &end, 0); break;
        default: got = (unsigned long long) strtoumax(s, &end, 0); break;
    }
    printf("%d %s %llx %d %d\n", fn, s, got, errno == ERANGE, (int) (end - s));
    check(got == want && (errno == ERANGE) == erange && *end == '\0', n);
}

int main(void)
{
    unsigned i;
    char buf[200], d[72], x[72], o[72], z[72];
    long long sv, si;
    unsigned long long uv, xv, ov;
    intmax_t jv;
    int64_t pv;
    int k, after;

    for (i = 0; i < sizeof values / sizeof values[0]; ++i) {
        unsigned long long v = values[i];
        char *end;

        /* scanf: printed, and read back with an int after it */
        /* %lli's is a signed hexadecimal, in long long's range */
        sprintf(buf, "%lld %llu %llx %llo %s%#llx %jd %" PRId64 " %d", (long long) v, v, v, v,
                (long long) v < 0 ? "-" : "", (long long) v < 0 ? 0 - v : v, (intmax_t) v, (int64_t) v, (int) i);
        sv = uv = xv = ov = si = 1;
        jv = pv = 1;
        after = -1;
        k = sscanf(buf, "%lld %llu %llx %llo %lli %jd %" SCNd64 " %d", &sv, &uv, &xv, &ov, &si, &jv, &pv, &after);
        printf("%d %lld %llu %llx %llo %lld %jd %" PRId64 " %d\n", k, sv, uv, xv, ov, si, jv, pv, after);
        check(k == 8, 100 + i);
        check((unsigned long long) sv == v && uv == v && xv == v && ov == v, 200 + i);
        check((unsigned long long) si == v && (unsigned long long) jv == v && (unsigned long long) pv == v, 300 + i);
        check(after == (int) i, 400 + i);

        /* the functions, in bases 10, 16, 8, 36 and 0 */
        inbase(d, v, 10);
        inbase(x, v, 16);
        inbase(o, v, 8);
        inbase(z, v, 36);
        errno = 0;
        check(strtoull(d, &end, 10) == v && *end == '\0', 500 + i);
        check(strtoull(x, &end, 16) == v && *end == '\0', 600 + i);
        check(strtoull(o, &end, 8) == v && *end == '\0', 700 + i);
        check(strtoull(z, &end, 36) == v && *end == '\0', 800 + i);
        check(strtoumax(x, &end, 16) == v && *end == '\0', 900 + i);
        sprintf(buf, "%lld", (long long) v);
        check((unsigned long long) strtoll(buf, &end, 10) == v && *end == '\0', 1000 + i);
        check((unsigned long long) strtoimax(buf, &end, 0) == v && *end == '\0', 1100 + i);
        sprintf(buf, "%#llx", v);
        check(strtoull(buf, &end, 0) == v && *end == '\0', 1200 + i);
        sprintf(buf, "0%llo", v);
        check(strtoull(buf, &end, 0) == v && *end == '\0', 1300 + i);
        check(errno == 0, 1400 + i);
        printf("%s %s %s %s\n", d, x, o, z);
    }

    /* the limits, and one past each */
    limit("9223372036854775807", 0, 0x7FFFFFFFFFFFFFFFULL, 0, 2001);
    limit("-9223372036854775808", 0, 0x8000000000000000ULL, 0, 2002);
    limit("9223372036854775808", 0, 0x7FFFFFFFFFFFFFFFULL, 1, 2003);
    limit("-9223372036854775809", 0, 0x8000000000000000ULL, 1, 2004);
    limit("0x10000000000000000", 0, 0x7FFFFFFFFFFFFFFFULL, 1, 2005);
    limit("18446744073709551615", 1, 0xFFFFFFFFFFFFFFFFULL, 0, 2006);
    limit("18446744073709551616", 1, 0xFFFFFFFFFFFFFFFFULL, 1, 2007);
    limit("99999999999999999999999", 1, 0xFFFFFFFFFFFFFFFFULL, 1, 2008);
    limit("-1", 1, 0xFFFFFFFFFFFFFFFFULL, 0, 2009);
    limit("9223372036854775807", 2, 0x7FFFFFFFFFFFFFFFULL, 0, 2010);
    limit("-9223372036854775809", 2, 0x8000000000000000ULL, 1, 2011);
    limit("0x1ffffffffffffffff", 3, 0xFFFFFFFFFFFFFFFFULL, 1, 2012);
    limit("01777777777777777777777", 3, 0xFFFFFFFFFFFFFFFFULL, 0, 2013);

    /* %lln, %*lld and %jn, with an int after */
    sv = jv = -1;
    after = -1;
    k = sscanf("12345678901234 77 99", "%*lld%lln %d%jn", &sv, &after, &jv);
    printf("%d %lld %d %jd\n", k, sv, after, jv);
    check(k == 1 && sv == 14 && after == 77 && jv == 17, 2100);

    /* the 32-bit conversions beside them, as they were */
    {
        long l = 0;
        unsigned long ul = 0;
        k = sscanf("-2147483648 4294967295", "%ld %lu", &l, &ul);
        printf("%d %ld %lu %ld %lu\n", k, l, ul, strtol("-2147483648", NULL, 10), strtoul("4294967295", NULL, 10));
        check(k == 2 && l == -2147483647L - 1 && ul == 4294967295UL, 2200);
    }
    printf("%d\n", fail);
    return fail;
}
