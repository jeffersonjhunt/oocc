/*****************************************************************************/
/*                                                                           */
/*                                 asctime.c                                 */
/*                                                                           */
/*                  Convert a broken down time into a string                 */
/*                                                                           */
/*****************************************************************************/

/*
** oocc: altered from cc65's libsrc/common/asctime.c (2024), for the native 65816 library
** (libsrc/native816), by Jefferson J Hunt @ OOE, 2026. cc65's licence, zlib, is
** licenses/cc65_LICENSE; this is an altered version, plainly marked as such.
*/

#include <time.h>



/*
    CAUTION: we need to reserve enough space to be able to hold the maximum
    length string:

     1234567890123456789012345678901234567
    "Wednesday September ..1 00:00:00 1970"
*/

char* __fastcall__ asctime (const struct tm* timep)
{
    static char buf[38];

    /* Format into given buffer and return the result */
    return strftime (buf, sizeof (buf), "%c\n", timep)? buf : 0;
}
