/* sprintf( char *, const char *, ... )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <errno.h>  /* oocc */
#include <limits.h> /* oocc */

#ifndef REGTEST

int sprintf( char * _OOCLIB_restrict s, const char * _OOCLIB_restrict format, ... )
{
    int rc;
    va_list ap;
    /* oocc: a null buffer is an error, as cc65 has it (test/corpus/val/snprintf-test.c) */
    if ( s == NULL )
    {
        errno = EINVAL;
        return -1;
    }
    va_start( ap, format );
    rc = vsnprintf( s, INT_MAX, format, ap ); /* oocc: INT_MAX, as vsnprintf errs past it */
    va_end( ap );
    return rc;
}

#endif

#ifdef TEST

#include <stddef.h>
#include <float.h>

#define _OOCLIB_FILEID "stdio/sprintf.c"
#define _OOCLIB_STRINGIO

#include "_OOCLIB_test.h"

#define testprintf( s, ... ) sprintf( s, __VA_ARGS__ )

int main( void )
{
    char target[100];
#include "printf_testcases.h"
    return TEST_RESULTS;
}

#endif
