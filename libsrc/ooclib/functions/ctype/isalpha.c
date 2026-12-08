/* isalpha( int )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <ctype.h>

#ifndef REGTEST

#include <locale.h>

int isalpha( int c )
{
    return ( _OOCLIB_lc_ctype->entry[c].flags & _OOCLIB_CTYPE_ALPHA );
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    TESTCASE( isalpha( 'a' ) );
    TESTCASE( isalpha( 'z' ) );
    TESTCASE( ! isalpha( ' ' ) );
    TESTCASE( ! isalpha( '1' ) );
    TESTCASE( ! isalpha( '@' ) );
    return TEST_RESULTS;
}

#endif
