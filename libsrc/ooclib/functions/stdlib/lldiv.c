/* lldiv( long long int, long long int )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc#216: div() in 64 bits, its 16-byte result by the hidden address */

#include <stdlib.h>

#ifndef REGTEST

lldiv_t lldiv( long long int numer, long long int denom )
{
    lldiv_t rc;
    rc.quot = numer / denom;
    rc.rem  = numer % denom;
    return rc;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    lldiv_t result;
    result = lldiv( 5LL, 2LL );
    TESTCASE( result.quot == 2 && result.rem == 1 );
    result = lldiv( -5LL, 2LL );
    TESTCASE( result.quot == -2 && result.rem == -1 );
    result = lldiv( 10000000000LL, -3LL );
    TESTCASE( result.quot == -3333333333LL && result.rem == 1 );
    TESTCASE( sizeof( result.quot ) == sizeof( long long ) );
    TESTCASE( sizeof( result.rem ) == sizeof( long long ) );
    return TEST_RESULTS;
}

#endif
