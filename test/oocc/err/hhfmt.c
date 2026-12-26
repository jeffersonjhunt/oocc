/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#219: printf's hh checked against its argument as promoted (the "format" warning, oocc#120): a char, a signed
** char, a short or an int for %hhd or %hhx is right, promoted to int and converted back (C11 7.21.6.1), and must not
** warn; a long, wider than an int, must, on each line marked WARN and on no other (test/oocc/run.sh). */
#include <stdio.h>
int main(void)
{
    char c = 1;
    signed char s = -2;
    short h = 4;
    int i = 5;
    long l = 3;
    printf("%hhd\n", c);
    printf("%hhd\n", s);
    printf("%hhd %hhd\n", c, s);
    printf("%hhx\n", i);
    printf("%hhx\n", h);
    printf("%hhd\n", l);                        /* WARN */
    return 0;
}
