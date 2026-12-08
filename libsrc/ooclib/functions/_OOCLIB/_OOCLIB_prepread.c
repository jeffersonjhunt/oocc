/* _OOCLIB_prepread( struct _OOCLIB_file_t * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

int _OOCLIB_prepread( struct _OOCLIB_file_t * stream )
{
    /* oocc: _OOCLIB_FAPPEND isn't refused: an "a+" stream may be read (C 7.21.5.3), and "a" alone is refused by
       its having neither _OOCLIB_FREAD nor _OOCLIB_FRW (see ooclib/README.md) */
    if ( ( stream->bufidx > stream->bufend ) ||
         ( stream->status & ( _OOCLIB_FWRITE | _OOCLIB_ERRORFLAG | _OOCLIB_WIDESTREAM | _OOCLIB_EOFFLAG ) ) ||
         !( stream->status & ( _OOCLIB_FREAD | _OOCLIB_FRW ) ) )
    {
        /* Function called on illegal (e.g. output) stream. */
        *_OOCLIB_errno_func() = _OOCLIB_EBADF;
        stream->status |= _OOCLIB_ERRORFLAG;
        return EOF;
    }

    stream->status |= _OOCLIB_FREAD | _OOCLIB_BYTESTREAM;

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
