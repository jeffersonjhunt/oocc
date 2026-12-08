/*****************************************************************************/
/*                                                                           */
/*                                  gmtime.c                                 */
/*                                                                           */
/*             Convert calendar time into broken down time in UTC            */
/*                                                                           */
/*****************************************************************************/

/*
** oocc: altered from cc65's libsrc/common/gmtime.s, written in C, for the native 65816 library
** (libsrc/native816), by Jefferson J Hunt @ OOE, 2026. cc65's licence, zlib, is
** licenses/cc65_LICENSE; this is an altered version, plainly marked as such.
*/

#include <time.h>



struct tm* __fastcall__ _time_t_to_tm (const time_t t);



struct tm* __fastcall__ gmtime (const time_t* timep)
{
    if (timep == 0) {
        return 0;
    }
    return _time_t_to_tm (*timep);
}
