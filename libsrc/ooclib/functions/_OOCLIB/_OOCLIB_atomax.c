/* _OOCLIB_atomax( const char * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <string.h>
#include <ctype.h>

#ifndef REGTEST

/* oocc#216: in the 32-bit path's type, for atoi() and atol() */
_OOCLIB_xmax_t _OOCLIB_atomax( const char * s )
{
    _OOCLIB_xmax_t rc = 0;
    char sign = '+';
    const char * x;

    /* TODO: In other than "C" locale, additional patterns may be defined     */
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

    /* TODO: Earlier version was missing tolower() but was not caught by tests */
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
#ifndef REGTEST
    /* basic functionality */
    TESTCASE( _OOCLIB_atomax( "123" ) == 123 );
    /* testing skipping of leading whitespace and trailing garbage */
    TESTCASE( _OOCLIB_atomax( " \n\v\t\f123xyz" ) == 123 );
#endif
    return TEST_RESULTS;
}

#endif
