/* imaxdiv( intmax_t, intmax_t )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc#216: enabled with a 64-bit intmax_t (design D2), its 16-byte result by the hidden address */

#include <inttypes.h>

#ifndef REGTEST

imaxdiv_t imaxdiv( intmax_t numer, intmax_t denom )
{
    imaxdiv_t rc;
    rc.quot = numer / denom;
    rc.rem  = numer % denom;
    return rc;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    imaxdiv_t result;
    result = imaxdiv( ( intmax_t )5, ( intmax_t )2 );
    TESTCASE( result.quot == 2 && result.rem == 1 );
    result = imaxdiv( ( intmax_t )-5, ( intmax_t )2 );
    TESTCASE( result.quot == -2 && result.rem == -1 );
    result = imaxdiv( INTMAX_MAX, ( intmax_t )-10 );
    TESTCASE( result.quot == -922337203685477580LL && result.rem == 7 );
    TESTCASE( sizeof( result.quot ) == sizeof( intmax_t ) );
    return TEST_RESULTS;
}

#endif
