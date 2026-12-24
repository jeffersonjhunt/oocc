/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: read() under OODOS 2.x (<unistd.h>; oocc#174). 0 is the console, as
** stdin reads it (sys.c's _oocc_read: a line at a time, echoed, from the same
** line stdin reads, Ctrl-D or ^Z its end); 1 and 2 aren't for reading
** (EBADF). A file's descriptor (open's, or a stream's fileno()) is OODOS's
** handle plus 2, read by FS_READ: the bytes read, 0 at the end. A handle not
** open, or not open for reading, is EBADF; a folder's EISDIR; other errors
** are OODOS's as errno's (oserr.c). The result is an ssize_t, 32 bits
** (oocc#178): any count up to 65,535 comes back as itself, -1 an error. A
** module of its own.
*/

#include <errno.h>
#include <unistd.h>
#include <oodos.h>
#include "oocc_sys.h"
#include "oodos_lib.h"



ssize_t __fastcall__ read (int Fd, void* Buf, unsigned Count)
{
    struct oodos_fs_rw B;
    unsigned E;

    if (Fd < 3) {
        /* the console's line, at most 254 bytes, or -1 */
        return _oocc_read (Fd, (char*) Buf, Count);
    }
    B.len = sizeof (B);
    B.handle = (unsigned) Fd - 2;
    B.buf = Buf;
    B.count = Count;
    B.done = 0;
    E = oodos_callp (FS_READ, &B);
    if (E == E_NOTFOUND || E == E_BADARG) {
        errno = EBADF;
        return -1;
    }
    if (E != 0) {
        __oodos_fail (E);               /* errno; its -1, an int, as -1L here */
        return -1;
    }
    return (ssize_t) B.done;
}
