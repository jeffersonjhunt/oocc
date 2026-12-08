/* tmpnam( char * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

#include <string.h>

char * tmpnam( char * s )
{
    static char filename[ L_tmpnam ];
    FILE * file = tmpfile();

    /* oocc: tmpfile() can fail */
    if ( file == NULL )
    {
        return NULL;
    }

    if ( s == NULL )
    {
        s = filename;
    }

    strcpy( s, file->filename );
    fclose( file );
    return s;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

#include <string.h>

int main( void )
{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    TESTCASE( strlen( tmpnam( NULL ) ) < L_tmpnam );
#pragma GCC diagnostic pop
    return TEST_RESULTS;
}

#endif
