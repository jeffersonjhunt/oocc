/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc on the OO-2, a study (plans/oocc-on-oo2.md): a heap for run816, so
** that ca65 and ld65 can run there: over run816's banks 4 and 7 to 15, in
** place of the library's one bank. Blocks come in power-of-two classes from
** 8 bytes, each class a free list, so malloc and free are O(1); a new block
** is cut from the banks in turn, within one bank. A block's 2-byte header
** holds its class. At exit it says on stderr how much it took from the banks.
*/

#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>



static unsigned long Used;              /* Bytes taken from the banks */
static unsigned long Count;             /* malloc calls */
static unsigned long Next = 0x040000UL; /* The next block's address */
static void* Free[14];                  /* Class C's free list: blocks of 8 << C bytes */



static void Report (void)
/* The heap's use, on stderr */
{
    fprintf (stderr, "heap: %lu bytes taken, %lu mallocs\n", Used, Count);
}



static unsigned long NextBank (unsigned long B)
/* The bank after B's that the heap may use: 4, then 7 to 15 */
{
    B = (B & 0xFF0000UL) + 0x10000UL;
    if (B == 0x050000UL) {
        B = 0x070000UL;
    }
    return B;
}



void* malloc (size_t Size)
{
    unsigned C = 0;
    unsigned long Need;
    unsigned long Limit;
    unsigned char* P;

    if (Size == 0 || Size > 0xF000u) {
        return 0;
    }
    if (Count++ == 0) {
        atexit (Report);
    }
    while ((8UL << C) < (unsigned long) Size + 2) {
        ++C;
    }
    if (Free[C] != 0) {
        P = Free[C];
        Free[C] = *(void**) P;
        return P;
    }
    Need = 8UL << C;
    /* Bank 15's last page is run816's mailbox */
    Limit = (Next & 0xFF0000UL) + ((Next & 0xFF0000UL) == 0x0F0000UL ? 0xFF00UL : 0xFFFFUL);
    if (Next + Need > Limit) {
        Next = NextBank (Next);
        if (Next > 0x0F0000UL) {
            return 0;
        }
    }
    P = (unsigned char*) Next;
    P[0] = (unsigned char) C;
    P[1] = 0;
    Next += Need;
    Used += Need;
    return P + 2;
}



void free (void* P)
{
    unsigned C;

    if (P == 0) {
        return;
    }
    C = ((unsigned char*) P)[-2];
    *(void**) P = Free[C];
    Free[C] = P;
}



void* calloc (size_t N, size_t Size)
{
    unsigned long T = (unsigned long) N * Size;
    void* P = T > 0xF000UL ? 0 : malloc ((size_t) T);

    if (P != 0) {
        memset (P, 0, (size_t) T);
    }
    return P;
}



void* realloc (void* Old, size_t Size)
{
    void* P;
    unsigned long Room;

    if (Old == 0) {
        return malloc (Size);
    }
    Room = (8UL << ((unsigned char*) Old)[-2]) - 2;
    if (Size <= Room) {
        return Old;
    }
    P = malloc (Size);
    if (P != 0) {
        memcpy (P, Old, (size_t) Room);
        free (Old);
    }
    return P;
}
