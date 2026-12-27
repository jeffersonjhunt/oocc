/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#185: a .m file of plain C, built by cl65, must give what its .c twin (this file copied to plain_m.c) gives: its
** output and its exit code, in MEDIUM and LARGE, plain and -O. It guards cl65 handing a .m file on to cc65: one it
** didn't wouldn't build (the mode itself is objc_macro's to check). It prints a struct's sums, a table's walk through a
** function pointer, and a string built in a loop; it exits 7. */

#include <stdio.h>
#include <string.h>

struct pair { int a; long b; };

static int twice (int n) { return 2 * n; }
static int square (int n) { return n * n; }

int main (void)
{
    static const struct pair ps[3] = { { 1, 100000L }, { -2, 2L }, { 3, -300L } };
    int (*fs[2]) (int) = { twice, square };
    char buf[16];
    long sum = 0;
    int i;

    for (i = 0; i < 3; ++i) {
        sum += ps[i].a + ps[i].b;
    }
    printf ("sum %ld\n", sum);
    for (i = 0; i < 4; ++i) {
        printf ("f%d(%d) = %d\n", i & 1, i + 3, fs[i & 1] (i + 3));
    }
    for (i = 0; i < 5; ++i) {
        buf[i] = (char) ('a' + 2 * i);
    }
    buf[i] = '\0';
    printf ("%s %u\n", buf, (unsigned) strlen (buf));
    return 7;
}
