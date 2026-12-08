/* _PDCLIB_stdinit

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
*/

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

/* oocc: PDCLib's time functions aren't built (libsrc/native816/time is cc65's) */
#ifndef __OOCC_NATIVE816__
#include "pdclib/_PDCLIB_tzcode.h"
#endif

/* In a POSIX system, stdin / stdout / stderr are equivalent to the (int) file
   descriptors 0, 1, and 2 respectively.
*/
/* TODO: This is proof-of-concept, requires finetuning. */
static char _PDCLIB_sin_buffer[BUFSIZ];
static char _PDCLIB_sout_buffer[BUFSIZ];
static char _PDCLIB_serr_buffer[BUFSIZ];

struct _PDCLIB_file_t _PDCLIB_serr = { 2, _PDCLIB_serr_buffer, BUFSIZ, 0, 0, { 0, 0 }, 0, { 0 }, _IONBF | _PDCLIB_FWRITE,
#ifndef __STDC_NO_THREADS__
    _PDCLIB_MTX_RECURSIVE_INIT,
#endif
    NULL, NULL
};
struct _PDCLIB_file_t _PDCLIB_sout = { 1, _PDCLIB_sout_buffer, BUFSIZ, 0, 0, { 0, 0 }, 0, { 0 }, _IOLBF | _PDCLIB_FWRITE,
#ifndef __STDC_NO_THREADS__
    _PDCLIB_MTX_RECURSIVE_INIT,
#endif
    NULL, &_PDCLIB_serr
};
struct _PDCLIB_file_t _PDCLIB_sin  = { 0, _PDCLIB_sin_buffer, BUFSIZ, 0, 0, { 0, 0 }, 0, { 0 }, _IOLBF | _PDCLIB_FREAD,
#ifndef __STDC_NO_THREADS__
    _PDCLIB_MTX_RECURSIVE_INIT,
#endif
    NULL, &_PDCLIB_sout
};

/* FIXME: This approach is a possible attack vector. */
struct _PDCLIB_file_t * _PDCLIB_filelist = &_PDCLIB_sin;

#ifndef __STDC_NO_THREADS__
_PDCLIB_mtx_t _PDCLIB_filelist_mtx = _PDCLIB_MTX_PLAIN_INIT;
_PDCLIB_mtx_t _PDCLIB_time_mtx = _PDCLIB_MTX_PLAIN_INIT;
#endif

/* oocc: the "C" locale's data that followed here is in modules of their own,
   so that a program that writes a stream doesn't get it, nor one that uses it
   the stream buffers (plans/lean-start.md, the owner's answer 4):
   _PDCLIB_lc_ctype.c, _PDCLIB_lc_collate.c, _PDCLIB_lconv.c,
   _PDCLIB_lc_messages.c and _PDCLIB_lc_time.c.
*/

#ifndef __OOCC_NATIVE816__ /* oocc */
struct state _PDCLIB_lclmem;
struct state _PDCLIB_gmtmem;

/* Section 4.12.3 of X3.159-1989 requires that
    Except for the strftime function, these functions [asctime,
    ctime, gmtime, localtime] return values in one of two static
    objects: a broken-down time structure and an array of char.
   Thanks to Paul Eggert for noting this.
*/
struct tm _PDCLIB_tm;
#endif

#endif

#ifdef TEST

#include "_PDCLIB_test.h"

int main( void )
{
    /* Testing covered by several other testdrivers using stdin / stdout /
       stderr.
    */
    return TEST_RESULTS;
}

#endif
