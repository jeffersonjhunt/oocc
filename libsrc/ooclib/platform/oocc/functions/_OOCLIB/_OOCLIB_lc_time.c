/* _OOCLIB_lc_time

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc: the "C" locale's day and month names and time formats (strftime()).
   It was part of _OOCLIB_stdinit.c, which held all of the C locale's data
   with the standard streams; split out so that a program pays only for what
   it uses (plans/lean-start.md, the owner's answer 4): a program that calls
   isdigit() doesn't get the stream buffers, and one that writes a stream
   doesn't get the strerror() messages.
*/

#include <locale.h>

#ifndef REGTEST

struct _OOCLIB_lc_time_t _OOCLIB_lc_time_C =
{
    0,
    /* _OOCLIB_month_name_abbr */
    {
        ( char * )"Jan",
        ( char * )"Feb",
        ( char * )"Mar",
        ( char * )"Apr",
        ( char * )"May",
        ( char * )"Jun",
        ( char * )"Jul",
        ( char * )"Aug",
        ( char * )"Sep",
        ( char * )"Oct",
        ( char * )"Nov",
        ( char * )"Dec"
    },
    /* _OOCLIB_month_name_full */
    {
        ( char * )"January",
        ( char * )"February",
        ( char * )"March",
        ( char * )"April",
        ( char * )"May",
        ( char * )"June",
        ( char * )"July",
        ( char * )"August",
        ( char * )"September",
        ( char * )"October",
        ( char * )"November",
        ( char * )"December"
    },
    /* _OOCLIB_day_name_abbr */
    {
        ( char * )"Sun",
        ( char * )"Mon",
        ( char * )"Tue",
        ( char * )"Wed",
        ( char * )"Thu",
        ( char * )"Fri",
        ( char * )"Sat"
    },
    /* _OOCLIB_day_name_full */
    {
        ( char * )"Sunday",
        ( char * )"Monday",
        ( char * )"Tuesday",
        ( char * )"Wednesday",
        ( char * )"Thursday",
        ( char * )"Friday",
        ( char * )"Saturday"
    },
    /* date / time format */ ( char * )"%a %b %e %T %Y",
    /* 12h time format    */ ( char * )"%I:%M:%S %p",
    /* date format        */ ( char * )"%m/%d/%y",
    /* time format        */ ( char * )"%T",
    /* AM / PM designation */
    {
        ( char * )"AM",
        ( char * )"PM"
    }
};

struct _OOCLIB_lc_time_t * _OOCLIB_lc_time = &_OOCLIB_lc_time_C;

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Testing covered by the drivers of the functions that read it. */
    return TEST_RESULTS;
}

#endif
