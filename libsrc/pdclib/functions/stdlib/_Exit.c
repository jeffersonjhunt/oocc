/* _Exit( int )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
*/

#include <stdlib.h>
#include <stdio.h>

#ifndef REGTEST

#include "pdclib/_PDCLIB_glue.h"

/* oocc: the streams are closed through a hook, set by whatever opens or
   writes one, so that a program that never does links no stdio
   (_PDCLIB_internal.h; plans/lean-start.md)
*/
void ( * _PDCLIB_closeall_hook )( void );

void _Exit( int status )
{
    if ( _PDCLIB_closeall_hook != NULL ) /* oocc */
    {
        _PDCLIB_closeall_hook();
    }
    _PDCLIB_Exit( status );
}

#endif

#ifdef TEST

#include "_PDCLIB_test.h"

int main( void )
{
    int UNEXPECTED_RETURN = 0;
    _Exit( 0 );
    TESTCASE( UNEXPECTED_RETURN );
    return TEST_RESULTS;
}

#endif
