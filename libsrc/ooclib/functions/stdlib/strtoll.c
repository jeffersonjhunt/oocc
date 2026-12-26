/* strtoll( const char *, char **, int )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc#216: strtol() in 64 bits (_OOCLIB_strtox_ll) */

#include <limits.h>
#include <stdlib.h>

#ifndef REGTEST

#include <stddef.h>

long long int strtoll( const char * s, char ** endptr, int base )
{
    long long int rc;
    char sign = '+';
    const char * p = _OOCLIB_strtox_prelim( s, &sign, &base );

    if ( base < 2 || base > 36 )
    {
        return 0;
    }

    if ( sign == '+' )
    {
        rc = ( long long int )_OOCLIB_strtox_ll( &p, ( unsigned )base, ( unsigned long long )LLONG_MAX, ( unsigned long long )LLONG_MAX, &sign );
    }
    else
    {
        rc = ( long long int )_OOCLIB_strtox_ll( &p, ( unsigned )base, ( unsigned long long )LLONG_MIN, ( ( unsigned long long )LLONG_MAX + 1 ), &sign );
    }

    if ( endptr != NULL )
    {
        *endptr = ( p != NULL ) ? ( char * ) p : ( char * ) s;
    }

    return ( sign == '+' ) ? rc : -rc;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

#include <errno.h>

int main( void )
{
    char * endptr;
    /* the limits, and one beyond each: the limit and ERANGE */
    errno = 0;
    TESTCASE( strtoll( "9223372036854775807", NULL, 10 ) == LLONG_MAX );
    TESTCASE( strtoll( "-9223372036854775808", NULL, 10 ) == LLONG_MIN );
    TESTCASE( errno == 0 );
    TESTCASE( strtoll( "9223372036854775808", &endptr, 10 ) == LLONG_MAX );
    TESTCASE( errno == ERANGE );
    TESTCASE( *endptr == '\0' );
    errno = 0;
    TESTCASE( strtoll( "-9223372036854775809", NULL, 10 ) == LLONG_MIN );
    TESTCASE( errno == ERANGE );
    /* the bases, and the prefix */
    errno = 0;
    TESTCASE( strtoll( "0x7fffffffffffffff", NULL, 0 ) == LLONG_MAX );
    TESTCASE( strtoll( "-0x8000000000000000", NULL, 16 ) == LLONG_MIN );
    TESTCASE( strtoll( "777777777777777777777", NULL, 8 ) == LLONG_MAX );
    TESTCASE( strtoll( "  -4294967296xyz", &endptr, 10 ) == -4294967296LL );
    TESTCASE( *endptr == 'x' );
    TESTCASE( errno == 0 );
    return TEST_RESULTS;
}

#endif
