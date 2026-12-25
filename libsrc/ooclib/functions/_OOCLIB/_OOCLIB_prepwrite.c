/* _OOCLIB_prepwrite( struct _OOCLIB_file_t * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

/* oocc#203: set by fopen() and freopen() for an append stream */
void ( * _OOCLIB_appendpos_hook )( struct _OOCLIB_file_t * stream );

int _OOCLIB_prepwrite( struct _OOCLIB_file_t * stream )
{
    if ( ( stream->bufidx < stream->bufend ) || ( stream->ungetidx > 0 ) ||
         ( stream->status & ( _OOCLIB_FREAD | _OOCLIB_ERRORFLAG | _OOCLIB_WIDESTREAM | _OOCLIB_EOFFLAG ) ) ||
         !( stream->status & ( _OOCLIB_FWRITE | _OOCLIB_FAPPEND | _OOCLIB_FRW ) ) )
    {
        /* Function called on illegal (e.g. input) stream. */
        *_OOCLIB_errno_func() = _OOCLIB_EBADF;
        stream->status |= _OOCLIB_ERRORFLAG;
        return EOF;
    }

    stream->status |= _OOCLIB_FWRITE | _OOCLIB_BYTESTREAM;
    /* oocc#203: an append stream's bytes go at the end */
    if ( _OOCLIB_appendpos_hook != NULL )
    {
        _OOCLIB_appendpos_hook( stream );
    }
    /* oocc: what's written is flushed at exit (_Exit.c) */
    _OOCLIB_closeall_hook = _OOCLIB_closeall;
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
