/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#219: printf's hh checked against its argument as it was given, before its promotion to int (the "format"
** warning, oocc#120): a char or a signed char for %hhd is right, and must not warn; a long must, on each line marked
** WARN and on no other (test/oocc/run.sh). */
#include <stdio.h>
int main(void)
{
    char c = 1;
    signed char s = -2;
    long l = 3;
    printf("%hhd\n", c);
    printf("%hhd\n", s);
    printf("%hhd %hhd\n", c, s);
    printf("%hhd\n", l);                        /* WARN */
    return 0;
}
