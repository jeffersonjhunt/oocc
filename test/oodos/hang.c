/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: a program that never ends, for the harness's hang check (test/oodos/run.sh, fix/oodosrun-hang). HANG stop
** stops the CPU (STP), as a program gone astray did when HEAPRAND at seed 7 lost its heap: the CPU then runs no more
** cycles, and oodosrun, which waited for its cycles to reach the run's limit, waited for ever. HANG spin loops
** with the CPU running. Each says its line first, so the run is seen to have started. HANG stop waits a tenth of a
** second of the machine's time before STP: from OODOS 2.3 the console's call returns with the line's last bytes still
** in COM1's transmitter, and a CPU stopped at once would leave them unsent.
*/

#include <stdio.h>
#include <time.h>

int main (int argc, char** argv)
{
    const char* How = argc > 1 ? argv[1] : "spin";

    printf ("hang: %s\n", How);
    fflush (stdout);
    if (How[0] == 's' && How[1] == 't') {
        clock_t T = clock ();
        while (clock () - T < CLOCKS_PER_SEC / 10) {
        }
        __asm__ ("stp");
    }
    for (;;) {
    }
}
