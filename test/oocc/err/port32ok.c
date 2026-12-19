/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#120: look-alikes of port32.c's lines that are safe, each the warning's own "fits": with -W +port32 this file
** must compile with no message at all (test/oocc/run.sh). */
#include <stdio.h>
#include <stdint.h>
void take(int32_t v);
void e(char *f, ...) __attribute__((format(printf, 1, 2)));
void s(const char *f, ...) __attribute__((__format__(__scanf__, 1, 2)));
enum flag { NO, YES };
void give(enum flag f);
int main(void)
{
    int a = 25, i, n;
    int32_t L = 100000L;
    unsigned u;
    long l;
    char c[8];

    /* 1: what a 32-bit value keeps fits, a constant that fits, a cast meant */
    i = L & 0xFF;
    i = L >> 20;
    i = (L - 7) % 12;
    i = L / 70000L;
    i = 5L;
    i = (int) L;
    give ((L & 0x20000L) != 0);
    /* 2: in 32 bits, or constants only (const-overflow's) */
    take ((int32_t) a * 2048);
    take (4 * 1000);
    take (a);
    l = a / 2;
    /* 3: a narrowing cast not widened again, or widened from a constant it fits */
    u = (unsigned) L;
    l = (unsigned) 1000L;
    /* 4: formats that fit their arguments */
    printf ("%li %i %u %c %s %p %%\n", L, a, u, 'x', "x", (void*) c);
    printf ("%*d %.*s\n", a, a, a, c);
    e ("%ld\n", L);
    s ("%d %ld %7s %[a-z]", &n, &l, c, c);
    /* 5: within an int's range */
    if (i > 32000L) {
        return 1;
    }
    if (L > 180224L) {
        return 2;
    }
    /* 6: into a long, a constant that fits, or what fits */
    l += L;
    i += 1L;
    i += L & 0x7F;
    i <<= L;
    return u + n;
}
