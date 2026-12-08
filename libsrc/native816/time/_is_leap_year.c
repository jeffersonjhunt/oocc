/*****************************************************************************/
/*                                                                           */
/*                              _is_leap_year.c                              */
/*                                                                           */
/*           Is a year a leap year (C, from cc65's _is_leap_year.s)          */
/*                                                                           */
/*****************************************************************************/

/*
** oocc: altered from cc65's libsrc/common/_is_leap_year.s (2024), written in C, for the native 65816 library
** (libsrc/native816), by Jefferson J Hunt @ OOE, 2026. cc65's licence, zlib, is
** licenses/cc65_LICENSE; this is an altered version, plainly marked as such.
*/

#include "_is_leap_year.h"



unsigned char __fastcall__ IsLeapYear (unsigned char Year)
/* Returns 1 if the given year is a leap year. Expects a year from 0 to 206,
** without 1900 added.
*/
{
    /* 0 (1900) and 200 (2100) aren't leap years; within 0..206 every other
    ** year divisible by 4 is.
    */
    return Year != 0 && Year != 200 && (Year & 3) == 0;
}
