/* fwrite( const void *, size_t, size_t, FILE * )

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

size_t fwrite( const void * _OOCLIB_restrict ptr, size_t size, size_t nmemb, struct _OOCLIB_file_t * _OOCLIB_restrict stream )
{
    const char * src = ( const char * )ptr;
    _OOCLIB_size_t offset = 0;
    size_t total;
    size_t done = 0;
    size_t n;
    size_t k;

    /* oocc: nothing to write is 0 written (C 7.21.8.2); the byte loop gave nmemb for a size of 0 */
    if ( size == 0 || nmemb == 0 )
    {
        return 0;
    }

    /* oocc: the bytes asked for, as fread()'s (oocc#91) */
    if ( size != 1 && nmemb != 1 && nmemb > ( size_t )-1 / size )
    {
        nmemb = ( size_t )-1 / size;
    }

    total = size * nmemb;

    _OOCLIB_LOCK( stream->mtx );

    if ( _OOCLIB_prepwrite( stream ) == EOF )
    {
        _OOCLIB_UNLOCK( stream->mtx );
        return 0;
    }

    /* oocc#177: a request at least as large as the buffer, or one across a bank, writes what the buffer holds, then
       the rest straight from the caller's memory (under OODOS by DMA), not through the buffer: nothing is left
       buffered, for any mode */
    if ( _OOCLIB_LARGEIO( stream, src, total ) )
    {
        if ( stream->bufidx != 0 && _OOCLIB_flushbuffer( stream ) == EOF )
        {
            _OOCLIB_UNLOCK( stream->mtx );
            return 0;
        }

        done = _OOCLIB_writelarge( stream, src, total );
        _OOCLIB_UNLOCK( stream->mtx );
        return size == 1 ? done : nmemb == 1 ? ( done == total ) : done / size;
    }

    /* oocc#177: into the buffer a run at a time, by memcpy(), not a byte at a time */
    while ( done < total )
    {
        n = stream->bufsize - stream->bufidx;

        if ( n > total - done )
        {
            n = total - done;
        }

        memcpy( stream->buffer + stream->bufidx, src + done, n );

        if ( stream->status & _IOLBF )
        {
            /* Remember the last newline, in case we have to do a partial line-buffered flush */
            for ( k = n; k != 0; --k )
            {
                /* (the buffer's copy: the source's index would wrap within its bank) */
                if ( stream->buffer[ stream->bufidx + k - 1 ] == '\n' )
                {
                    offset = stream->bufidx + k;
                    break;
                }
            }
        }

        stream->bufidx += n;
        done += n;

        if ( stream->bufidx == stream->bufsize )
        {
            if ( _OOCLIB_flushbuffer( stream ) == EOF )
            {
                /* Returning number of objects completely buffered before the one whose byte filled the buffer, as
                   the byte loop did */
                _OOCLIB_UNLOCK( stream->mtx );
                return ( done - 1 ) / size;
            }

            offset = 0;
        }
    }

    /* Fully-buffered streams are OK. Non-buffered streams must be flushed,
       line-buffered streams only if there's a newline in the buffer.
    */
    switch ( stream->status & ( _IONBF | _IOLBF ) )
    {
        case _IONBF:
            if ( _OOCLIB_flushbuffer( stream ) == EOF )
            {
                /* We are in a pinch here. We have an error, which requires a
                   return value < nmemb. On the other hand, all objects have
                   been written to buffer, which means all the caller had to
                   do was removing the error cause, and re-flush the stream...
                   Catch 22. We'll return a value one short, to indicate the
                   error, and can't really do anything about the inconsistency.
                */
                _OOCLIB_UNLOCK( stream->mtx );
                return nmemb - 1;
            }

            break;

        case _IOLBF:
            if ( offset > 0 )
            {
                size_t bufidx = stream->bufidx;
                stream->bufidx = offset;

                if ( _OOCLIB_flushbuffer( stream ) == EOF )
                {
                    /* See comment above. oocc#225: a short flush moved what
                       it didn't write of the lines to the buffer's start, now
                       stream->bufidx long: what came after them follows it,
                       so no byte the flush wrote is kept to be written again
                    */
                    memmove( stream->buffer + stream->bufidx, stream->buffer + offset, bufidx - offset );
                    stream->bufidx += bufidx - offset;
                    _OOCLIB_UNLOCK( stream->mtx );
                    return nmemb - 1;
                }

                stream->bufidx = bufidx - offset;
                memmove( stream->buffer, stream->buffer + offset, stream->bufidx );
            }
    }

    _OOCLIB_UNLOCK( stream->mtx );
    return nmemb;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Testing covered by fread(). */
    return TEST_RESULTS;
}

#endif
