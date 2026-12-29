/* fgetc( FILE * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

#ifndef __STDC_NO_THREADS__
#include <threads.h>
#endif

int fgetc( struct _OOCLIB_file_t * stream )
{
    int rc = EOF;

    /* oocc: the byte waiting in the buffer, without the calls (_OOCLIB_FASTREAD: ld65 spent a quarter of its time
       here, plans/oocc-on-oo2.md, question 4) */
#ifndef __STDC_NO_THREADS__
    /* oocc (oocc#254, R258-2): not once a second thread has existed: the read is the stream's, under its lock */
    if ( !__thrd_live && _OOCLIB_FASTREAD( stream ) )
#else
    if ( _OOCLIB_FASTREAD( stream ) )
#endif
    {
        return ( unsigned char )stream->buffer[ stream->bufidx++ ];
    }

    _OOCLIB_LOCK( stream->mtx );

    if ( _OOCLIB_prepread( stream ) != EOF )
    {
        if ( _OOCLIB_CHECKBUFFER( stream ) != EOF )
        {
            rc = _OOCLIB_GETC( stream );
        }
    }

    _OOCLIB_UNLOCK( stream->mtx );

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
