/* vsprintf( char *, const char *, va_list )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <errno.h>  /* oocc */
#include <limits.h> /* oocc */

#ifndef REGTEST

int vsprintf( char * _OOCLIB_restrict s, const char * _OOCLIB_restrict format, va_list arg )
{
    /* oocc: a null buffer is an error, as cc65 has it (test/corpus/val/snprintf-test.c) */
    if ( s == NULL )
    {
        errno = EINVAL;
        return -1;
    }
    return vsnprintf( s, INT_MAX, format, arg ); /* oocc: INT_MAX, as vsnprintf errs past it */
}

#endif

#ifdef TEST

#include <stddef.h>
#include <float.h>

#define _OOCLIB_FILEID "stdio/vsprintf.c"
#define _OOCLIB_STRINGIO

#include "_OOCLIB_test.h"

static int testprintf( char * s, const char * format, ... )
{
    int i;
    va_list arg;
    va_start( arg, format );
    i = vsprintf( s, format, arg );
    va_end( arg );
    return i;
}

int main( void )
{
    char target[100];
#include "printf_testcases.h"
    return TEST_RESULTS;
}

#endif
