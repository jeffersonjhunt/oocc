/* fsetpos( FILE *, const fpos_t * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

#ifndef __STDC_NO_THREADS__
#include <threads.h>
#endif

int fsetpos( struct _OOCLIB_file_t * stream, const struct _OOCLIB_fpos_t * pos )
{
    _OOCLIB_LOCK( stream->mtx );

    if ( stream->status & _OOCLIB_FWRITE )
    {
        if ( _OOCLIB_flushbuffer( stream ) == EOF )
        {
            _OOCLIB_UNLOCK( stream->mtx );
            return EOF;
        }
    }

    /* oocc: as fseek() does: C 7.21.9.3 clears end-of-file, and on an update
       stream the next call may read or write */
    stream->status &= ~ _OOCLIB_EOFFLAG;

    if ( stream->status & _OOCLIB_FRW )
    {
        stream->status &= ~( _OOCLIB_FREAD | _OOCLIB_FWRITE );
    }

    if ( _OOCLIB_seek( stream, pos->offset, SEEK_SET ) == EOF )
    {
        _OOCLIB_UNLOCK( stream->mtx );
        return EOF;
    }

    stream->pos.status = pos->status;
    /* TODO: Add mbstate. */

    _OOCLIB_UNLOCK( stream->mtx );

    return 0;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* fsetpos() tested together with fsetpos(). */
    return TEST_RESULTS;
}

#endif
