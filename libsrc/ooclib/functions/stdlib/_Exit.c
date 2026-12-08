/* _Exit( int )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdlib.h>
#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

/* oocc: the streams are closed through a hook, set by whatever opens or
   writes one, so that a program that never does links no stdio
   (_OOCLIB_internal.h; plans/lean-start.md)
*/
void ( * _OOCLIB_closeall_hook )( void );

void _Exit( int status )
{
    if ( _OOCLIB_closeall_hook != NULL ) /* oocc */
    {
        _OOCLIB_closeall_hook();
    }
    _OOCLIB_Exit( status );
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    int UNEXPECTED_RETURN = 0;
    _Exit( 0 );
    TESTCASE( UNEXPECTED_RETURN );
    return TEST_RESULTS;
}

#endif
