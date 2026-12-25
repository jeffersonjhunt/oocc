/* _OOCLIB_appendpos( struct _OOCLIB_file_t * )

   oocc#203, the native 65816 platform (libsrc/): an append stream's
   position, taken from the system's end of the file before a run of writes.
   Linked only with fopen() or freopen() (by the hook they set for an append
   mode), so a program that only writes the standard streams has none of it.
   Written for oocc; part of OOCLib, oocc (zlib licence, LICENSE). */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"
#include "oocc_sys.h"

void _OOCLIB_appendpos( struct _OOCLIB_file_t * stream )
{
    long rc;

    if ( ( stream->status & _OOCLIB_FAPPEND ) && stream->bufidx == 0 )
    {
        /* The system puts each write at the end (OODOS's FSO_APPEND moves the
           handle there before it), so the end is where these bytes go */
        rc = _oocc_seek( stream->handle, 0, SEEK_END );

        if ( rc >= 0 )
        {
            stream->pos.offset = rc;
        }
    }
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
