/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: getcwd() under OODOS 2.x (<unistd.h>): the current volume and folder
** as a full path, NAME:/a/b (NAME:/ for a volume's root), by PROC_CWD. ERANGE
** if Buf's Size bytes don't hold it and its 0; ENOENT if the program has no
** current volume (it starts with its caller's). A module of its own, so a
** program with its own getcwd() still links (D-Flat's port has one).
*/

#include <errno.h>
#include <stddef.h>
#include <unistd.h>
#include <oodos.h>
#include "oodos_lib.h"



char* getcwd (char* Buf, size_t Size)
{
    struct oodos_proc_cwd B;
    unsigned E;

    if (Buf == 0 || Size == 0) {
        errno = EINVAL;
        return 0;
    }
    B.len = sizeof (B);
    B.cap = Size;
    B.buf = Buf;
    E = oodos_callp (PROC_CWD, &B);
    if (E == E_BADARG) {
        errno = ERANGE;
        return 0;
    }
    if (E != 0) {
        __oodos_fail (E);
        return 0;
    }
    return Buf;
}
