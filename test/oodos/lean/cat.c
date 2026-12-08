/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: the lean start (plans/lean-start.md). Run after test/oocc/lean/
** unclosed.c, which wrote LEAN.TXT and never closed it: what the file holds
** is printed, and the file removed.
*/

#include <stdio.h>

int main (void)
{
    char buf[40];
    size_t n;
    FILE* f = fopen ("LEAN.TXT", "r");

    if (f == 0) {
        printf ("LEAN.TXT isn't there\n");
        return 1;
    }
    n = fread (buf, 1, sizeof (buf) - 1, f);
    buf[n] = 0;
    fclose (f);
    remove ("LEAN.TXT");
    printf ("LEAN.TXT held [%s]\n", buf);
    return 0;
}
