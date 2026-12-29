/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#254: C11's timespec_get for OODOS 2.x: TIME_UTC from OS_TIME_GET's date
** and time, the clock's local time counted as UTC as time() counts it (sys.c's
** _oocc_time), with its milliseconds as the nanoseconds. 0 if the base isn't
** TIME_UTC or the machine has no clock (E_NOTIME); else TIME_UTC.
*/

#include <time.h>
#include <oodos.h>

/* The days before each month, in a year not a leap year */
static const unsigned Before[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };

int __fastcall__ timespec_get (struct timespec* ts, int base)
{
    struct oodos_time T;
    unsigned long Days;
    unsigned Y;

    if (base != TIME_UTC) {
        return 0;
    }
    T.len = sizeof (T);
    if (oodos_callp (OS_TIME_GET, &T) != 0) {
        return 0;
    }
    Y = T.year - 1970;
    Days = 365UL * Y + (Y + 1) / 4 + Before[T.month - 1] + (T.day - 1);
    if (T.month > 2 && (T.year & 3) == 0) {
        ++Days;
    }
    ts->tv_sec = (time_t) (((Days * 24 + T.hour) * 60 + T.minute) * 60 + T.second);
    ts->tv_nsec = (long) T.ms * 1000000L;
    return TIME_UTC;
}
