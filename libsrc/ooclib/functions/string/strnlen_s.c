/* strnlen_s( const char *, size_t )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc (plans/upstream-three.md): string.h declares strnlen_s(), but PDCLib
   defines it nowhere (UPSTREAM-BUGS.md). This is C11 K.3.7.4.4: 0 for a null
   pointer; maxsize if there is no null character among the first maxsize
   characters; else the string's length. It has no runtime-constraints, so it
   never calls the constraint handler.
*/

#define __STDC_WANT_LIB_EXT1__ 1
#include <string.h>

#ifndef REGTEST

size_t strnlen_s( const char * s, size_t maxsize )
{
    size_t rc = 0;

    if ( s == NULL )
    {
        return 0;
    }

    while ( rc < maxsize && s[rc] )
    {
        ++rc;
    }

    return rc;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    static const char unterminated[3] = { 'x', 'y', 'z' };
    TESTCASE( strnlen_s( NULL, 5 ) == 0 );
    TESTCASE( strnlen_s( NULL, 0 ) == 0 );
    TESTCASE( strnlen_s( abcde, 3 ) == 3 );
    TESTCASE( strnlen_s( abcde, 5 ) == 5 );
    TESTCASE( strnlen_s( unterminated, 3 ) == 3 );
    TESTCASE( strnlen_s( abcde, 0 ) == 0 );
    TESTCASE( strnlen_s( abcde, 6 ) == 5 );
    TESTCASE( strnlen_s( abcde, 65535u ) == 5 );
    TESTCASE( strnlen_s( "", 4 ) == 0 );
    return TEST_RESULTS;
}

#endif
