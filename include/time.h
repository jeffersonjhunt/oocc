/*****************************************************************************/
/*                                                                           */
/*                                  time.h                                   */
/*                                                                           */
/*                               Date and time                               */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 1998-2012 Ullrich von Bassewitz                                       */
/*               Roemerstrasse 52                                            */
/*               D-70794 Filderstadt                                         */
/* EMail:        uz@cc65.org                                                 */
/*                                                                           */
/*                                                                           */
/* Altered for oocc by Jefferson J Hunt @ OOE, 2026.                         */
/*                                                                           */
/* This software is provided 'as-is', without any expressed or implied       */
/* warranty.  In no event will the authors be held liable for any damages    */
/* arising from the use of this software.                                    */
/*                                                                           */
/* Permission is granted to anyone to use this software for any purpose,     */
/* including commercial applications, and to alter it and redistribute it    */
/* freely, subject to the following restrictions:                            */
/*                                                                           */
/* 1. The origin of this software must not be misrepresented; you must not   */
/*    claim that you wrote the original software. If you use this software   */
/*    in a product, an acknowledgment in the product documentation would be  */
/*    appreciated but is not required.                                       */
/* 2. Altered source versions must be plainly marked as such, and must not   */
/*    be misrepresented as being the original software.                      */
/* 3. This notice may not be removed or altered from any source              */
/*    distribution.                                                          */
/*                                                                           */
/*****************************************************************************/



#ifndef _TIME_H
#define _TIME_H


/* Forward declaration for target.h */
typedef unsigned long time_t;
typedef unsigned long clock_t;



/* NULL pointer */
#ifndef NULL
#define NULL ((void *) 0)
#endif

/* size_t is needed */
#ifndef _HAVE_size_t
#define _HAVE_size_t
typedef unsigned size_t;
#endif

/* Structure for broken down time */
struct tm {
    int     tm_sec;
    int     tm_min;
    int     tm_hour;
    int     tm_mday;
    int     tm_mon;
    int     tm_year;
    int     tm_wday;
    int     tm_yday;
    int     tm_isdst;
};

/* oocc: the clock's rate is known for OODOS alone (unit 5 dropped cc65's 6502
** targets' rates, U4R-3); run816 has none, and leaves CLOCKS_PER_SEC undefined
*/
#if defined(__OODOS__)
/* oocc C6(a): OODOS 2.x's TM_MS, milliseconds */
#  define CLOCKS_PER_SEC        1000UL
#endif
#define CLOCK_REALTIME          0

/* Structure for seconds and nanoseconds (C11's, in every mode: oocc#254) */
struct timespec {
    time_t  tv_sec;
    long    tv_nsec;
};

#if defined(__OODOS__)
/* oocc#254: C11's timespec_get, OODOS's clock (OS_TIME_GET's date and time, as
** time() reads it, with its milliseconds); 0 if the machine has no clock
*/
#  define TIME_UTC              1
int __fastcall__ timespec_get (struct timespec* ts, int base);
#endif



/* ISO C function prototypes */
char* __fastcall__ asctime (const struct tm* timep);
clock_t clock (void);
char* __fastcall__ ctime (const time_t* timep);
struct tm* __fastcall__ gmtime (const time_t* timep);
struct tm* __fastcall__ localtime (const time_t* timep);
time_t __fastcall__ mktime (struct tm* timep);
size_t __fastcall__ strftime (char* buf, size_t bufsize, const char* format, const struct tm* tm);
time_t __fastcall__ time (time_t* t);
void tzset (void);


#if __OOCC_STD__ >= __OOCC_STD_CC65__

typedef unsigned char clockid_t;


/* Timezone representation, default is UTC */
extern struct _timezone {
    char    daylight;   /* True if daylight savings time active */
    long    timezone;   /* Number of seconds behind UTC */
    char    tzname[5];  /* Name of timezone, e.g. CET */
    char    dstname[5]; /* Name when daylight true, e.g. CEST */
} _tz;

#define CLK_TCK                 CLOCKS_PER_SEC

/* POSIX function prototypes */
int __fastcall__ clock_getres (clockid_t clock_id, struct timespec* res);
int __fastcall__ clock_gettime (clockid_t clock_id, struct timespec* tp);
int __fastcall__ clock_settime (clockid_t clock_id, const struct timespec* tp);

#endif


/* End of time.h */

#endif
