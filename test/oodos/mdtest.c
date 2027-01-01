/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#293: MDTEST.816, built with -muldiv, the program test/oodos/threads.cpp
** runs for muldiv_two_cpus and muldiv_needs_rev7. Four threads, on OODOS's
** two CPUs, each multiply and divide at 16, 32 and 64 bits on the
** NorthBridge's unit, every operand its own (a multiplier of the thread's),
** and check each result by additions alone: i * y is the running sum of y, so
** the product, its quotient by y and the remainder of it plus a little are
** known without the unit. A result another thread's operation left (the
** other CPU's, or another thread's on this CPU that came between the stores
** and the loads) is wrong. Says "mdtest: id N code=0xCCCCCC" (a function's
** address, for the harness's look at where each CPU is), then "mdtest: W
** wrong of R" and "mdtest: done". On a chipset without the unit it says
** nothing of its own: the library's start-up check stops it first.
*/

#include <stdio.h>
#include <threads.h>
#include <oodos.h>

#define THREADS 4
#define ROUNDS  6000U

static const unsigned Y16[THREADS] = { 3, 5, 7, 9 };
static const unsigned long Y32[THREADS] = { 100003UL, 200017UL, 300007UL, 400009UL };
static const unsigned long long Y64[THREADS] = {
    0x100000007ULL, 0x200000011ULL, 0x300000013ULL, 0x400000017ULL
};
static volatile unsigned Wrong[THREADS];

static int Worker (void* p)
{
    unsigned k = (unsigned) (unsigned long) p;
    unsigned i, r3 = 0, p16 = 0, bad = 0;
    unsigned long p32 = 0;
    unsigned long long p64 = 0;

    /* p16, p32 and p64: i times the thread's multipliers, by additions; r3: i's remainder by 3, counted */
    for (i = 0; i < ROUNDS; ++i) {
        volatile unsigned a16 = i, y16 = Y16[k], s16 = p16 + r3;
        volatile unsigned long a32 = i, y32 = Y32[k], s32 = p32 + 5;
        volatile unsigned long long a64 = i, y64 = Y64[k], s64 = p64 + 11;

        bad += a16 * y16 != p16;
        bad += s16 / y16 != i;
        bad += s16 % y16 != r3;
        bad += a32 * y32 != p32;
        bad += s32 / y32 != i;
        bad += s32 % y32 != 5;
        bad += a64 * y64 != p64;
        bad += s64 / y64 != i;
        bad += s64 % y64 != 11;
        p16 += Y16[k];
        p32 += Y32[k];
        p64 += Y64[k];
        r3 = r3 == 2? 0 : r3 + 1;
    }
    Wrong[k] = bad;
    return 0;
}

int main (void)
{
    thrd_t t[THREADS];
    unsigned k;
    unsigned long wrong = 0;

    printf ("mdtest: id %u code=0x%06lx\n", oodos_pid, (unsigned long) Worker);
    for (k = 0; k < THREADS; ++k) {
        thrd_create (&t[k], Worker, (void*) (unsigned long) k);
    }
    for (k = 0; k < THREADS; ++k) {
        thrd_join (t[k], 0);
        wrong += Wrong[k];
    }
    printf ("mdtest: %lu wrong of %lu\n", wrong, (unsigned long) THREADS * ROUNDS * 9);
    puts ("mdtest: done");
    return 0;
}
