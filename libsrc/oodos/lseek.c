/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: lseek() under OODOS 2.x (<unistd.h>; oocc#174), by FS_SEEK: a file's
** descriptor moved to Offset from SEEK_SET, SEEK_CUR or SEEK_END (0, 1 and 2,
** as OODOS's FSS_ are), the new position. A position past the end is
** allowed: a read there gives 0, and a write leaves a gap that reads as
** zeros. 0 to 2, the console, ESPIPE; a handle not open EBADF; a whence not
** known, or a position before 0, EINVAL. A module of its own.
*/

#include <errno.h>
#include <unistd.h>
#include <oodos.h>
#include "oodos_lib.h"



off_t __fastcall__ lseek (int Fd, off_t Offset, int Whence)
{
    struct oodos_fs_seek B;
    unsigned E;

    if (Fd < 3) {
        errno = Fd < 0? EBADF : ESPIPE;
        return -1;
    }
    if (Whence < 0 || Whence > 2) {
        errno = EINVAL;
        return -1;
    }
    B.len = sizeof (B);
    B.handle = (unsigned) Fd - 2;
    B.offset = Offset;
    B.whence = (unsigned) Whence;
    E = oodos_callp (FS_SEEK, &B);
    if (E == E_NOTFOUND) {
        errno = EBADF;
        return -1;
    }
    if (E != 0) {
        return __oodos_fail (E);
    }
    return (off_t) (((unsigned long) oodos_x << 16) | oodos_a);
}
