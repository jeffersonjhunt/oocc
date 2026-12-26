/* vfprintf( FILE *, const char *, va_list )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

#ifndef __STDC_NO_THREADS__
#include <threads.h>
#endif

int vfprintf( struct _OOCLIB_file_t * _OOCLIB_restrict stream, const char * _OOCLIB_restrict format, va_list arg )
{
    /* TODO: This function should interpret format as multibyte characters.  */
    struct _OOCLIB_status_t status;
    status.base = 0;
    status.flags = 0;
    status.n = SIZE_MAX;
    status.i = 0;
    status.current = 0;
    status.s = NULL;
    status.width = 0;
    status.prec = EOF;
    status.stream = stream;

    _OOCLIB_LOCK( stream->mtx );

    if ( _OOCLIB_prepwrite( stream ) == EOF )
    {
        _OOCLIB_UNLOCK( stream->mtx );
        return EOF;
    }

    va_copy( status.arg, arg );

    while ( *format != '\0' )
    {
        const char * rc;

        if ( ( *format != '%' ) || ( ( rc = _OOCLIB_print( format, &status ) ) == format ) )
        {
            /* No conversion specifier, print verbatim */
            stream->buffer[ stream->bufidx++ ] = *format;

            if ( ( stream->bufidx == stream->bufsize )
                 || ( ( stream->status & _IOLBF ) && ( *format == '\n' ) )
                 || ( stream->status & _IONBF )
               )
            {
                if ( _OOCLIB_flushbuffer( stream ) != 0 )
                {
                    _OOCLIB_UNLOCK( stream->mtx );
                    return EOF;
                }
            }

            ++format;
            status.i++;
        }
        else
        {
            /* Continue parsing after conversion specifier */
            format = rc;

            /* oocc#225: a conversion's putc() whose flush failed left the
               buffer full, which the next verbatim byte would go past; the
               stream's error, clear at the start (prepwrite), is printf's
            */
            if ( stream->status & _OOCLIB_ERRORFLAG )
            {
                va_end( status.arg );
                _OOCLIB_UNLOCK( stream->mtx );
                return EOF;
            }
        }
    }

    va_end( status.arg );
    _OOCLIB_UNLOCK( stream->mtx );
    return status.i;
}

#endif

#ifdef TEST

#include <stddef.h>
#include <float.h>

#define _OOCLIB_FILEID "stdio/vfprintf.c"
#define _OOCLIB_FILEIO

#include "_OOCLIB_test.h"

static int testprintf( FILE * stream, const char * format, ... )
{
    int i;
    va_list arg;
    va_start( arg, format );
    i = vfprintf( stream, format, arg );
    va_end( arg );
    return i;
}

int main( void )
{
    FILE * target;
    TESTCASE( ( target = tmpfile() ) != NULL );
#include "printf_testcases.h"
    TESTCASE( fclose( target ) == 0 );
    return TEST_RESULTS;
}

#endif
