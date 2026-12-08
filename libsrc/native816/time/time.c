/*****************************************************************************/
/*                                                                           */
/*                                   time.c                                  */
/*                                                                           */
/*                    Get the time from the realtime clock                   */
/*                                                                           */
/*****************************************************************************/

/*
** oocc: altered from cc65's libsrc/common/time.s, written in C, for the native 65816 library
** (libsrc/native816), by Jefferson J Hunt @ OOE, 2026. cc65's licence, zlib, is
** licenses/cc65_LICENSE; this is an altered version, plainly marked as such.
*/

#include <time.h>



time_t __fastcall__ time (time_t* t)
/* The time in seconds since 1/1/1970, from clock_gettime(); (time_t) -1 if it
** fails. A program may supply its own clock_gettime() (test/corpus/val/time-test2.c).
*/
{
    struct timespec ts;

    if (clock_gettime (CLOCK_REALTIME, &ts) != 0) {
        ts.tv_sec = (time_t) -1;
    }
    if (t) {
        *t = ts.tv_sec;
    }
    return ts.tv_sec;
}
