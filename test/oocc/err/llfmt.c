/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#216: printf's and scanf's ll and j checked against their arguments (the "format" warning, oocc#120): a long
** for %lld, a long long for %ld, and their pointers for scanf, must warn, on each line marked WARN and on no other
** (test/oocc/run.sh). intmax_t is long long (design D2), so %jd wants one too. */
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
void e(const char *f, ...) __attribute__((format(printf, 1, 2)));
int main(void)
{
    long l = 1;
    long long ll = 2;
    unsigned long long ull = 3;
    intmax_t j = 4;
    int64_t i64 = 5;
    char b[40];
    printf("%lld\n", l);                        /* WARN */
    printf("%ld\n", ll);                        /* WARN */
    printf("%jd\n", l);                         /* WARN */
    sprintf(b, "%llx %d", 7L, 1);               /* WARN */
    e("%llu\n", 1L);                            /* WARN */
    scanf("%lld", &l);                          /* WARN */
    scanf("%ld", &ll);                          /* WARN */
    printf("%lld %llu %llx %jd %ld\n", ll, ull, ull, j, l);
    printf("%" PRId64 " %" PRIx64 " %lli\n", i64, (uint64_t) i64, 9LL);
    sprintf(b, "%-20lld|%+.5lli|%#llo", ll, ll, ull);
    e("%llu\n", ull);
    scanf("%lld %llu %jd %" SCNd64 " %ld", &ll, &ull, &j, &i64, &l);
    return 0;
}
