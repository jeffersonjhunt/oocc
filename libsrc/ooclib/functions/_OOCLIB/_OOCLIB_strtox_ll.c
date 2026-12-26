/* _OOCLIB_strtox_ll( const char **, int, unsigned long long, unsigned long long, int )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc#216: _OOCLIB_strtox_main() in 64 bits, a module of its own, for
   strtoll(), strtoull(), strtoimax() and strtoumax(): strtol() and strtoul()
   keep the 32-bit one, and link no 64-bit arithmetic
*/

#include <ctype.h>
#include <errno.h>
#include <string.h>
#include <stdint.h>

#ifndef REGTEST

unsigned long long _OOCLIB_strtox_ll( const char ** p, unsigned int base, unsigned long long error, unsigned long long limit, char * sign )
{
    unsigned long long rc = 0;
    int digit = -1;
    const char * x;
    unsigned long long limval = limit / base;
    int limdigit = limit % base;

    while ( ( x = (const char *)memchr( _OOCLIB_digits, tolower( (unsigned char)**p ), base ) ) != NULL )
    {
        digit = x - _OOCLIB_digits;

        if ( ( rc < limval ) || ( ( rc == limval ) && ( digit <= limdigit ) ) )
        {
            rc = rc * base + ( unsigned )digit;
            ++( *p );
        }
        else
        {
            errno = ERANGE;

            /* TODO: Only if endptr != NULL - but do we really want *another* parameter? */
            /* TODO: Earlier version was missing tolower() here but was not caught by tests */
            while ( memchr( _OOCLIB_digits, tolower( (unsigned char)**p ), base ) != NULL )
            {
                ++( *p );
            }

            /* TODO: This is ugly, but keeps caller from negating the error value */
            *sign = '+';
            return error;
        }
    }

    if ( digit == -1 )
    {
        *p = NULL;
        return 0;
    }

    return rc;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

#include <errno.h>

int main( void )
{
#ifndef REGTEST
    const char * p;
    char test[] = "18446744073709551615_";
    char over[] = "18446744073709551616";
    char sign = '-';
    /* the largest value, and the end it stops at */
    p = test;
    errno = 0;
    TESTCASE( _OOCLIB_strtox_ll( &p, 10u, 0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL, &sign ) == 0xFFFFFFFFFFFFFFFFULL );
    TESTCASE( errno == 0 );
    TESTCASE( p == &test[20] );
    TESTCASE( sign == '-' );
    /* one beyond: the error value, ERANGE, every digit read, and the sign made '+' */
    p = over;
    TESTCASE( _OOCLIB_strtox_ll( &p, 10u, 7ULL, 0xFFFFFFFFFFFFFFFFULL, &sign ) == 7ULL );
    TESTCASE( errno == ERANGE );
    TESTCASE( p == &over[20] );
    TESTCASE( sign == '+' );
#endif
    return TEST_RESULTS;
}

#endif
