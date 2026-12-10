/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc on the OO-2 (plans/oocc-on-oo2.md, question 3): a host tool's malloc,
** free and realloc calls (replay.py's file, from mtrace.c's trace) made again
** by an OODOS program, for the heap's cycles on the 65816.
**
**     REPLAY [-n] FILE
**
** With -n it reads the file and does everything but the calls, so that the
** heap's own cycles are a run's less a -n run's (replay.sh). The slots'
** pointers are in blocks of OODOS's own (MEM_ALLOC), outside the heap. At the
** end it says the records, the calls that failed, and the pages and blocks
** the program holds from OODOS (its slots' blocks left out), at the end and
** at the most, sampled every 1,024 records.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <oodos.h>

#define PER     8192u           /* Slots a block of OODOS's: 32 KB of pointers */
#define TABLES  32u

static void** Table[TABLES];
static unsigned Tables;
static unsigned char Buf[4092]; /* 682 records */

static unsigned long Le (const unsigned char* P, unsigned N)
{
    unsigned long V = 0;

    while (N-- != 0) {
        V = (V << 8) | P[N];
    }
    return V;
}

static void Held (unsigned* Pages, unsigned* Blocks)
{
    struct oodos_mem_info I;

    I.len = sizeof (I);
    oodos_callp (MEM_INFO, &I);
    *Pages = I.bpages - Tables * (PER * 4u / 256u);
    *Blocks = I.blocks - Tables;
}

int main (int argc, char** argv)
{
    struct oodos_mem_alloc B;
    FILE* F;
    int Dry = 0;
    unsigned long Slots;
    unsigned long Recs;
    unsigned long R = 0;
    unsigned long Failed = 0;
    unsigned long N;
    unsigned Size;
    unsigned Have = 0;
    unsigned At = 0;
    unsigned Pages, Blocks, MaxPages = 0, MaxBlocks = 0;
    void** P;
    void* Q;

    if (argc > 1 && strcmp (argv[1], "-n") == 0) {
        Dry = 1;
        --argc;
        ++argv;
    }
    if (argc != 2 || (F = fopen (argv[1], "rb")) == 0 || fread (Buf, 1, 12, F) != 12 ||
        memcmp (Buf, "RPLY", 4) != 0) {
        printf ("usage: REPLAY [-n] FILE (a file from replay.py)\n");
        return 2;
    }
    Slots = Le (Buf + 4, 4);
    Recs = Le (Buf + 8, 4);
    for (Tables = 0; (unsigned long) Tables * PER < Slots; ++Tables) {
        B.len = sizeof (B);
        B.flags = 0;
        B.pages = PER * 4u / 256u;
        B.bank = 0;
        if (Tables == TABLES || oodos_callp (MEM_ALLOC, &B) != 0) {
            printf ("no room for %lu slots\n", Slots);
            return 2;
        }
        Table[Tables] = (void**) (((unsigned long) oodos_x << 16) | oodos_a);
        memset (Table[Tables], 0, PER * 4u);
    }

    for (R = 0; R < Recs; ++R) {
        if (At == Have) {
            Have = (unsigned) fread (Buf, 1, sizeof (Buf), F);
            At = 0;
            if (Have < 6) {
                break;
            }
        }
        N = Le (Buf + At + 1, 3);
        Size = (unsigned) Le (Buf + At + 4, 2);
        P = &Table[(unsigned) (N >> 13)][(unsigned) N & (PER - 1)];
        if (!Dry) {
            switch (Buf[At]) {
                case 'M':
                    if ((*P = malloc (Size)) == 0) {
                        ++Failed;
                    }
                    break;
                case 'F':
                    free (*P);
                    *P = 0;
                    break;
                default:
                    if ((Q = realloc (*P, Size)) == 0) {
                        ++Failed;
                    } else {
                        *P = Q;
                    }
                    break;
            }
        }
        At += 6;
        if ((R & 1023) == 0) {
            Held (&Pages, &Blocks);
            if (Pages > MaxPages) {
                MaxPages = Pages;
                MaxBlocks = Blocks;
            }
        }
    }
    Held (&Pages, &Blocks);
    if (Pages > MaxPages) {
        MaxPages = Pages;
        MaxBlocks = Blocks;
    }
    printf ("%s%lu of %lu records, %lu calls failed; held at the end %u pages in %u blocks, at most %u in %u\n",
            Dry ? "(read only) " : "", R, Recs, Failed, Pages, Blocks, MaxPages, MaxBlocks);
    return 0;
}
