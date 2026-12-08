/* atol( const char * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdlib.h>

#ifndef REGTEST

long int atol( const char * s )
{
    return ( long int ) _OOCLIB_atomax( s );
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* no tests for a simple wrapper */
    return TEST_RESULTS;
}

#endif
