/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: a program that never ends, for the harness's hang check (test/oodos/run.sh, fix/oodosrun-hang). HANG stop
** stops the CPU (STP), as a program gone astray did when HEAPRAND at seed 7 lost its heap: the CPU then runs no more
** cycles, and oodosrun, which waited for its cycles to reach the run's limit, waited for ever. HANG spin loops
** with the CPU running. Each says its line first, so the run is seen to have started.
*/

#include <stdio.h>

int main (int argc, char** argv)
{
    const char* How = argc > 1 ? argv[1] : "spin";

    printf ("hang: %s\n", How);
    fflush (stdout);
    if (How[0] == 's' && How[1] == 't') {
        __asm__ ("stp");
    }
    for (;;) {
    }
}
