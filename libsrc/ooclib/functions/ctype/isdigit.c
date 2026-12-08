/* isdigit( int )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <ctype.h>

#ifndef REGTEST

#include <locale.h>

int isdigit( int c )
{
    return ( c >= _OOCLIB_lc_ctype->digits_low && c <= _OOCLIB_lc_ctype->digits_high );
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    TESTCASE( isdigit( '0' ) );
    TESTCASE( isdigit( '9' ) );
    TESTCASE( ! isdigit( ' ' ) );
    TESTCASE( ! isdigit( 'a' ) );
    TESTCASE( ! isdigit( '@' ) );
    return TEST_RESULTS;
}

#endif
