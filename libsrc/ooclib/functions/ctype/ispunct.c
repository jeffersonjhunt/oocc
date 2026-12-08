/* ispunct( int )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <ctype.h>

#ifndef REGTEST

#include <locale.h>

int ispunct( int c )
{
    return ( _OOCLIB_lc_ctype->entry[c].flags & _OOCLIB_CTYPE_PUNCT );
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    TESTCASE( ! ispunct( 'a' ) );
    TESTCASE( ! ispunct( 'z' ) );
    TESTCASE( ! ispunct( 'A' ) );
    TESTCASE( ! ispunct( 'Z' ) );
    TESTCASE( ispunct( '@' ) );
    TESTCASE( ispunct( '.' ) );
    TESTCASE( ! ispunct( '\t' ) );
    TESTCASE( ! ispunct( '\0' ) );
    TESTCASE( ! ispunct( ' ' ) );
    return TEST_RESULTS;
}

#endif
