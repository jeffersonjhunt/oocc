/* fgetpos( FILE * , fpos_t * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

#ifndef __STDC_NO_THREADS__
#include <threads.h>
#endif

int fgetpos( struct _OOCLIB_file_t * _OOCLIB_restrict stream, struct _OOCLIB_fpos_t * _OOCLIB_restrict pos )
{
    long int rc;
    _OOCLIB_LOCK( stream->mtx );
    /* oocc: in long, as ftell(): int plus the unsigned size_t ungetidx is
       unsigned where both are 16 bits, 65533 for -3 */
    pos->offset = ( stream->pos.offset - ( ( ( long int )stream->bufend - ( long int )stream->bufidx ) + ( long int )stream->ungetidx ) );

    /* oocc#203: an append stream's position is the system's */
    if ( ( stream->status & _OOCLIB_FAPPEND ) && ( rc = _OOCLIB_appendpos( stream ) ) >= 0 )
    {
        pos->offset = rc;
    }

    pos->status = stream->pos.status;
    /* TODO: Add mbstate. */
    _OOCLIB_UNLOCK( stream->mtx );
    return 0;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

#include <string.h>

int main( void )
{
    FILE * fh;
    fpos_t pos1, pos2;
    TESTCASE( ( fh = tmpfile() ) != NULL );
    TESTCASE( fgetpos( fh, &pos1 ) == 0 );
    TESTCASE( fwrite( teststring, 1, strlen( teststring ), fh ) == strlen( teststring ) );
    TESTCASE( fgetpos( fh, &pos2 ) == 0 );
    TESTCASE( fsetpos( fh, &pos1 ) == 0 );
    TESTCASE( ftell( fh ) == 0 );
    TESTCASE( fsetpos( fh, &pos2 ) == 0 );
    TESTCASE( ( size_t )ftell( fh ) == strlen( teststring ) );
    TESTCASE( fclose( fh ) == 0 );
    return TEST_RESULTS;
}

#endif
