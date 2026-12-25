/* _OOCLIB_appendpos( struct _OOCLIB_file_t * )

   oocc#203, the native 65816 platform (libsrc/): an append stream's
   position for ftell() and fgetpos(), asked of the system. Each write on an
   append stream goes at the file's end, wherever the stream was (OODOS's
   FSO_APPEND moves the handle there before it; the host's O_APPEND under
   run816), so the stream's own count can't say where its bytes went.
   Linked only by ftell() and fgetpos().
   Written for oocc; part of OOCLib, oocc (zlib licence, LICENSE). */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"
#include "oocc_sys.h"

long _OOCLIB_appendpos( struct _OOCLIB_file_t * stream )
{
    long rc;

    if ( ( stream->status & _OOCLIB_FWRITE ) && stream->bufidx != 0 )
    {
        /* Bytes buffered to write go at the end, wherever the handle is (an
           fseek() before them may have left it short of the end). Moving
           the handle there changes nothing: the next write goes there, and
           a read needs an fseek() first */
        rc = _oocc_seek( stream->handle, 0, SEEK_END );
        return rc < 0 ? -1 : rc + ( long )stream->bufidx;
    }

    /* Where the handle is: after a write the file's end; after a read or
       an fseek() where those left it, less what is read ahead */
    rc = _oocc_seek( stream->handle, 0, SEEK_CUR );

    if ( rc < 0 )
    {
        return -1;
    }

    return rc - ( ( ( long )stream->bufend - ( long )stream->bufidx ) + ( long )stream->ungetidx );
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Tested by fopen()'s driver and test/oodos/streams.c */
    return TEST_RESULTS;
}

#endif
