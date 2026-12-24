/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: unlink() under OODOS 2.x (<unistd.h>; oocc#174), by FS_DELETE, which
** remove() calls: the file at Name deleted (an empty folder too, as before;
** rmdir() deletes only a folder). OODOS's errors as errno's (oserr.c):
** ENOENT, EBUSY (a handle open on it), EROFS (read-only or locked),
** ENOTEMPTY. A module of its own (cc65/unlink.c's in the other libraries),
** so a program with its own close() or other calls still links beside
** remove().
*/

#include <unistd.h>
#include <oodos.h>
#include "oodos_lib.h"



int __fastcall__ unlink (const char* Name)
{
    unsigned E = oodos_callp (FS_DELETE, Name);

    return E != 0? __oodos_fail (E) : 0;
}
