/* _PDCLIB_Exit( int status )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.

   oocc: the native 65816 platform (libsrc/native816), written for oocc after
   PDCLib's example platform; it calls oocc's system layer (libsrc/native816/sys).
*/

#include <stdlib.h>

#ifndef REGTEST

#include "pdclib/_PDCLIB_glue.h"
#include "oocc_sys.h"

void _PDCLIB_Exit( int status )
{
    _oocc_exit( status );
}

#endif

#ifdef TEST

#include "_PDCLIB_test.h"

int main( void )
{
#ifndef REGTEST
    int UNEXPECTED_RETURN = 0;
    _PDCLIB_Exit( 0 );
    TESTCASE( UNEXPECTED_RETURN );
#endif
    return TEST_RESULTS;
}

#endif
