/*
** oocc: _heapmaxavail under OODOS reports what malloc gives from the arenas'
** free blocks (plans/heapmaxavail.md). After each step of a range of
** allocations and frees, malloc (_heapmaxavail ()) must succeed without the
** program's OODOS blocks (MEM_INFO) growing, and malloc of one byte more must
** not be met from the free blocks: it is the largest. The first step leaves
** the first arena's one free block of 4,084 bytes, a 16-page arena's whole,
** where malloc (4082), its bytes less the header, isn't put: ArenaNeed sends
** it to a block of its own (an arena block, header included, is at most
** 4,082 bytes). The program says so if the block isn't 4,084 bytes.
** Built by the host's gcc it takes the same blocks and prints the same line
** (test/oodos/run.sh compares them).
*/

#include <stdio.h>
#include <stdlib.h>

#define HOLD    12
#define STEPS   48

static unsigned Fails;
static unsigned long Seed = 1;

static unsigned Next (unsigned Range)
{
    Seed = Seed * 1103515245UL + 12345UL;
    return (unsigned) ((Seed >> 16) % Range);
}

#ifdef __OODOS__
#include <oodos.h>

static unsigned Blocks (void)
{
    struct oodos_mem_info I;

    I.len = sizeof (I);
    oodos_callp (MEM_INFO, &I);
    return I.blocks;
}

static void Fail (unsigned Step, unsigned Max, const char* What)
{
    if (++Fails <= 8) {
        printf ("step %u, _heapmaxavail %u: %s\n", Step, Max, What);
    }
}

static void Check (unsigned Step)
{
    unsigned Max = _heapmaxavail ();
    unsigned Before = Blocks ();
    void* P;

    if (Max == 0) {
        return;
    }
    P = malloc (Max);
    if (P == 0) {
        Fail (Step, Max, "malloc of it failed");
    } else if (Blocks () != Before) {
        Fail (Step, Max, "malloc of it asked OODOS for a block");
    }
    free (P);
    Before = Blocks ();
    P = malloc (Max + 1);
    if (P != 0 && Blocks () == Before) {
        Fail (Step, Max, "malloc of a byte more didn't ask OODOS: not the largest");
    }
    free (P);
}
#else
#define Check(Step)
#endif

int main (void)
{
    static void* Held[HOLD];
    unsigned Step;
    unsigned i;
    void* P;

    /* One arena, all free: its one block of 4,084 bytes (a block of 4,000
    ** is too big for an arena of fewer than 16 pages, which the data bank may
    ** step down to)
    */
    P = malloc (4000);
    free (P);
#ifdef __OODOS__
    if (_heapmemavail () != 4084) {
        printf ("the first arena's free bytes: %u, not 4,084\n", _heapmemavail ());
        ++Fails;
    }
#endif
    Check (0);

    /* Blocks of 1 to 5,000 bytes (some of their own), taken and freed */
    for (Step = 1; Step <= STEPS; ++Step) {
        i = Next (HOLD);
        if (Held[i] != 0) {
            free (Held[i]);
            Held[i] = 0;
        } else {
            Held[i] = malloc (Next (5000) + 1);
            if (Held[i] == 0) {
                printf ("step %u: no block\n", Step);
                ++Fails;
            }
        }
        Check (Step);
    }
    for (i = 0; i < HOLD; ++i) {
        free (Held[i]);
    }
    Check (STEPS + 1);

    printf ("malloc (_heapmaxavail ()) after %u steps of malloc and free: %s\n", STEPS,
            Fails == 0 ? "met from the free blocks, and the largest" : "FAILED");
    return Fails != 0;
}
