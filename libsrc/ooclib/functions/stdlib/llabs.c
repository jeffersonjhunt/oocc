/* llabs( long long int )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc#216: labs() in 64 bits */

#include <stdlib.h>

#ifndef REGTEST

long long int llabs( long long int j )
{
    return ( j >= 0 ) ? j : -j;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

#include <limits.h>

int main( void )
{
    TESTCASE( llabs( 0LL ) == 0LL );
    TESTCASE( llabs( LLONG_MAX ) == LLONG_MAX );
    TESTCASE( llabs( -LLONG_MAX ) == LLONG_MAX );
    TESTCASE( llabs( -4294967296LL ) == 4294967296LL );
    return TEST_RESULTS;
}

#endif
