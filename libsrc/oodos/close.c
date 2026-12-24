/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: close() under OODOS 2.x (<unistd.h>, <fcntl.h>; oocc#174), by
** FS_CLOSE: a file's descriptor (OODOS's handle plus 2). 0 to 2, the
** console, are left open, and give 0, as before; a negative one, or a handle
** not open, EBADF. A stream's descriptor is fclose()'s to close: closed here
** instead, the stream can't be used again, and must not be fclose()d either,
** since a later open() may have been given the same handle, which fclose()
** would then close. A module of its own (cc65/close.c's in the
** other libraries), so a program with its own close() still links beside
** the library's remove() (One Off Doom's D10).
*/

#include <errno.h>
#include <unistd.h>
#include <oodos.h>
#include "oodos_lib.h"



int __fastcall__ close (int Fd)
{
    unsigned E;

    if (Fd < 3) {
        if (Fd < 0) {
            errno = EBADF;
            return -1;
        }
        return 0;
    }
    E = oodos_call (FS_CLOSE, (unsigned) Fd - 2);
    if (E == E_NOTFOUND) {
        errno = EBADF;
        return -1;
    }
    return E != 0? __oodos_fail (E) : 0;
}
