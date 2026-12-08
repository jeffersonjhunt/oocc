/* strerror( int )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <string.h>

#ifndef REGTEST

#include <locale.h>

/* TODO: Doing this via a static array is not the way to do it. */
char * strerror( int errnum )
{
    if ( errnum >= _OOCLIB_ERRNO_MAX || errnum < 0 )
    {
        return _OOCLIB_EUNKNOWN_TEXT;
    }
    else
    {
        return _OOCLIB_lc_messages->errno_texts[errnum];
    }
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

#include <stdio.h>
#include <errno.h>

int main( void )
{
    TESTCASE( strerror( ERANGE ) != strerror( EDOM ) );
    return TEST_RESULTS;
}

#endif
