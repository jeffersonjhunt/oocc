/* fread( void *, size_t, size_t, struct * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>
#include <string.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

#ifndef __STDC_NO_THREADS__
#include <threads.h>
#endif

size_t fread( void * _OOCLIB_restrict ptr, size_t size, size_t nmemb, struct _OOCLIB_file_t * _OOCLIB_restrict stream )
{
    char * dest = ( char * )ptr;
    size_t total;
    size_t done = 0;
    size_t n;

    if ( size == 0 || nmemb == 0 )
    {
        return 0;
    }

    /* oocc: the bytes asked for, all the elements' together; an object is at most SIZE_MAX bytes, so no more
       elements than fit in that are read (one element always fits: no divide for it, oocc#91) */
    if ( size != 1 && nmemb != 1 && nmemb > ( size_t )-1 / size )
    {
        nmemb = ( size_t )-1 / size;
    }

    total = size * nmemb;

    _OOCLIB_LOCK( stream->mtx );

    if ( _OOCLIB_prepread( stream ) == EOF )
    {
        _OOCLIB_UNLOCK( stream->mtx );
        return 0;
    }

    /* oocc#177: a request at least as large as the buffer, or one across a bank, takes ungetc()'s byte and what the
       buffer holds, then reads the rest straight into the destination (under OODOS by DMA), not through the buffer */
    if ( _OOCLIB_LARGEIO( stream, dest, total ) )
    {
        done = _OOCLIB_readlarge( stream, dest, total );
    }
    else
    {
        /* oocc: from the stream buffer to the destination a run at a time, by memcpy(), not a byte at a time;
           ungetc()'s bytes, and a buffer to fill, still by _OOCLIB_CHECKBUFFER() and _OOCLIB_GETC() */
        while ( done < total )
        {
            if ( _OOCLIB_CHECKBUFFER( stream ) == EOF )
            {
                /* Could not read requested data: the whole elements read */
                break;
            }

            if ( stream->ungetidx != 0 )
            {
                dest[ done++ ] = _OOCLIB_GETC( stream );
            }
            else
            {
                n = stream->bufend - stream->bufidx;

                if ( n > total - done )
                {
                    n = total - done;
                }

                memcpy( dest + done, stream->buffer + stream->bufidx, n );
                stream->bufidx += n;
                done += n;
            }
        }
    }

    _OOCLIB_UNLOCK( stream->mtx );

    /* oocc: the whole elements read; for one element, no divide (oocc#91) */
    return size == 1 ? done : nmemb == 1 ? ( done == total ) : done / size;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    FILE * fh;
    const char * message = "Testing fwrite()...\n";
    char buffer[21];
    buffer[20] = 'x';
    TESTCASE( ( fh = tmpfile() ) != NULL );
    /* fwrite() / readback */
    TESTCASE( fwrite( message, 1, 20, fh ) == 20 );
    rewind( fh );
    TESTCASE( fread( buffer, 1, 20, fh ) == 20 );
    TESTCASE( memcmp( buffer, message, 20 ) == 0 );
    TESTCASE( buffer[20] == 'x' );
    /* same, different nmemb / size settings */
    rewind( fh );
    TESTCASE( memset( buffer, '\0', 20 ) == buffer );
    TESTCASE( fwrite( message, 5, 4, fh ) == 4 );
    rewind( fh );
    TESTCASE( fread( buffer, 5, 4, fh ) == 4 );
    TESTCASE( memcmp( buffer, message, 20 ) == 0 );
    TESTCASE( buffer[20] == 'x' );
    /* same... */
    rewind( fh );
    TESTCASE( memset( buffer, '\0', 20 ) == buffer );
    TESTCASE( fwrite( message, 20, 1, fh ) == 1 );
    rewind( fh );
    TESTCASE( fread( buffer, 20, 1, fh ) == 1 );
    TESTCASE( memcmp( buffer, message, 20 ) == 0 );
    TESTCASE( buffer[20] == 'x' );
    /* Done. */
    TESTCASE( fclose( fh ) == 0 );
    /* oocc: runs copied from the buffer by memcpy(), and fgetc()'s byte read in place: 1,000 bytes, more than the
       buffer holds, read across its refills, after ungetc(), mixed with fgetc(), and a last element cut short */
    {
        static char big[ 1000 ];
        static char back[ 1000 ];
        int i;
        TESTCASE( ( fh = tmpfile() ) != NULL );
        for ( i = 0; i < 1000; ++i )
        {
            big[ i ] = ( char )( i * 7 + i / 256 );
        }
        TESTCASE( fwrite( big, 1, 1000, fh ) == 1000 );
        rewind( fh );
        TESTCASE( fread( back, 1, 1000, fh ) == 1000 );
        TESTCASE( memcmp( back, big, 1000 ) == 0 );
        rewind( fh );
        TESTCASE( fgetc( fh ) == ( unsigned char )big[ 0 ] );
        TESTCASE( getc( fh ) == ( unsigned char )big[ 1 ] );
        TESTCASE( ungetc( 'Q', fh ) == 'Q' );
        TESTCASE( fread( back, 3, 100, fh ) == 100 );
        TESTCASE( back[ 0 ] == 'Q' && memcmp( back + 1, big + 2, 299 ) == 0 );
        TESTCASE( ftell( fh ) == 301 );
        for ( i = 301; i < 600; ++i )
        {
            if ( fgetc( fh ) != ( unsigned char )big[ i ] )
            {
                break;
            }
        }
        TESTCASE( i == 600 );
        TESTCASE( ftell( fh ) == 600 );
        TESTCASE( fread( back, 0, 5, fh ) == 0 && fread( back, 5, 0, fh ) == 0 );
        TESTCASE( fread( back, 7, 100, fh ) == 57 );
        TESTCASE( memcmp( back, big + 600, 400 ) == 0 );
        TESTCASE( feof( fh ) && fgetc( fh ) == EOF );
        /* oocc#91: one element, counted without a divide: whole, and cut short */
        TESTCASE( fseek( fh, 980, SEEK_SET ) == 0 && fread( back, 20, 1, fh ) == 1 );
        TESTCASE( memcmp( back, big + 980, 20 ) == 0 );
        TESTCASE( fseek( fh, 990, SEEK_SET ) == 0 && fread( back, 20, 1, fh ) == 0 );
        TESTCASE( fclose( fh ) == 0 );
    }
    /* oocc#177: requests at least as large as the buffer (2 KB) go straight between the caller's memory and the
       file: mixed with small ones, after ungetc(), with fseek() and ftell() between, on an update stream switching
       from reading to writing and back, and cut short at the end */
    {
        static char big[ 5000 ];
        static char back[ 5000 ];
        int i;
        TESTCASE( ( fh = tmpfile() ) != NULL );
        for ( i = 0; i < 5000; ++i )
        {
            big[ i ] = ( char )( i * 13 + i / 251 );
        }
        TESTCASE( fwrite( big, 1, 100, fh ) == 100 );
        TESTCASE( fwrite( big + 100, 1, 3000, fh ) == 3000 );
        TESTCASE( fwrite( big + 3100, 100, 19, fh ) == 19 );
        TESTCASE( ftell( fh ) == 5000 );
        rewind( fh );
        TESTCASE( fread( back, 1, 10, fh ) == 10 );
        TESTCASE( fread( back + 10, 1, 4000, fh ) == 4000 );
        TESTCASE( ftell( fh ) == 4010 );
        TESTCASE( memcmp( back, big, 4010 ) == 0 );
        TESTCASE( fgetc( fh ) == ( unsigned char )big[ 4010 ] );
        TESTCASE( ungetc( 'Q', fh ) == 'Q' );
        TESTCASE( ftell( fh ) == 4010 );
        TESTCASE( fread( back, 1, 2500, fh ) == 990 );
        TESTCASE( back[ 0 ] == 'Q' && memcmp( back + 1, big + 4011, 989 ) == 0 );
        TESTCASE( feof( fh ) && !ferror( fh ) );
        TESTCASE( fseek( fh, 1000, SEEK_SET ) == 0 );
        TESTCASE( fread( back, 2048, 1, fh ) == 1 );
        TESTCASE( ftell( fh ) == 3048 && memcmp( back, big + 1000, 2048 ) == 0 );
        /* written over the middle, after a read */
        TESTCASE( fseek( fh, 500, SEEK_SET ) == 0 );
        memset( back, 'w', 3000 );
        TESTCASE( fwrite( back, 1, 3000, fh ) == 3000 );
        TESTCASE( ftell( fh ) == 3500 );
        TESTCASE( fseek( fh, 0, SEEK_SET ) == 0 );
        TESTCASE( fread( back, 1, 5000, fh ) == 5000 );
        TESTCASE( memcmp( back, big, 500 ) == 0 && memcmp( back + 3500, big + 3500, 1500 ) == 0 );
        for ( i = 500; i < 3500 && back[ i ] == 'w'; ++i )
        {
        }
        TESTCASE( i == 3500 );
        /* a small write after a large one, then fflush() and a read */
        TESTCASE( fseek( fh, 0, SEEK_END ) == 0 );
        TESTCASE( fwrite( big, 1, 2500, fh ) == 2500 && fwrite( big, 1, 7, fh ) == 7 );
        TESTCASE( ftell( fh ) == 7507 && fflush( fh ) == 0 );
        TESTCASE( fread( back, 1, 3000, fh ) == 0 && feof( fh ) && !ferror( fh ) );
        TESTCASE( fseek( fh, -2507, SEEK_END ) == 0 );
        TESTCASE( fread( back, 1, 3000, fh ) == 2507 && feof( fh ) );
        TESTCASE( memcmp( back, big, 2500 ) == 0 && memcmp( back + 2500, big, 7 ) == 0 );
        TESTCASE( fseek( fh, 4000, SEEK_SET ) == 0 && fread( back, 1000, 3, fh ) == 3 );
        TESTCASE( fread( back, 1000, 3, fh ) == 0 && feof( fh ) );
        TESTCASE( fclose( fh ) == 0 );
    }
    return TEST_RESULTS;
}

#endif
