/* getenv( const char * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.

   oocc: the native 65816 platform (libsrc/native816), written for oocc after
   PDCLib's example platform; it calls oocc's system layer (libsrc/native816/sys).
   There is no environment: getenv() finds nothing.
*/

#include <stdlib.h>

#ifndef REGTEST

char * getenv( const char * name )
{
    ( void )name;
    return NULL;
}

#endif

#ifdef TEST

#include "_PDCLIB_test.h"

int main( void )
{
    TESTCASE( getenv( "PATH" ) == NULL );
    return TEST_RESULTS;
}

#endif
