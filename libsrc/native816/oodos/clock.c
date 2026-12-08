/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc C6(a): clock() under OODOS 2.x: the milliseconds since the program
** started, by TM_MS (CLOCKS_PER_SEC is 1000 with __OODOS__, <time.h>). OODOS
** runs one program at a time, its children within its own time, so the
** time since its start is the processor time it has used.
*/

#include <time.h>
#include <oodos.h>

extern unsigned long _oodos_ms0;        /* crt0.s's, at the start */

clock_t clock (void)
{
    oodos_call (TM_MS, 0);
    return (clock_t) ((((unsigned long) oodos_x << 16) | oodos_a) - _oodos_ms0);
}
