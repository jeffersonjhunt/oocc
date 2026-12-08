/* _OOCLIB_digits

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#ifndef REGTEST

#include "ooclib/_OOCLIB_internal.h"

const char _OOCLIB_digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";

/* For _OOCLIB/print.c only; obsolete with ctype.h */
const char _OOCLIB_Xdigits[] = "0123456789ABCDEF";

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

#include <string.h>

int main( void )
{
#ifndef REGTEST
    TESTCASE( strcmp( _OOCLIB_digits, "0123456789abcdefghijklmnopqrstuvwxyz" ) == 0 );
    TESTCASE( strcmp( _OOCLIB_Xdigits, "0123456789ABCDEF" ) == 0 );
#endif
    return TEST_RESULTS;
}

#endif
