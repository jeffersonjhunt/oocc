/* _OOCLIB_realpath( const char * path )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.

   oocc: the native 65816 platform (libsrc/), written for oocc after
   PDCLib's example platform; it calls oocc's system layer (libsrc/sys).
   There are no directories yet: the path is copied as it is.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdlib.h>
#include <string.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

char * _OOCLIB_realpath( const char * path )
{
    char * copy = malloc( strlen( path ) + 1 );

    if ( copy != NULL )
    {
        strcpy( copy, path );
    }

    return copy;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* No testdriver; tested in driver for fopen(). */
    return TEST_RESULTS;
}

#endif
