/* getc( FILE * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

int getc( struct _OOCLIB_file_t * stream )
{
    /* oocc: fgetc(), the byte waiting in the buffer read here without its call */
#ifndef __STDC_NO_THREADS__
    if ( __thrd_live ) /* oocc (oocc#254): by fgetc(), under the stream's lock */
    {
        return fgetc( stream );
    }
#endif
    return _OOCLIB_FASTGETC( stream );
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Testing covered by ftell.c */
    return TEST_RESULTS;
}

#endif
