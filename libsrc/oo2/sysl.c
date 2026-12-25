/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#177: fread's and fwrite's large requests (../sys/oocc_sys.h) on the
** OO-2 under its ROM's monitor: they are for a file's fd, and the monitor's
** OO-2 has no files. A module of its own, as sys/sysl.c is.
*/

#include <errno.h>
#include "oocc_sys.h"

long _oocc_writel (int fd, const char* buf, unsigned n)
{
    (void) fd;
    (void) buf;
    (void) n;
    errno = EBADF;
    return -1;
}

long _oocc_readl (int fd, char* buf, unsigned n)
{
    (void) fd;
    (void) buf;
    (void) n;
    errno = EBADF;
    return -1;
}
