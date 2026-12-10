/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: OODOS's dates (FAT's packed form: the date's year from 1980 in bits
** 25-31, month 21-24, day 16-20; the time's hour 11-15, minute 5-10, seconds
** halved 0-4; the OODOS 2.x Programmer's Guide, chapter 5, "Dates") as
** seconds since 1970 and back, for stat() and utime(). The local time is
** counted as UTC, as time() counts it (sys.c), with every fourth year a leap
** year, which holds from 1901 to 2099.
*/

#include "oodos_lib.h"



/* The days before each month, in a year not a leap year */
static const unsigned Before[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };



unsigned long __oodos_time (unsigned long Fat)
{
    unsigned Date = (unsigned) (Fat >> 16);
    unsigned Time = (unsigned) Fat;
    unsigned Y = 1980u + (Date >> 9) - 1970u;
    unsigned M = (Date >> 5) & 15u;
    unsigned D = Date & 31u;
    unsigned long Days;

    if (Fat == 0 || M < 1 || M > 12 || D < 1) {
        return 0;
    }
    Days = 365UL * Y + (Y + 1) / 4 + Before[M - 1] + (D - 1);
    if (M > 2 && ((Y + 2) & 3) == 0) {
        ++Days;
    }
    return ((Days * 24 + (Time >> 11)) * 60 + ((Time >> 5) & 63u)) * 60 + (Time & 31u) * 2u;
}



unsigned long __oodos_fat (unsigned long T)
{
    unsigned long Days = T / 86400UL;
    unsigned Secs = (unsigned) ((T % 86400UL) / 2);    /* of a day, halved: under 43,200 */
    unsigned Y;
    unsigned M;
    unsigned Len;

    /* The years from 1970: 1980 is day 3,652 */
    if (Days < 3652UL) {
        return 0;
    }
    for (Y = 1970; ; ++Y) {
        Len = (Y & 3) == 0? 366 : 365;
        if (Days < Len) {
            break;
        }
        Days -= Len;
    }
    if (Y > 2107) {
        return 0;
    }
    for (M = 12; M > 1; --M) {
        if (Days >= Before[M - 1] + (M > 2 && (Y & 3) == 0? 1u : 0u)) {
            break;
        }
    }
    Days -= Before[M - 1] + (M > 2 && (Y & 3) == 0? 1u : 0u);
    return ((unsigned long) (((Y - 1980u) << 9) | (M << 5) | ((unsigned) Days + 1)) << 16) |
           ((Secs / 1800u) << 11) | (((Secs / 30u) % 60u) << 5) | (Secs % 30u);
}
