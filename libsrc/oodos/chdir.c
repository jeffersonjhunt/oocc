/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: chdir() under OODOS 2.x (<unistd.h>): the program's current volume
** and folder, by FS_CHDIR. A module of its own, so a program with its own
** chdir() still links (D-Flat's port has one).
*/

#include <unistd.h>
#include <oodos.h>
#include "oodos_lib.h"



int chdir (const char* Name)
{
    unsigned E = oodos_callp (FS_CHDIR, Name);

    return E != 0? __oodos_fail (E) : 0;
}
