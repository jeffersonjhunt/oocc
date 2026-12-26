/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#216 (design section 5): printf's 64-bit conversions, %lld %lli %llu %llx %llX %llo, with the flags # - + 0
** and space, widths and precisions, over the vector values (test/oocc/gen/llong_table.py's VALUES), and %jd, %ju,
** PRId64, PRIu64, PRIx64 and %lln. Its output must be the host gcc build's, byte for byte (test/oocc/run.sh, the
** OO-2's test/oo2/lib.sh and the OODOS run, test/oodos/run.sh). A long long passed to printf links the conversions,
** by the compiler's import (D5): a value printed as it stands, "%lld" itself, is the hook not set. Each line also
** carries an int after the value, which would be wrong if a conversion took other than 8 bytes. oocc#218: "%#.0llo"
** and "%#.24llo" over the values (a 0 before the precision's zeros was one too many), and "%#.0o", "%#.0lo" and
** "%#.0llo" of 0, which C prints as "0".
** expect: 0 cycles: 400000000 */
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>

static const unsigned long long values[] = {
    0, 1, 0xFFFFFFFFFFFFFFFFULL, 2, 7, 0xFFFFFFFFFFFFFFF9ULL, 0x8000000000000000ULL, 0x7FFFFFFFFFFFFFFFULL,
    0x8000ULL, 0x7FFFULL, 0x10000ULL, 0xFFFFULL, 0x80000000ULL, 0x7FFFFFFFULL, 0x100000000ULL, 0xFFFFFFFFULL,
    0x800000000000ULL, 0x7FFFFFFFFFFFULL, 0x1000000000000ULL, 0xFFFFFFFFFFFFULL,
    0x0000FFFF0000FFFFULL, 0xFFFF0000FFFF0000ULL, 0x123456789ABCDEF0ULL, 0xEDCBA98765432110ULL
};

/* Each format takes a long long and then an int */
static const char *const signedfmts[] = {
    "%lld|%d", "%lli|%d", "%+lld|%d", "% lld|%d", "%-24lld|%d", "%24lld|%d", "%024lld|%d", "%+024lld|%d",
    "%.22lld|%d", "%30.22lld|%d", "%-+30.21lli|%d", "% 08lli|%d", "%.0lld|%d", "%1lld|%d"
};
static const char *const unsignedfmts[] = {
    "%llu|%d", "%llx|%d", "%llX|%d", "%llo|%d", "%#llx|%d", "%#llX|%d", "%#llo|%d", "%-26llu|%d", "%026llx|%d",
    "%#026llX|%d", "%.24llo|%d", "%#30.20llx|%d", "%-#25llo|%d", "%.0llu|%d", "%+llu|%d", "% llx|%d", "%#.0llo|%d",
    "%#.24llo|%d"
};

int main(void)
{
    unsigned i, f;
    long long n1 = -1, n2 = -1;
    intmax_t jm = INTMAX_MIN;
    uintmax_t ju = UINTMAX_MAX;

    for (i = 0; i < sizeof values / sizeof values[0]; ++i) {
        for (f = 0; f < sizeof signedfmts / sizeof signedfmts[0]; ++f) {
            printf(signedfmts[f], (long long) values[i], (int) i);
            putchar('\n');
        }
        for (f = 0; f < sizeof unsignedfmts / sizeof unsignedfmts[0]; ++f) {
            printf(unsignedfmts[f], values[i], (int) i);
            putchar('\n');
        }
    }
    printf("%jd %ju %jx %+30jd|%d\n", jm, ju, ju, (intmax_t) 12345678901LL, 77);
    printf("%" PRId64 " %" PRIu64 " %" PRIx64 " %" PRIX64 " %" PRIo64 " %" PRIi64 "|%d\n", INT64_MIN, UINT64_MAX,
           (uint64_t) 0xDEADBEEFCAFEULL, (uint64_t) 0xDEADBEEFCAFEULL, (uint64_t) 8, (int64_t) -9, 88);
    printf("%lld%lln and %d%lln|%d\n", 1234567890123LL, &n1, 5, &n2, 99);
    printf("%lld %lld\n", n1, n2);
    /* oocc#218: '#' on o raises the precision so the first digit is 0, so a 0 printed with precision 0 is "0" */
    printf("%#.0o %#.0lo %#.0llo|%d\n", 0U, 0UL, 0ULL, 66);
    /* the 32-bit conversions beside them, as they were */
    printf("%ld %lu %lx %d %u|%lld\n", -2147483647L - 1, 4294967295UL, 0xCAFEF00DUL, -32767, 65535U, -1LL);
    return 0;
}
