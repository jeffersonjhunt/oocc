/*****************************************************************************/
/*                                                                           */
/*                              clock_gettime.c                              */
/*                                                                           */
/*                          Get the time of a clock                          */
/*                                                                           */
/*****************************************************************************/

/*
** oocc: the native 65816 library. No clock yet: run816's host time comes with
** C1(e2) (plans/c1e-libc.md, question 4).
*/

#include <errno.h>
#include <time.h>



int __fastcall__ clock_gettime (clockid_t clock_id, struct timespec* tp)
{
    (void) clock_id;
    (void) tp;
    errno = ENOSYS;
    return -1;
}
