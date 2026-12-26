/* _OOCLIB_prepwrite( struct _OOCLIB_file_t * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

int _OOCLIB_prepwrite( struct _OOCLIB_file_t * stream )
{
    unsigned int read;

    /* oocc#203: output may follow input without an fseek() when the input
       met the end of the file (C 7.21.5.3): FREAD and the end-of-file flag
       both set, with nothing left unread and no ungetc() byte. Either alone
       is refused, as before. (Only an update stream passes with FREAD: a
       read-only one has none of FWRITE, FAPPEND and FRW.) */
    read = stream->status & ( _OOCLIB_FREAD | _OOCLIB_EOFFLAG );

    if ( ( stream->bufidx < stream->bufend ) || ( stream->ungetidx > 0 ) ||
         ( read == _OOCLIB_FREAD ) || ( read == _OOCLIB_EOFFLAG ) ||
         ( stream->status & ( _OOCLIB_ERRORFLAG | _OOCLIB_WIDESTREAM ) ) ||
         !( stream->status & ( _OOCLIB_FWRITE | _OOCLIB_FAPPEND | _OOCLIB_FRW ) ) )
    {
        /* Function called on illegal (e.g. input) stream. */
        *_OOCLIB_errno_func() = _OOCLIB_EBADF;
        stream->status |= _OOCLIB_ERRORFLAG;
        return EOF;
    }

    if ( read != 0 )
    {
        stream->status &= ~( _OOCLIB_FREAD | _OOCLIB_EOFFLAG );
        stream->bufidx = 0;
        stream->bufend = 0;
    }

    stream->status |= _OOCLIB_FWRITE | _OOCLIB_BYTESTREAM;

    /* oocc#225: the writers store a byte, then flush once the buffer is full,
       so they need room for one on entry. A flush that failed left the buffer
       full (what wasn't written is kept), and after clearerr() the next byte
       went past its end: such a buffer is flushed first, and a write it
       can't make room for fails.
    */
    if ( stream->bufidx >= stream->bufsize && _OOCLIB_flushbuffer( stream ) == EOF )
    {
        return EOF;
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
