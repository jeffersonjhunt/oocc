/* vsnprintf( char *, size_t, const char *, va_list )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdarg.h>
#include <stdio.h>
#include <errno.h>  /* oocc */
#include <limits.h> /* oocc */

#ifndef REGTEST

int vsnprintf( char * _OOCLIB_restrict s, size_t n, const char * _OOCLIB_restrict format, _OOCLIB_va_list arg )
{
    /* TODO: This function should interpret format as multibyte characters.  */
    struct _OOCLIB_status_t status;
    /* oocc: a size past INT_MAX is an error, as POSIX and cc65 have it (test/corpus/val/snprintf-test.c) */
    if ( n > INT_MAX )
    {
        errno = EOVERFLOW;
        return -1;
    }
    status.base = 0;
    status.flags = 0;
    status.n = n;
    status.i = 0;
    status.current = 0;
    status.s = s;
    status.width = 0;
    status.prec = EOF;
    status.stream = NULL;
    va_copy( status.arg, arg );

    while ( *format != '\0' )
    {
        const char * rc;

        if ( ( *format != '%' ) || ( ( rc = _OOCLIB_print( format, &status ) ) == format ) )
        {
            /* No conversion specifier, print verbatim */
            if ( status.i < n )
            {
                s[ status.i ] = *format;
            }

            status.i++;
            format++;
        }
        else
        {
            /* Continue parsing after conversion specifier */
            format = rc;
        }
    }

    if ( status.i  < n )
    {
        s[ status.i ] = '\0';
    }
    else if ( n > 0 )
    {
        /* oocc: the output cut short ends with a null character at s[n-1] (C11 7.21.6.5), also where the cut
           falls in text after the last conversion; _OOCLIB_print() puts one there only where it falls in a
           conversion */
        s[ n - 1 ] = '\0';
    }

    va_end( status.arg );
    return status.i;
}

#endif

#ifdef TEST

#include <stddef.h>
#include <stdint.h>
#include <float.h>

#define _OOCLIB_FILEID "stdio/vsnprintf.c"
#define _OOCLIB_STRINGIO

#include "_OOCLIB_test.h"

static int testprintf( char * s, const char * format, ... )
{
    int i;
    va_list arg;
    va_start( arg, format );
    i = vsnprintf( s, 100, format, arg );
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
