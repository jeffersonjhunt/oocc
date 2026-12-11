/* _OOCLIB_init_file_t( _OOCLIB_file_t * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#ifndef REGTEST

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef __STDC_NO_THREADS__
#include <threads.h>
#endif

struct _OOCLIB_file_t * _OOCLIB_init_file_t( struct _OOCLIB_file_t * stream )
{
    struct _OOCLIB_file_t * rc = stream;

    if ( rc == NULL )
    {
        if ( ( rc = (struct _OOCLIB_file_t *)malloc( sizeof( struct _OOCLIB_file_t ) ) ) == NULL )
        {
            /* No memory */
            return NULL;
        }
    }

    /* oocc: a file's buffer is _OOCLIB_FILEBUFSIZ, or BUFSIZ if that much
       can't be had (_OOCLIB_config.h)
    */
    rc->bufsize = _OOCLIB_FILEBUFSIZ;

    if ( ( rc->buffer = (char *)malloc( _OOCLIB_FILEBUFSIZ ) ) == NULL )
    {
        rc->bufsize = BUFSIZ;

        if ( ( rc->buffer = (char *)malloc( BUFSIZ ) ) == NULL )
        {
            /* No memory. oocc: a stream freopen() gave is its to free */
            if ( stream == NULL )
            {
                free( rc );
            }

            return NULL;
        }
    }

    rc->bufidx = 0;
    rc->bufend = 0;
    rc->pos.offset = 0;
    rc->pos.status = 0;
    rc->ungetidx = 0;
    rc->status = _OOCLIB_FREEBUFFER;

#ifndef __STDC_NO_THREADS__

    if ( stream == NULL )
    {
        /* If called by freopen() (stream not NULL), mutex is already
           initialized.
        */
        if ( mtx_init( &rc->mtx, mtx_plain | mtx_recursive ) != thrd_success )
        {
            /* could not initialize stream mutex */
            free( rc->buffer );
            free( rc );
            return NULL;
        }
    }

#endif

    /* TODO: Setting mbstate */

    return rc;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
#ifndef REGTEST
    TESTCASE( NO_TESTDRIVER );
#endif
    return TEST_RESULTS;
}

#endif
