/* _OOCLIB_seek( struct _OOCLIB_file_t *, long, int )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.

   oocc: the native 65816 platform (libsrc/), written for oocc after
   PDCLib's example platform; it calls oocc's system layer (libsrc/sys).
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"
#include "oocc_sys.h"

_OOCLIB_int_least32_t _OOCLIB_seek( struct _OOCLIB_file_t * stream, _OOCLIB_int_least32_t offset, int whence )
{
    long rc;

    switch ( whence )
    {
        case SEEK_SET:
        case SEEK_CUR:
        case SEEK_END:
            /* EMPTY - OK */
            break;

        default:
            *_OOCLIB_errno_func() = _OOCLIB_EINVAL;
            return EOF;
    }

    rc = _oocc_seek( stream->handle, offset, whence );

    if ( rc != EOF )
    {
        stream->ungetidx = 0;
        stream->bufidx = 0;
        stream->bufend = 0;
        stream->pos.offset = rc;
        return rc;
    }

    /* errno is set by the system layer */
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
