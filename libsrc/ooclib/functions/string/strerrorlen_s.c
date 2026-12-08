/* strerrorlen_s( errno_t error )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#define __STDC_WANT_LIB_EXT1__ 1
#include <string.h>

#ifndef REGTEST

size_t strerrorlen_s( errno_t errnum )
{
    return strlen( strerror( errnum ) );
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    TESTCASE( NO_TESTDRIVER );
    return TEST_RESULTS;
}

#endif
