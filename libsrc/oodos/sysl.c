/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#177: fread's and fwrite's large requests under OODOS 2.x, straight to
** FS_READ and FS_WRITE on the caller's memory (../sys/oocc_sys.h). OODOS
** moves a file's bytes by DMA, between the SD card or its cache and the
** buffer, and refuses a buffer that crosses a bank: OOCLib's glue
** (_OOCLIB_large.c) gives each call one bank's piece. A module of its own, so
** a program without fread or fwrite has none of it (sys.c is every stdio
** program's).
*/

#include <oodos.h>
#include "oocc_sys.h"
#include "oodos_lib.h"



static long ReadWriteL (unsigned Fn, int Fd, char* Buf, unsigned N)
{
    struct oodos_fs_rw B;
    unsigned E;

    B.len = sizeof (B);
    B.handle = (unsigned) Fd - 2;
    B.buf = Buf;
    B.count = N;
    B.done = 0;
    E = oodos_callp (Fn, &B);
    if (E != 0) {
        __oodos_fail (E);
        return -1;
    }
    return (long) B.done;
}



long _oocc_writel (int fd, const char* buf, unsigned n)
{
    return ReadWriteL (FS_WRITE, fd, (char*) buf, n);
}



long _oocc_readl (int fd, char* buf, unsigned n)
{
    return ReadWriteL (FS_READ, fd, buf, n);
}
