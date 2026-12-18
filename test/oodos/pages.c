/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** pages.c: test/oodos/profile.sh's program for oodosrun -m (oocc issue 61):
** blocks taken from OODOS by MEM_ALLOC and given back, the most held at
** once counted by the program itself from MEM_INFO after each call, and
** said as "pages N blocks K", for the harness's count from outside to be
** checked against.
*/
#include <stdio.h>
#include <oodos.h>

static unsigned Pages, Blocks;  /* The most held at once, by MEM_INFO */

static void Count (void)
{
    struct oodos_mem_info I;
    I.len = sizeof (I);
    if (oodos_callp (MEM_INFO, &I) == 0) {
        if (I.bpages > Pages) {
            Pages = I.bpages;
        }
        if (I.blocks > Blocks) {
            Blocks = I.blocks;
        }
    }
}

static unsigned long Alloc (unsigned N)
{
    struct oodos_mem_alloc B;
    B.len = sizeof (B);
    B.flags = 0;
    B.pages = N;
    B.bank = 0;
    if (oodos_callp (MEM_ALLOC, &B) != 0) {
        return 0;
    }
    Count ();
    return ((unsigned long) oodos_x << 16) | oodos_a;
}

static void Free (unsigned long P)
{
    oodos_callp (MEM_FREE, (void*) P);
    Count ();
}

int main (void)
{
    unsigned long A, B, C;
    printf ("pages:\n");          /* (whatever stdout takes, taken first) */
    Count ();
    A = Alloc (3);
    B = Alloc (5);
    Free (A);
    C = Alloc (2);
    if (!A || !B || !C) {
        printf ("MEM_ALLOC failed\n");
        return 1;
    }
    Free (B);
    Free (C);
    printf ("pages %u blocks %u\n", Pages, Blocks);
    return 0;
}
