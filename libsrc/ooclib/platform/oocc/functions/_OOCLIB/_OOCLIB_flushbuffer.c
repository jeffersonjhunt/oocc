/* _OOCLIB_flushbuffer( struct _OOCLIB_file_t * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.

   oocc: the native 65816 platform (libsrc/), written for oocc after
   PDCLib's example platform; it calls oocc's system layer (libsrc/sys).
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>
#include <string.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"
#include "oocc_sys.h"

int _OOCLIB_flushbuffer( struct _OOCLIB_file_t * stream )
{
    /* No text stream conversion: '\n' is written as it is */
    int rc = _oocc_write( stream->handle, stream->buffer, stream->bufidx );

    if ( rc < 0 || ( _OOCLIB_size_t )rc != stream->bufidx )
    {
        /* Keep what wasn't written; errno is set by the system layer */
        if ( rc > 0 )
        {
            stream->bufidx -= rc;
            stream->pos.offset += rc;
            memmove( stream->buffer, stream->buffer + rc, stream->bufidx );
        }

        stream->status |= _OOCLIB_ERRORFLAG;
        return EOF;
    }

    stream->pos.offset += rc;
    stream->bufidx = 0;
    return 0;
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
