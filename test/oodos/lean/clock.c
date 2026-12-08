/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: the lean start (plans/lean-start.md). clock() counts from the
** program's start: crt0 reads the start's milliseconds itself, before main,
** with or without argv. At main's start it is under a quarter of a second
** (the machine's own count, since it started, is far past it), and it goes
** on.
*/

#include <stdio.h>
#include <time.h>

int main (void)
{
    clock_t c0 = clock ();
    clock_t c1;
    unsigned long spins = 0;

    printf ("clock at main's start: %s\n",
            (unsigned long) c0 < CLOCKS_PER_SEC / 4 ? "under a quarter of a second" : "a quarter of a second or more");
    do {
        c1 = clock ();
        ++spins;
    } while (c1 - c0 < CLOCKS_PER_SEC / 20 && spins < 100000000UL);
    printf ("a twentieth of a second on: %s\n", c1 - c0 >= CLOCKS_PER_SEC / 20 ? "yes" : "no");
    return 0;
}
