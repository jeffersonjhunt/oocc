/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: mkdir() under OODOS 2.x (<unistd.h>; oocc#174), by FS_MKDIR: the
** folder at Name made. The mode argument is taken and not used: OODOS has no
** permissions. EEXIST for a name that is there, ENOENT for a folder on the
** way that isn't, and OODOS's other errors as errno's (oserr.c; a volume that
** can't hold folders, a CP/M image's, EIO). A module of its own.
*/

#include <unistd.h>
#include <oodos.h>
#include "oodos_lib.h"



int mkdir (const char* Name, ...)
{
    unsigned E = oodos_callp (FS_MKDIR, Name);

    return E != 0? __oodos_fail (E) : 0;
}
