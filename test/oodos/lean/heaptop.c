/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: the heap's top under OODOS (oocc issue 80, design B): the free end
** of an arena, out of the lists, that malloc() cuts its blocks from by
** moving its start. Checked, in a heap of its own (nothing is printed until
** the end, so stdio takes no block before):
**
** - malloc(0) gives 0 and free(0) does nothing: the free bytes as they were;
** - a block taken from the top lies just after the one before it, and freed
**   it moves the top back: the free bytes grow by its block, and the next
**   malloc of its size gives it again;
** - realloc of the block just before the top grows it in place, at the same
**   address with its bytes kept, and shrunk its end goes back to the top;
** - posix_memalign at 2 to 256 next to the top, freed, leaves the free
**   bytes as they were and the top where it was;
** - with OODOS's memory taken (MEM_ALLOC, as heapmax.c does) and the top
**   partly used, _heapmaxavail is the top's largest block: malloc of it
**   succeeds and of a byte more fails, with ENOMEM;
** - with the top used up too, malloc fails with ENOMEM and leaves the heap
**   as it was: freeing a block brings its bytes back, and taking it again
**   gives the same address; with OODOS's memory given back, malloc works.
**
** Built by the host's gcc it checks what any heap must (free(0), realloc's
** bytes, posix_memalign's alignment) and prints the same line
** (test/oodos/run.sh compares them).
*/

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char* Failed;      /* The first check that failed */
static unsigned Fails;

static void Check (int Ok, const char* What)
{
    if (!Ok && Fails++ == 0) {
        Failed = What;
    }
}

static int Same (const unsigned char* P, unsigned Count, unsigned char Mark)
{
    unsigned k;

    for (k = 0; k < Count; ++k) {
        if (P[k] != (unsigned char) (Mark + k)) {
            return 0;
        }
    }
    return 1;
}

static void Fill (unsigned char* P, unsigned Count, unsigned char Mark)
{
    unsigned k;

    for (k = 0; k < Count; ++k) {
        P[k] = (unsigned char) (Mark + k);
    }
}

#ifdef __OODOS__
#include <oodos.h>

#define TAKES   256

static unsigned long Taken[TAKES];      /* OODOS's memory, taken by the program */
static unsigned Takes;

static unsigned long Addr (const void* P)
{
    return (unsigned long) P;
}

static unsigned BLK (unsigned Size)
/* The arena block heap.c takes for Size bytes: a 2-byte header, even, at
** least 12
*/
{
    Size = (Size + 3u) & ~1u;
    return Size < 12u? 12u : Size;
}

/* All of OODOS's memory, MEM_ALLOC of its largest free run until none is
** left: 0 if it couldn't be
*/
static int TakeAll (void)
{
    struct oodos_mem_info I;
    struct oodos_mem_alloc B;

    for (;;) {
        I.len = sizeof (I);
        oodos_callp (MEM_INFO, &I);
        if (I.largest1 == 0) {
            return 1;
        }
        B.len = sizeof (B);
        B.flags = 0;
        B.pages = I.largest1;
        B.bank = 0;
        if (Takes == TAKES || oodos_callp (MEM_ALLOC, &B) != 0) {
            return 0;
        }
        Taken[Takes++] = ((unsigned long) oodos_x << 16) | oodos_a;
    }
}

static void GiveBack (void)
{
    while (Takes != 0) {
        oodos_callp (MEM_FREE, (void*) Taken[--Takes]);
    }
}

static void Top (void)
{
    unsigned char* A;
    unsigned char* B;
    unsigned char* C;
    unsigned char* P;
    unsigned char* Q;
    void*    V;
    unsigned Free;
    unsigned Max;
    unsigned Align;

    /* A block from the top lies just after the one before it; freed, the top
    ** moves back and gives it again
    */
    A = malloc (100);
    B = malloc (100);
    Check (A != 0 && B != 0 && Addr (B) == Addr (A) + BLK (100), "the top's next block, after the one before");
    Free = _heapmemavail ();
    free (B);
    Check (_heapmemavail () == Free + BLK (100), "a block freed next to the top: the free bytes");
    C = malloc (100);
    Check (C == B, "a block freed next to the top: taken again");

    /* realloc of the block before the top grows it in place, and shrunk
    ** gives its end back to the top
    */
    Free = _heapmemavail ();
    Fill (C, 100, 7);
    P = realloc (C, 2000);
    Check (P == C && Same (P, 100, 7), "realloc at the top: grown in place");
    Check (_heapmemavail () == Free - (BLK (2000) - BLK (100)), "realloc at the top: the top's bytes");
    Fill (P, 2000, 9);
    Q = realloc (P, 50);
    Check (Q == P && Same (Q, 50, 9), "realloc at the top: shrunk in place");
    Check (_heapmemavail () == Free + (BLK (100) - BLK (50)), "realloc at the top: its end back to the top");

    /* posix_memalign next to the top: its gap and its end go back, and the
    ** top is where it was
    */
    P = malloc (100);
    free (P);
    Free = _heapmemavail ();
    for (Align = 2; Align <= 256; Align <<= 1) {
        Check (posix_memalign (&V, Align, 10) == 0 && (Addr (V) & (Align - 1)) == 0,
               "posix_memalign next to the top: aligned");
        Fill (V, 10, 3);
        free (V);
        Check (_heapmemavail () == Free, "posix_memalign next to the top: the free bytes after free");
    }
    Q = malloc (100);
    Check (Q == P, "posix_memalign next to the top: the top where it was");

    /* OODOS's memory taken, the top partly used: _heapmaxavail is its
    ** largest block (no list has one: every block freed joined the top)
    */
    Check (TakeAll (), "OODOS's memory: taken");
    Free = _heapmemavail ();
    Max = _heapmaxavail ();
    Check (Max == (Free > 4072u? 4072u : Free) - 2u, "_heapmaxavail with a partly used top");
    errno = 0;
    Check (malloc (Max + 1) == 0 && errno == ENOMEM, "malloc of a byte more than _heapmaxavail: ENOMEM");
    P = malloc (Max);
    Check (P != 0, "malloc of _heapmaxavail");

    /* The top used up too: ENOMEM, and the heap as it was */
    errno = 0;
    Check (malloc (100) == 0 && errno == ENOMEM, "malloc with no memory: ENOMEM");
    errno = 0;
    Check (malloc (5000) == 0 && errno == ENOMEM, "a block of its own with no memory: ENOMEM");
    Check (_heapmaxavail () == 0, "_heapmaxavail with no memory");
    free (P);
    Check (_heapmemavail () == Free, "after ENOMEM: a block freed brings its bytes back");
    Check (malloc (Max) == P, "after ENOMEM: the same block again");
    GiveBack ();
    P = malloc (3000);
    Check (P != 0, "OODOS's memory given back: malloc");
    free (P);
}
#endif

int main (void)
{
#ifdef __OODOS__
    unsigned Free = _heapmemavail ();
#else
    unsigned char* P;
    unsigned char* Q;
    void* V;
#endif

#ifdef __OODOS__
    /* malloc(0) gives 0 (the host's may give a block), and free(0) */
    Check (malloc (0) == 0, "malloc (0)");
    free (0);
    Check (_heapmemavail () == Free, "malloc (0) and free (0): the free bytes");
    Top ();
#else
    free (malloc (0));
    free (0);
    /* What any heap does: realloc keeps the bytes, posix_memalign aligns */
    P = malloc (100);
    Fill (P, 100, 7);
    Q = realloc (P, 2000);
    Check (Q != 0 && Same (Q, 100, 7), "realloc: grown");
    free (Q);
    Check (posix_memalign (&V, 256, 10) == 0 && ((unsigned long) V & 255) == 0, "posix_memalign: aligned");
    free (V);
#endif

    if (Fails == 0) {
        printf ("the top: malloc, free, realloc and posix_memalign next to it, _heapmaxavail and ENOMEM: as they "
                "should be\n");
    } else {
        printf ("the top: %u checks FAILED, the first: %s\n", Fails, Failed);
    }
    return Fails != 0;
}
