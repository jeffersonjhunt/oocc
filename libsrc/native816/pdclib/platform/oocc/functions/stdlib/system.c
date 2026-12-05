/* system( const char * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.

   oocc: the native 65816 platform (libsrc/native816), written for oocc after
   PDCLib's example platform; it calls oocc's system layer (libsrc/native816/sys).
   There is no command processor: system( NULL ) gives 0, as C says it must.
*/

#include <stdlib.h>

#ifndef REGTEST

int system( const char * string )
{
    ( void )string;
    return 0;
}

#endif

#ifdef TEST

#include "_PDCLIB_test.h"

int main( void )
{
    TESTCASE( system( NULL ) == 0 );
    return TEST_RESULTS;
}

#endif
