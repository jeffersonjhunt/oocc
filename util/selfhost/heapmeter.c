/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc on the OO-2 (oocc#2): a meter for an OODOS program's heap, for
** util/selfhost/cc65-oo2.sh. libsrc/oodos/heap.c is compiled again with
** -Doodos_callp=meter_callp and linked before oodos.lib, so that its calls to
** OODOS come here: after each MEM_ALLOC that succeeds, MEM_INFO gives the
** pages the program holds from MEM_ALLOC (its arenas and blocks of their
** own), and the most of them is kept. At exit it says on stderr
**
**     heap: at most N pages (B bytes) from MEM_ALLOC, in M allocations
**
** The meter's own cost is one MEM_INFO call for each MEM_ALLOC: a few hundred
** in a compile.
*/

#include <stdio.h>
#include <stdlib.h>
#include <oodos.h>



static unsigned Peak;           /* The most pages held */
static unsigned long Allocs;    /* MEM_ALLOCs that succeeded */



static void Report (void)
/* The heap's peak, on stderr */
{
    fprintf (stderr, "heap: at most %u pages (%lu bytes) from MEM_ALLOC, in %lu allocations\n",
             Peak, (unsigned long) Peak * 256, Allocs);
}



unsigned meter_callp (unsigned Fn, const void* Arg)
/* oodos_callp, counting the heap's pages */
{
    unsigned R = oodos_callp (Fn, Arg);
    if (Fn == MEM_ALLOC && R == 0) {
        struct oodos_mem_info I;
        if (Allocs++ == 0) {
            atexit (Report);
        }
        I.len = sizeof (I);
        if (oodos_callp (MEM_INFO, &I) == 0 && I.bpages > Peak) {
            Peak = I.bpages;
        }
    }
    return R;
}
