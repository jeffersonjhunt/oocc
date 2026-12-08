/*
** oocc: altered from cc65's libsrc/common/_is_leap_year.h (2024), for the native 65816 library
** (libsrc/native816), by Jefferson J Hunt @ OOE, 2026. cc65's licence, zlib, is
** licenses/cc65_LICENSE; this is an altered version, plainly marked as such.
*/

#ifndef __IS_LEAP_YEAR_H
#define __IS_LEAP_YEAR_H



unsigned char __fastcall__ IsLeapYear (unsigned char Year);
/* Returns 1 if the given year is a leap year. Expects a year from 0 to 206,
** without 1900 added */



/* End of _is_leap_year.h */
#endif
