/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C4(c): malloc's blocks (plans/c4-large-data.md, C4(c) point 4 and tests). The heap is filled with blocks,
** each written whole and checked, freed in an order that leaves holes, and reused; the smallest blocks are freed
** and taken again, as a free block keeps its next pointer in its bytes (4 in the large model); and when all is
** freed, the heap is as it was. In the large model the heap is a bank of its own (bank 4 under run816,
** native816-large.cfg), and each block must be in it, none ending at its last byte, $04FFFF (spec/abi-65816.md
** 9.3). Seen to fail (each in a scratch copy): the smallest block left 4 bytes in the large model (a free block's
** next pointer runs into the next block's size: 13), the heap given its bank's last byte too (its end wraps to the
** bank's start: 1), and the heap moved 16 bytes up its bank, so that it crosses into the next (4); and before
** _heapmaxavail() was held to what malloc() takes, in the large model (14). expect: 42 */
#include <stdlib.h>
#include <string.h>

#define MAX 80

static unsigned char* P[MAX];
static unsigned Size[MAX];

/* 0 if p is a block of n bytes where the heap must put it */
static int Bad (const unsigned char* p, unsigned n)
{
#ifdef __OOCC_LARGE__
    unsigned long a = (unsigned long) p;
    if ((a >> 16) != 4) return 1;                       /* the heap's bank */
    if (a + n - 1 > 0x04FFFEUL) return 1;               /* not its last byte */
#else
    (void) p;
    (void) n;
#endif
    return 0;
}

int main (void)
{
    size_t avail = _heapmemavail ();
    unsigned i, j, count = 0;
    unsigned char* t[6];

    /* What _heapmaxavail() reports, malloc() gives, on an empty heap too (review F2: the large model's 65,532 was
    ** past the 0xFFF0 malloc takes) */
    {
        void* q = malloc (_heapmaxavail ());
        if (q == 0) return 14;
        free (q);
        if (_heapmemavail () != avail) return 15;
    }

    /* Fill the heap: 997-byte blocks (odd: the block's rounding), then the largest that is left */
    while (count < MAX - 1 && (P[count] = malloc (997)) != 0) {
        Size[count++] = 997;
    }
    if (count < 2) return 1;
    Size[count] = _heapmaxavail ();
    if (Size[count] != 0) {
        if ((P[count] = malloc (Size[count])) == 0) return 2;
        ++count;
    }
    if (malloc (1) != 0 && _heapmaxavail () != 0) return 3;
    for (i = 0; i < count; ++i) {
        if (Bad (P[i], Size[i])) return 4;
        memset (P[i], (unsigned char) i, Size[i]);
    }
    for (i = 0; i < count; ++i) {
        for (j = 0; j < Size[i]; j += 97) {
            if (P[i][j] != (unsigned char) i) return 5;
        }
        if (P[i][Size[i] - 1] != (unsigned char) i) return 6;
    }
    /* Holes: every other block freed, then taken again, at the same places */
    for (i = 0; i + 1 < count; i += 2) {
        free (P[i]);
    }
    for (i = 0; i + 1 < count; i += 2) {
        unsigned char* q = malloc (997);
        if (q == 0 || Bad (q, 997)) return 7;
        for (j = 0; j + 1 < count && P[j] != q; j += 2) {
        }
        if (j + 1 >= count) return 8;                   /* not one of the holes */
        memset (q, 0xC3, 997);
    }
    for (i = 1; i < count; i += 2) {
        if (P[i][0] != (unsigned char) i || P[i][Size[i] - 1] != (unsigned char) i) return 9;
    }
    for (i = 0; i < count; ++i) {
        free (P[i]);
    }
    if (_heapmemavail () != avail) return 10;

    /* The smallest blocks, freed in turn and taken again: each free block's next pointer stays in its own bytes */
    for (i = 0; i < 6; ++i) {
        if ((t[i] = malloc (1 + (i & 1))) == 0) return 11;
        t[i][0] = (unsigned char) (0x40 + i);
    }
    free (t[0]);
    free (t[2]);
    free (t[4]);
    if (t[1][0] != 0x41 || t[3][0] != 0x43 || t[5][0] != 0x45) return 12;
    free (t[1]);
    free (t[3]);
    free (t[5]);
    /* all of it one block again: as large as malloc() takes, or the heap less a block's header */
    if (_heapmemavail () != avail || _heapmaxavail () + 3 < (avail > 0xFFF3u? 0xFFF3u : avail)) return 13;
    return 42;
}
