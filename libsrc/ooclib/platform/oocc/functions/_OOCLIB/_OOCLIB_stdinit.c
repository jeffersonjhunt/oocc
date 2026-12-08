/* _OOCLIB_stdinit

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc: altered for the native 65816 platform (marked "oocc").
*/

/* This is an example initialization of stdin, stdout and stderr to the integer
   file descriptors 0, 1, and 2, respectively. This applies for a great variety
   of operating systems, including POSIX compliant ones.
*/

#include <stdio.h>
#include <locale.h>
#include <limits.h>

#ifndef REGTEST

/* oocc: PDCLib's time functions aren't built (libsrc/time is cc65's) */
#ifndef __OOCC__
#include "ooclib/_OOCLIB_tzcode.h"
#endif

/* In a POSIX system, stdin / stdout / stderr are equivalent to the (int) file
   descriptors 0, 1, and 2 respectively.
*/
/* TODO: This is proof-of-concept, requires finetuning. */
static char _OOCLIB_sin_buffer[BUFSIZ];
static char _OOCLIB_sout_buffer[BUFSIZ];
static char _OOCLIB_serr_buffer[BUFSIZ];

struct _OOCLIB_file_t _OOCLIB_serr = { 2, _OOCLIB_serr_buffer, BUFSIZ, 0, 0, { 0, 0 }, 0, { 0 }, _IONBF | _OOCLIB_FWRITE,
#ifndef __STDC_NO_THREADS__
    _OOCLIB_MTX_RECURSIVE_INIT,
#endif
    NULL, NULL
};
struct _OOCLIB_file_t _OOCLIB_sout = { 1, _OOCLIB_sout_buffer, BUFSIZ, 0, 0, { 0, 0 }, 0, { 0 }, _IOLBF | _OOCLIB_FWRITE,
#ifndef __STDC_NO_THREADS__
    _OOCLIB_MTX_RECURSIVE_INIT,
#endif
    NULL, &_OOCLIB_serr
};
struct _OOCLIB_file_t _OOCLIB_sin  = { 0, _OOCLIB_sin_buffer, BUFSIZ, 0, 0, { 0, 0 }, 0, { 0 }, _IOLBF | _OOCLIB_FREAD,
#ifndef __STDC_NO_THREADS__
    _OOCLIB_MTX_RECURSIVE_INIT,
#endif
    NULL, &_OOCLIB_sout
};

/* FIXME: This approach is a possible attack vector. */
struct _OOCLIB_file_t * _OOCLIB_filelist = &_OOCLIB_sin;

#ifndef __STDC_NO_THREADS__
_OOCLIB_mtx_t _OOCLIB_filelist_mtx = _OOCLIB_MTX_PLAIN_INIT;
_OOCLIB_mtx_t _OOCLIB_time_mtx = _OOCLIB_MTX_PLAIN_INIT;
#endif

/* oocc: the "C" locale's data that followed here is in modules of their own,
   so that a program that writes a stream doesn't get it, nor one that uses it
   the stream buffers (plans/lean-start.md, the owner's answer 4):
   _OOCLIB_lc_ctype.c, _OOCLIB_lc_collate.c, _OOCLIB_lconv.c,
   _OOCLIB_lc_messages.c and _OOCLIB_lc_time.c.
*/

#ifndef __OOCC__ /* oocc */
struct state _OOCLIB_lclmem;
struct state _OOCLIB_gmtmem;

/* Section 4.12.3 of X3.159-1989 requires that
    Except for the strftime function, these functions [asctime,
    ctime, gmtime, localtime] return values in one of two static
    objects: a broken-down time structure and an array of char.
   Thanks to Paul Eggert for noting this.
*/
struct tm _OOCLIB_tm;
#endif

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Testing covered by several other testdrivers using stdin / stdout /
       stderr.
    */
    return TEST_RESULTS;
}

#endif
