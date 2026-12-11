/* fflush( FILE * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

#ifndef __STDC_NO_THREADS__
#include <threads.h>
extern mtx_t _OOCLIB_filelist_mtx;
#endif

extern struct _OOCLIB_file_t * _OOCLIB_filelist;

int fflush( struct _OOCLIB_file_t * stream )
{
    int rc = 0;

    if ( stream == NULL )
    {
        _OOCLIB_LOCK( _OOCLIB_filelist_mtx );
        stream = _OOCLIB_filelist;

        /* TODO: Check what happens when fflush( NULL ) encounters write errors, in other libs */
        while ( stream != NULL )
        {
            _OOCLIB_LOCK( stream->mtx );

            if ( stream->status & _OOCLIB_FWRITE )
            {
                if ( _OOCLIB_flushbuffer( stream ) == EOF )
                {
                    rc = EOF;
                }
                else if ( stream->status & _OOCLIB_FRW )
                {
                    /* oocc: an update stream may be read next (C 7.21.5.3) */
                    stream->status &= ~_OOCLIB_FWRITE;
                }
            }

            _OOCLIB_UNLOCK( stream->mtx );

            stream = stream->next;
        }

        _OOCLIB_UNLOCK( _OOCLIB_filelist_mtx );
    }
    else
    {
        _OOCLIB_LOCK( stream->mtx );

        /* oocc: only what was written is flushed, as for NULL above: a stream
           last read holds what it read ahead, which isn't to be written back.
           An update stream flushed may be read next (C 7.21.5.3).
        */
        if ( stream->status & _OOCLIB_FWRITE )
        {
            rc = _OOCLIB_flushbuffer( stream );

            if ( rc == 0 && ( stream->status & _OOCLIB_FRW ) )
            {
                stream->status &= ~_OOCLIB_FWRITE;
            }
        }

        _OOCLIB_UNLOCK( stream->mtx );
    }

    return rc;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Testing covered by ftell.c */
    return TEST_RESULTS;
}

#endif
