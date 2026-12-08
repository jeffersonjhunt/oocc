/* _OOCLIB_fillbuffer( struct _OOCLIB_file_t * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.

   oocc: the native 65816 platform (libsrc/), written for oocc after
   PDCLib's example platform; it calls oocc's system layer (libsrc/sys).
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"
#include "oocc_sys.h"

int _OOCLIB_fillbuffer( struct _OOCLIB_file_t * stream )
{
    int rc = _oocc_read( stream->handle, stream->buffer, stream->bufsize );

    if ( rc > 0 )
    {
        stream->pos.offset += rc;
        stream->bufend = rc;
        stream->bufidx = 0;
        return 0;
    }

    if ( rc < 0 )
    {
        /* errno is set by the system layer */
        stream->status |= _OOCLIB_ERRORFLAG;
        return EOF;
    }

    /* End-of-File */
    stream->status |= _OOCLIB_EOFFLAG;
    return EOF;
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
