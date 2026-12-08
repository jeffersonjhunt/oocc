/* ferror( FILE * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

int ferror( struct _OOCLIB_file_t * stream )
{
    return stream->status & _OOCLIB_ERRORFLAG;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Testing covered by clearerr(). */
    return TEST_RESULTS;
}

#endif
