/*****************************************************************************/
/*                                                                           */
/*                              clock_gettime.c                              */
/*                                                                           */
/*                          Get the time of a clock                          */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/

/*
** oocc: the native 65816 library. The host's time, through run816's mailbox
** (sys/sys.c, plans/c1e2-hostio.md), to the second; CLOCK_REALTIME is the only
** clock, as in cc65.
*/

#include <errno.h>
#include <time.h>
#include "oocc_sys.h"



int __fastcall__ clock_gettime (clockid_t clock_id, struct timespec* tp)
{
    long t;

    if (clock_id != CLOCK_REALTIME) {
        errno = EINVAL;
        return -1;
    }
    t = _oocc_time ();
    if (t == -1) {
        return -1;
    }
    tp->tv_sec = (time_t) t;
    tp->tv_nsec = 0;
    return 0;
}
