/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc on the OO-2, a study (plans/oocc-on-oo2.md): a host malloc trace,
** for heapsim.py: each malloc, free and realloc as a line ("m P 0 SIZE",
** "f P 0 0", "r OLD NEW SIZE") in the file $MTRACE.
** Build: gcc -O2 -shared -fPIC -o mtrace.so mtrace.c -ldl
** Run a host tool with MTRACE=FILE LD_PRELOAD=./mtrace.so.
*/

#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

static void* (*RealMalloc) (size_t);
static void* (*RealRealloc) (void*, size_t);
static void (*RealFree) (void*);
static void* (*RealCalloc) (size_t, size_t);
static char Early[8192];        /* dlsym's own calloc, before RealCalloc is known */
static size_t EarlyUsed;
static FILE* Trace;
static int Busy;                /* fopen and fprintf allocate: not traced */

static void Init (void)
{
    RealMalloc = dlsym (RTLD_NEXT, "malloc");
    RealRealloc = dlsym (RTLD_NEXT, "realloc");
    RealFree = dlsym (RTLD_NEXT, "free");
    RealCalloc = dlsym (RTLD_NEXT, "calloc");
}

static void Out (char Op, void* A, void* B, size_t Size)
{
    if (Busy) {
        return;
    }
    Busy = 1;
    if (Trace == 0) {
        const char* Name = getenv ("MTRACE");
        Trace = fopen (Name != 0 ? Name : "/dev/null", "w");
    }
    fprintf (Trace, "%c %p %p %zu\n", Op, A, B, Size);
    Busy = 0;
}

void* malloc (size_t Size)
{
    void* P;

    if (RealMalloc == 0) {
        Init ();
    }
    P = RealMalloc (Size);
    Out ('m', P, 0, Size);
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
    Out ('m', P, 0, N * Size);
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
    Out ('f', P, 0, 0);
    RealFree (P);
}

void* realloc (void* P, size_t Size)
{
    void* Q;

    if (RealRealloc == 0) {
        Init ();
    }
    Q = RealRealloc (P, Size);
    Out ('r', P, Q, Size);
    return Q;
}
