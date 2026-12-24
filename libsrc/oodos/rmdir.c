/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: rmdir() under OODOS 2.x (<unistd.h>; oocc#174): the empty folder at
** Name deleted. FS_INFO first, as FS_DELETE deletes a file too: a file is
** ENOTDIR. Then FS_DELETE: a folder with entries ENOTEMPTY, a volume's root
** EINVAL, and OODOS's other errors as errno's (oserr.c). A module of its own.
*/

#include <errno.h>
#include <unistd.h>
#include <oodos.h>
#include "oodos_lib.h"



int __fastcall__ rmdir (const char* Name)
{
    struct oodos_fs_info I;
    unsigned E;

    I.len = sizeof (I);
    I.handle = 0;
    I.path = Name;
    I.which = 0;
    I.reserved = 0;
    E = oodos_callp (FS_INFO, &I);
    if (E != 0) {
        return __oodos_fail (E);
    }
    if (I.kind != FSK_FOLDER) {
        errno = ENOTDIR;
        return -1;
    }
    E = oodos_callp (FS_DELETE, Name);
    return E != 0? __oodos_fail (E) : 0;
}
