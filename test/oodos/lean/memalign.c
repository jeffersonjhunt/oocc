/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: posix_memalign at an arena's edge (plans/memalign.md, L1). It asks
** malloc for more than Size, the alignment's slack and a free block's room,
** and must judge an arena block or a block of its own as malloc does: from
** the block that holds them, header and rounding included. At alignments 2,
** 4, 16 and 256, for every Size from 4060 to 4100, and every Size that with
** the alignment makes 4060 to 4100 (where each alignment's edge is), the
** block must be aligned, hold its Size bytes, and come back on free(): it is
** taken and freed again 20 times, and under OODOS the pages free (MEM_INFO),
** the blocks the program holds and the arenas' free bytes must then be as
** they were after the first free(). Under OODOS, bank 0's low page
** ($00:0000-$00:00FF), which a program can read, must not change: a block of
** its own taken for an arena block was written through a null arena there.
** Built by the host's gcc it checks the same blocks with the host's
** posix_memalign (asked for at least a pointer's alignment, as POSIX needs)
** and prints the same lines (test/oodos/run.sh compares them).
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FIRST   4060u
#define LAST    4100u
#define AGAIN   20

static const unsigned Aligns[] = { 2, 4, 16, 256 };
static unsigned Fails;

static int Take (void** Q, unsigned Align, unsigned Size)
{
#ifndef __OODOS__
    if (Align < sizeof (void*)) {
        Align = sizeof (void*);
    }
#endif
    return posix_memalign (Q, Align, Size) != 0 || *Q == 0;
}

static void Fail (unsigned Align, unsigned Size, const char* What)
{
    if (++Fails <= 8) {
        printf ("posix_memalign at %u, %u bytes: %s\n", Align, Size, What);
    }
}

#ifdef __OODOS__
#include <oodos.h>

static unsigned char Low[256];
static unsigned LowChanged;

static const unsigned char* Bank0 (void)
{
    static unsigned long Zero;
    return (const unsigned char*) Zero;
}

/* What the program holds: OODOS's free pages, its blocks, the arenas' free bytes */
static void Held (unsigned* H)
{
    struct oodos_mem_info I;

    I.len = sizeof (I);
    oodos_callp (MEM_INFO, &I);
    H[0] = I.free;
    H[1] = I.blocks;
    H[2] = _heapmemavail ();
}
#endif

int main (void)
{
    unsigned i;
    unsigned Align;
    unsigned Size;
    unsigned k;
    unsigned n;
    unsigned char* P;
    void* Q;
#ifdef __OODOS__
    unsigned Before[3];
    unsigned After[3];

    memcpy (Low, Bank0 (), sizeof (Low));
#endif

    for (i = 0; i < sizeof (Aligns) / sizeof (Aligns[0]); ++i) {
        Align = Aligns[i];
        for (Size = FIRST - Align; Size <= LAST; ++Size) {
            if (Size > LAST - Align && Size < FIRST) {
                continue;
            }
            if (Take (&Q, Align, Size)) {
                Fail (Align, Size, "no block");
                continue;
            }
            P = Q;
            if (((unsigned long) P & (Align - 1)) != 0) {
                Fail (Align, Size, "not aligned");
            }
            for (k = 0; k < Size; ++k) {
                P[k] = (unsigned char) (k + Size + Align);
            }
            for (k = 0; k < Size && P[k] == (unsigned char) (k + Size + Align); ++k) {
            }
            if (k != Size) {
                Fail (Align, Size, "its bytes don't read back");
            }
            free (P);
#ifdef __OODOS__
            Held (Before);
#endif
            for (n = 0; n < AGAIN; ++n) {
                if (Take (&Q, Align, Size)) {
                    break;
                }
                free (Q);
            }
            if (n != AGAIN) {
                Fail (Align, Size, "no block again after free()");
            }
#ifdef __OODOS__
            Held (After);
            if (memcmp (Before, After, sizeof (Before)) != 0) {
                Fail (Align, Size, "free() didn't give it back");
            }
            if (LowChanged == 0 && memcmp (Low, Bank0 (), sizeof (Low)) != 0) {
                LowChanged = 1;
                Fail (Align, Size, "bank 0's low page changed");
            }
#endif
        }
    }
    printf ("posix_memalign at 2, 4, 16 and 256, %u to %u bytes, and that less the alignment: %s\n", FIRST, LAST,
            Fails == 0 ? "aligned, written, and given back" : "FAILED");
    return Fails != 0;
}
