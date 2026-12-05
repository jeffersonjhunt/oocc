/*****************************************************************************/
/*                                                                           */
/*                                  ctime.c                                  */
/*                                                                           */
/*                    Convert calendar time into a string                    */
/*                                                                           */
/*****************************************************************************/

/*
** oocc: altered from cc65's libsrc/common/ctime.s, written in C, for the native 65816 library
** (libsrc/native816). cc65's licence, zlib, is at the top of LICENSE; this is
** an altered version, plainly marked as such.
*/

#include <time.h>



char* __fastcall__ ctime (const time_t* timep)
{
    return asctime (localtime (timep));
}
