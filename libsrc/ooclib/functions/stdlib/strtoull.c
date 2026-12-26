/* strtoull( const char *, char **, int )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc#216: strtoul() in 64 bits (_OOCLIB_strtox_ll) */

#include <limits.h>
#include <stdlib.h>

#ifndef REGTEST

#include <stddef.h>

unsigned long long int strtoull( const char * s, char ** endptr, int base )
{
    unsigned long long int rc;
    char sign = '+';
    const char * p = _OOCLIB_strtox_prelim( s, &sign, &base );

    if ( base < 2 || base > 36 )
    {
        return 0;
    }

    rc = _OOCLIB_strtox_ll( &p, ( unsigned )base, ULLONG_MAX, ULLONG_MAX, &sign );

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
    /* the limit, and one beyond: ULLONG_MAX and ERANGE */
    errno = 0;
    TESTCASE( strtoull( "18446744073709551615", NULL, 10 ) == ULLONG_MAX );
    TESTCASE( errno == 0 );
    TESTCASE( strtoull( "18446744073709551616", &endptr, 10 ) == ULLONG_MAX );
    TESTCASE( errno == ERANGE );
    TESTCASE( *endptr == '\0' );
    /* the bases; a sign negates, as C has it */
    errno = 0;
    TESTCASE( strtoull( "0XFFFFFFFFFFFFFFFF", NULL, 0 ) == ULLONG_MAX );
    TESTCASE( strtoull( "1777777777777777777777", NULL, 8 ) == ULLONG_MAX );
    TESTCASE( strtoull( "-1", NULL, 10 ) == ULLONG_MAX );
    TESTCASE( strtoull( "4294967296", &endptr, 10 ) == 4294967296ULL );
    TESTCASE( *endptr == '\0' );
    TESTCASE( errno == 0 );
    return TEST_RESULTS;
}

#endif
