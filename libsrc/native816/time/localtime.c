/*****************************************************************************/
/*                                                                           */
/*                                localtime.c                                */
/*                                                                           */
/*             Convert calendar time into broken down local time             */
/*                                                                           */
/*****************************************************************************/

/*
** oocc: altered from cc65's libsrc/common/localtime.s, written in C as cc65's localtime.c of 2024 was, for the native 65816 library
** (libsrc/native816), by Jefferson J Hunt @ OOE, 2026. cc65's licence, zlib, is
** licenses/cc65_LICENSE; this is an altered version, plainly marked as such.
*/

#include <time.h>



struct tm* __fastcall__ _time_t_to_tm (const time_t t);



struct tm* __fastcall__ localtime (const time_t* timep)
{
    if (timep == 0) {
        return 0;
    }

    /* Correct for the time zone offset */
    return _time_t_to_tm (*timep + _tz.timezone);
}
