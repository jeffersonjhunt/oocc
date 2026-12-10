/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: posix_memalign of a few bytes at a large alignment, at every start
** the block it asks malloc for can have (fix/ooclib-malloc; HEAPRAND at seed
** 7 found it). posix_memalign takes a block of Room bytes, finds the first
** aligned start in it with room for a free block before it, gives that gap
** back and trims the rest to the block the caller's bytes need, which is
** never less than an arena's smallest block, 12 bytes, however few they are.
** Room was reckoned from the bytes asked for, not from that block, so a
** Size of 1 to 10 whose aligned start fell 8 or 10 bytes from the block's
** left less than 12 after the gap: the trim then made a block of nearly 64K
** over the arena's neighbours, and the heap was lost (a fault, or a list
** that ran in a circle for ever).
**
** Here a block of N bytes is taken first, so the block posix_memalign asks
** for starts N's block further into the arena: N steps that start by 2
** bytes across a whole alignment. For each alignment 16 to 256 and Size 1
** to 10, at each start: the block must be aligned, hold its bytes, leave
** the first block's bytes as they were, and come back on free(); under
** OODOS the program must then hold the same pages from OODOS (MEM_INFO) and
** the arenas the same free bytes as after the first round. Built by the
** host's gcc it checks the same with the host's heap and prints the same
** line (test/oodos/run.sh compares them).
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SIZES   10u

static const unsigned Aligns[] = { 16, 32, 64, 128, 256 };
static unsigned Fails;

static void Fail (unsigned Align, unsigned Size, unsigned N, const char* What)
{
    if (++Fails <= 8) {
        printf ("posix_memalign at %u, %u bytes, after %u: %s\n", Align, Size, N, What);
    }
}

#ifdef __OODOS__
#include <oodos.h>

/* What the program holds: its blocks and pages from OODOS, the arenas' free bytes */
static void Held (unsigned* H)
{
    struct oodos_mem_info I;

    I.len = sizeof (I);
    oodos_callp (MEM_INFO, &I);
    H[0] = I.blocks;
    H[1] = I.bpages;
    H[2] = _heapmemavail ();
}
#endif

static void Round (void)
{
    unsigned i;
    unsigned Align;
    unsigned Size;
    unsigned N;
    unsigned k;
    unsigned char* First;
    unsigned char* P;
    void* Q;

    for (i = 0; i < sizeof (Aligns) / sizeof (Aligns[0]); ++i) {
        Align = Aligns[i];
        for (Size = 1; Size <= SIZES; ++Size) {
            for (N = 10; N <= 10 + Align; N += 2) {
                if ((First = malloc (N)) == 0) {
                    Fail (Align, Size, N, "no first block");
                    continue;
                }
                memset (First, 0xA5, N);
#ifdef __OODOS__
                if (posix_memalign (&Q, Align, Size) != 0) {
#else
                if (posix_memalign (&Q, Align < sizeof (void*)? sizeof (void*) : Align, Size) != 0) {
#endif
                    Fail (Align, Size, N, "no block");
                    free (First);
                    continue;
                }
                P = Q;
                if (((unsigned long) P & (Align - 1)) != 0) {
                    Fail (Align, Size, N, "not aligned");
                }
                for (k = 0; k < Size; ++k) {
                    P[k] = (unsigned char) (k + Size + Align);
                }
                for (k = 0; k < Size && P[k] == (unsigned char) (k + Size + Align); ++k) {
                }
                if (k != Size) {
                    Fail (Align, Size, N, "its bytes don't read back");
                }
                for (k = 0; k < N && First[k] == 0xA5; ++k) {
                }
                if (k != N) {
                    Fail (Align, Size, N, "the first block's bytes changed");
                }
                free (P);
                free (First);
            }
        }
    }
}

int main (void)
{
#ifdef __OODOS__
    unsigned Before[3];
    unsigned After[3];
#endif

    Round ();
#ifdef __OODOS__
    Held (Before);
#endif
    Round ();
#ifdef __OODOS__
    Held (After);
    if (memcmp (Before, After, sizeof (Before)) != 0) {
        printf ("after the second round: %u blocks, %u pages, %u bytes free, not %u, %u, %u\n",
                After[0], After[1], After[2], Before[0], Before[1], Before[2]);
        ++Fails;
    }
#endif
    printf ("posix_memalign at 16 to 256, 1 to %u bytes, at every start: %s\n", SIZES,
            Fails == 0 ? "aligned, written, and given back" : "FAILED");
    return Fails != 0;
}
