/* fgets( char *, int, FILE * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

#ifndef __STDC_NO_THREADS__
#include <threads.h>
#endif

char * fgets( char * _OOCLIB_restrict s, int size, struct _OOCLIB_file_t * _OOCLIB_restrict stream )
{
    char * dest = s;

    if ( size == 0 )
    {
        return NULL;
    }

    if ( size == 1 )
    {
        *s = '\0';
        return s;
    }

    _OOCLIB_LOCK( stream->mtx );

    if ( _OOCLIB_prepread( stream ) != EOF )
    {
        do
        {
            if ( _OOCLIB_CHECKBUFFER( stream ) == EOF )
            {
                /* In case of error / EOF before a character is read, this
                   will lead to a \0 be written anyway. Since the results
                   are "indeterminate" by definition, this does not hurt.
                */
                break;
            }
        }
        /* oocc: at most size - 1 characters, so that the null character fits: "--size > 0" read size of them and
           wrote the null character past the array (see ooclib/README.md) */
        while ( ( ( *dest++ = _OOCLIB_GETC( stream ) ) != '\n' ) && ( --size > 1 ) );
    }

    _OOCLIB_UNLOCK( stream->mtx );

    *dest = '\0';
    return ( dest == s ) ? NULL : s;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

#include <string.h>

int main( void )
{
    FILE * fh;
    char buffer[10];
    const char * fgets_test = "foo\nbar\0baz\nweenie";
    TESTCASE( ( fh = fopen( testfile, "wb+" ) ) != NULL );
    TESTCASE( fwrite( fgets_test, 1, 18, fh ) == 18 );
    rewind( fh );
    TESTCASE( fgets( buffer, 10, fh ) == buffer );
    TESTCASE( strcmp( buffer, "foo\n" ) == 0 );
    TESTCASE( fgets( buffer, 10, fh ) == buffer );
    TESTCASE( memcmp( buffer, "bar\0baz\n", 8 ) == 0 );
    TESTCASE( fgets( buffer, 10, fh ) == buffer );
    TESTCASE( strcmp( buffer, "weenie" ) == 0 );
    TESTCASE( feof( fh ) );
    TESTCASE( fseek( fh, -1, SEEK_END ) == 0 );
    /* newlib returns NULL on any n < 2, so we _NOREG these tests. */
    TESTCASE_NOREG( fgets( buffer, 1, fh ) == buffer );
    TESTCASE_NOREG( strcmp( buffer, "" ) == 0 );
    TESTCASE_NOREG( fgets( buffer, 0, fh ) == NULL );
    TESTCASE( ! feof( fh ) );
    TESTCASE_NOREG( fgets( buffer, 1, fh ) == buffer );
    TESTCASE_NOREG( strcmp( buffer, "" ) == 0 );
    TESTCASE( ! feof( fh ) );
    TESTCASE( fgets( buffer, 2, fh ) == buffer );
    TESTCASE( strcmp( buffer, "e" ) == 0 );
    /* oocc: a line longer than the array: size - 1 characters, the null character, and the byte after untouched */
    rewind( fh );
    memset( buffer, 'x', 10 );
    TESTCASE( fgets( buffer, 3, fh ) == buffer );
    TESTCASE( memcmp( buffer, "fo\0x", 4 ) == 0 );
    TESTCASE( fgets( buffer, 3, fh ) == buffer );
    TESTCASE( strcmp( buffer, "o\n" ) == 0 );
    TESTCASE( fseek( fh, 0, SEEK_END ) == 0 );
    TESTCASE( fgets( buffer, 2, fh ) == NULL );
    TESTCASE( feof( fh ) );
    TESTCASE( fclose( fh ) == 0 );
    TESTCASE( remove( testfile ) == 0 );
    return TEST_RESULTS;
}

#endif
