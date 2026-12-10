/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: the heap under a random mix of malloc, calloc, realloc,
** posix_memalign and free (fix/ooclib-malloc: blocks in size classes, joined
** to their free neighbours by their headers and feet, with no walk). 64
** slots, each holding a block filled with a pattern of its own; each step
** frees or reallocates one (its bytes checked first, and after a realloc the
** bytes it kept) or takes one of 1 to 64, 65 to 600 or 601 to 5,000 bytes
** (the last past an arena, a block of its own; posix_memalign's at 2 to
** 256, on the host at least a pointer's alignment). A block's bytes overwritten
** by another's, or a block that isn't aligned, fails. Everything is then
** freed, and the same steps are run again: under OODOS the program must hold
** the same blocks and pages from OODOS (MEM_INFO) and the arenas the same
** free bytes after both, so every block freed was joined back to its
** neighbours and taken again. Built by the host's gcc it takes the same
** blocks and prints the same line (test/oodos/run.sh compares them).
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SLOTS   64
#define STEPS   1500

static unsigned char* Slot[SLOTS];
static unsigned Len[SLOTS];
static unsigned char Mark[SLOTS];
static unsigned Fails;
static unsigned long Seed;

static unsigned Next (unsigned Range)
{
    Seed = Seed * 1103515245UL + 12345UL;
    return (unsigned) ((Seed >> 16) % Range);
}

static void Fail (unsigned Step, const char* What)
{
    if (++Fails <= 8) {
        printf ("step %u: %s\n", Step, What);
    }
}

static void Fill (unsigned i, unsigned From)
{
    unsigned k;

    for (k = From; k < Len[i]; ++k) {
        Slot[i][k] = (unsigned char) (Mark[i] + k * 7u);
    }
}

static int Same (unsigned i, unsigned Count)
{
    unsigned k;

    for (k = 0; k < Count; ++k) {
        if (Slot[i][k] != (unsigned char) (Mark[i] + k * 7u)) {
            return 0;
        }
    }
    return 1;
}

static unsigned Size (void)
{
    switch (Next (8)) {
        case 0:     return 601 + Next (4400);
        case 1:
        case 2:     return 65 + Next (536);
        default:    return 1 + Next (64);
    }
}

static void Steps (void)
{
    unsigned Step;
    unsigned i;
    unsigned n;
    unsigned Align;
    void* P;

    Seed = 1;
    for (Step = 1; Step <= STEPS; ++Step) {
        i = Next (SLOTS);
        if (Slot[i] != 0) {
            if (!Same (i, Len[i])) {
                Fail (Step, "a block's bytes changed");
            }
            if (Next (3) == 0) {
                n = Size ();
                P = realloc (Slot[i], n);
                if (P == 0) {
                    Fail (Step, "realloc gave no block");
                    continue;
                }
                Slot[i] = P;
                if (!Same (i, n < Len[i]? n : Len[i])) {
                    Fail (Step, "realloc didn't keep the bytes");
                }
                Len[i] = n;
                Fill (i, 0);
            } else {
                free (Slot[i]);
                Slot[i] = 0;
            }
            continue;
        }
        Len[i] = Size ();
        Mark[i] = (unsigned char) Step;
        switch (Next (6)) {
            case 0:
                Align = 2u << Next (8);
#ifndef __OODOS__
                if (Align < sizeof (void*)) {
                    Align = sizeof (void*);
                }
#endif
                if (posix_memalign (&P, Align, Len[i]) != 0) {
                    P = 0;
                } else if (((unsigned long) P & (Align - 1)) != 0) {
                    Fail (Step, "posix_memalign's block isn't aligned");
                }
                break;
            case 1:
                P = calloc (Len[i], 1);
                if (P != 0) {
                    for (n = 0; n < Len[i] && ((unsigned char*) P)[n] == 0; ++n) {
                    }
                    if (n != Len[i]) {
                        Fail (Step, "calloc's block isn't zero");
                    }
                }
                break;
            default:
                P = malloc (Len[i]);
                break;
        }
        if (P == 0) {
            Fail (Step, "no block");
            continue;
        }
        Slot[i] = P;
        Fill (i, 0);
    }
    for (i = 0; i < SLOTS; ++i) {
        if (Slot[i] != 0 && !Same (i, Len[i])) {
            Fail (STEPS, "a block's bytes changed");
        }
        free (Slot[i]);
        Slot[i] = 0;
    }
}

#ifdef __OODOS__
#include <oodos.h>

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

int main (void)
{
#ifdef __OODOS__
    unsigned First[3];
    unsigned Again[3];
#endif

    Steps ();
#ifdef __OODOS__
    Held (First);
#endif
    Steps ();
#ifdef __OODOS__
    Held (Again);
    if (memcmp (First, Again, sizeof (First)) != 0) {
        printf ("after the steps again: %u blocks, %u pages, %u bytes free, not %u, %u, %u\n",
                Again[0], Again[1], Again[2], First[0], First[1], First[2]);
        ++Fails;
    }
#endif
    printf ("%u steps of malloc, calloc, realloc, posix_memalign and free, twice: %s\n", STEPS,
            Fails == 0 ? "every block kept its bytes, and the heap came back as it was" : "FAILED");
    return Fails != 0;
}
