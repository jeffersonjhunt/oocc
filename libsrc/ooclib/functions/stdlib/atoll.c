/* atoll( const char * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc#216: atol() in 64 bits, its own loop (_OOCLIB_atomax() is the 32-bit one) */

#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifndef REGTEST

long long int atoll( const char * s )
{
    long long int rc = 0;
    char sign = '+';
    const char * x;

    while ( isspace( (unsigned char)*s ) )
    {
        ++s;
    }

    if ( *s == '+' )
    {
        ++s;
    }
    else if ( *s == '-' )
    {
        sign = *( s++ );
    }

    while ( ( x = (const char *)memchr( _OOCLIB_digits, tolower( (unsigned char)*( s++ ) ), 10 ) ) != NULL )
    {
        rc = rc * 10 + ( x - _OOCLIB_digits );
    }

    return ( sign == '+' ) ? rc : -rc;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    TESTCASE( atoll( "9223372036854775807" ) == 9223372036854775807LL );
    TESTCASE( atoll( " \n\v\t\f-4294967296xyz" ) == -4294967296LL );
    return TEST_RESULTS;
}

#endif
