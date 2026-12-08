/* atexit( void (*)( void ) )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdlib.h>

#ifndef REGTEST

extern void ( *_OOCLIB_exitstack[] )( void );
extern size_t _OOCLIB_exitptr;

int atexit( void ( *func )( void ) )
{
    if ( _OOCLIB_exitptr == _OOCLIB_ATEXIT_SLOTS )
    {
        return -1;
    }
    else
    {
        _OOCLIB_exitstack[ _OOCLIB_exitptr++ ] = func;
        return 0;
    }
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

#include <assert.h>

static int flags[ 32 ];

static void counthandler( void )
{
    static int count = 0;
    flags[ count ] = count;
    ++count;
}

static void checkhandler( void )
{
    int i;

    for ( i = 0; i < 32; ++i )
    {
        assert( flags[ i ] == i );
    }
}

int main( void )
{
    int i;
    TESTCASE( atexit( &checkhandler ) == 0 );

    for ( i = 0; i < 32; ++i )
    {
        TESTCASE( atexit( &counthandler ) == 0 );
    }

    return TEST_RESULTS;
}

#endif
