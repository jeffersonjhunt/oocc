/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: <utime.h>, an entry's times set. Built for OODOS 2.x (oodos.lib;
** libsrc/oodos/utime.c), which keeps them to 2 seconds, from 1980 to 2107.
*/

#ifndef _UTIME_H
#define _UTIME_H

#include <time.h>

struct utimbuf {
    time_t          actime;     /* accessed */
    time_t          modtime;    /* modified */
};

int utime (const char* path, const struct utimbuf* times);
/* path's accessed and modified times, or both now if times is 0: 0, or -1
** and errno
*/

#endif
