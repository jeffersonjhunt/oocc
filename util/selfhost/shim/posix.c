/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc on the OO-2, a study (plans/oocc-on-oo2.md): getpid() and realpath(),
** which run816's library (oocc-large.lib) doesn't define, and common/fname.c
** and common/searchpath.c call (oodos.lib has both). The study's port.patch
** took the calls out instead; with it gone (1.5 unit 9), port.sh links these.
*/

#include <stddef.h>



int getpid (void)
/* 0: run816 runs one program */
{
    return 0;
}



char* realpath (const char* Path, char* Resolved)
/* NULL: no path is resolved, so the tools add no search path from their own */
{
    (void) Path;
    (void) Resolved;
    return NULL;
}
