/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: write() under OODOS 2.x (<unistd.h>; oocc#174). 1 and 2 go where
** stdout's and stderr's bytes go, by the same call (sys.c's _oocc_write: the
** console, '\n' as CR LF, wherever OODOS has it redirected); 0 isn't for
** writing (EBADF). A redirected output whose file takes no more gives the
** bytes taken, fewer, or -1, errno ENOSPC for a full volume (oocc#200).
** stdout's buffer is stdio's: what printf left in it (a line not ended, or
** any of it when stdout isn't line-buffered) comes out after write's bytes,
** unless fflush(stdout) is called first. A file's descriptor (open's, or a
** stream's fileno()) is OODOS's handle plus 2, written by FS_WRITE: all the
** bytes, or -1. A handle not open, or not open for writing, is EBADF; a full
** volume ENOSPC; other errors are OODOS's as errno's (oserr.c). The result
** is an ssize_t, 32 bits (oocc#178): any count up to 65,535 comes back as
** itself, -1 an error. A module of its own.
*/

#include <errno.h>
#include <unistd.h>
#include <oodos.h>
#include "oocc_sys.h"
#include "oodos_lib.h"



ssize_t __fastcall__ write (int Fd, const void* Buf, unsigned Count)
{
    struct oodos_fs_rw B;
    unsigned E;

    if (Fd < 3) {
        /* 1 and 2, the console: its code's count, an unsigned in an int
        ** (65,535 would be -1 as an int), so zero-extended. A short count
        ** from CON_WRITE (a redirected output's file full) is the bytes
        ** taken (at most 65,534), with errno set, or -1 if none were
        ** (oocc#200): 65,535 all taken is told from that by errno, set only
        ** then. 0, or a negative descriptor, is EBADF: -1, sign-extended.
        */
        int Was = errno;
        int R;
        errno = 0;
        R = _oocc_write (Fd, (const char*) Buf, Count);
        if (errno == 0) {
            errno = Was;
        } else if (R == -1) {
            return -1;
        }
        return (ssize_t) (unsigned) R;
    }
    B.len = sizeof (B);
    B.handle = (unsigned) Fd - 2;
    B.buf = (void*) Buf;
    B.count = Count;
    B.done = 0;
    E = oodos_callp (FS_WRITE, &B);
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
