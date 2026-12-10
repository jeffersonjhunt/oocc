/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc on the OO-2, a study (plans/oocc-on-oo2.md): a host malloc counter.
** At exit it prints on stderr the peak of live bytes (by
** malloc_usable_size), the most live blocks, the calls, the largest request,
** and how many asked for more than 65,529 bytes (the most OODOS's malloc
** gives).
** Build: gcc -O2 -shared -fPIC -o mtrack.so mtrack.c -ldl
** Run a host tool with LD_PRELOAD=./mtrack.so.
*/

#define _GNU_SOURCE
#include <dlfcn.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>

static void* (*RealMalloc) (size_t);
static void* (*RealRealloc) (void*, size_t);
static void (*RealFree) (void*);
static void* (*RealCalloc) (size_t, size_t);
static size_t Live, Peak, MaxReq, Calls, Over64K, LiveBlocks, PeakBlocks;
static char Early[4096];        /* dlsym's own calloc, before RealCalloc is known */
static size_t EarlyUsed;

static void Init (void)
{
    RealMalloc = dlsym (RTLD_NEXT, "malloc");
    RealRealloc = dlsym (RTLD_NEXT, "realloc");
    RealFree = dlsym (RTLD_NEXT, "free");
    RealCalloc = dlsym (RTLD_NEXT, "calloc");
}

static void Note (size_t Size, void* P, size_t Old, int New)
{
    ++Calls;
    if (Size > MaxReq) {
        MaxReq = Size;
    }
    if (Size > 65529) {
        ++Over64K;
    }
    Live += malloc_usable_size (P) - Old;
    LiveBlocks += New;
    if (Live > Peak) {
        Peak = Live;
    }
    if (LiveBlocks > PeakBlocks) {
        PeakBlocks = LiveBlocks;
    }
}

void* malloc (size_t Size)
{
    void* P;

    if (RealMalloc == 0) {
        Init ();
    }
    P = RealMalloc (Size);
    if (P != 0) {
        Note (Size, P, 0, 1);
    }
    return P;
}

void* calloc (size_t N, size_t Size)
{
    void* P;

    if (RealCalloc == 0) {
        P = Early + EarlyUsed;
        EarlyUsed += (N * Size + 15) & ~(size_t) 15;
        return EarlyUsed <= sizeof (Early) ? P : 0;
    }
    P = RealCalloc (N, Size);
    if (P != 0) {
        Note (N * Size, P, 0, 1);
    }
    return P;
}

void free (void* P)
{
    if (P == 0 || ((char*) P >= Early && (char*) P < Early + sizeof (Early))) {
        return;
    }
    if (RealFree == 0) {
        Init ();
    }
    Live -= malloc_usable_size (P);
    --LiveBlocks;
    RealFree (P);
}

void* realloc (void* P, size_t Size)
{
    size_t Old;
    void* Q;

    if (RealRealloc == 0) {
        Init ();
    }
    Old = P != 0 ? malloc_usable_size (P) : 0;
    Q = RealRealloc (P, Size);
    if (Q != 0) {
        Note (Size, Q, Old, P == 0);
    }
    return Q;
}

__attribute__ ((destructor)) static void Report (void)
{
    fprintf (stderr, "MTRACK peak=%zu peakblocks=%zu calls=%zu maxreq=%zu over64k=%zu\n",
             Peak, PeakBlocks, Calls, MaxReq, Over64K);
}
