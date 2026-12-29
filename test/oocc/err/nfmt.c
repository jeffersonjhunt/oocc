/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#233: %n and its sizes checked against their pointer (the "format" warning, oocc#120): each form given a
** pointer to its own type must not warn; given another (an int * for hh, h, l, ll and j, a long long * for none, z
** and t, whose types are an int's rank under oocc), it must, on each line marked WARN and on no other
** (test/oocc/run.sh). A %n that is given the wrong pointer writes past its object, or short of it. */
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
int main(void)
{
    signed char hh;
    short h;
    int n;
    long l;
    long long ll;
    intmax_t j;
    size_t z;
    ptrdiff_t t;
    char buf[8];
    printf("%hhn", &hh);
    printf("%hn", &h);
    printf("%n", &n);
    printf("%ln", &l);
    printf("%lln", &ll);
    printf("%jn", &j);
    printf("%zn", &z);
    printf("%tn", &t);
    sprintf(buf, "ab%n", &n);
    sscanf("ab", "ab%n", &n);
    sscanf("ab", "ab%lln", &ll);
    printf("%hhn", &n);                         /* WARN */
    printf("%hn", &n);                          /* WARN */
    printf("%ln", &n);                          /* WARN */
    printf("%lln", &n);                         /* WARN */
    printf("%jn", &n);                          /* WARN */
    printf("%n", &ll);                          /* WARN */
    printf("%zn", &ll);                         /* WARN */
    printf("%tn", &ll);                         /* WARN */
    printf("%n", n);                            /* WARN */
    sscanf("ab", "ab%lln", &n);                 /* WARN */
    sscanf("ab", "ab%n", &ll);                  /* WARN */
    return 0;
}
