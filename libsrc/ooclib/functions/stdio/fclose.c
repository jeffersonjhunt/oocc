/* fclose( FILE * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>
#include <stdlib.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

#ifndef __STDC_NO_THREADS__
#include <threads.h>
extern mtx_t _OOCLIB_filelist_mtx;
#endif

extern struct _OOCLIB_file_t * _OOCLIB_filelist;

int fclose( struct _OOCLIB_file_t * stream )
{
    /* oocc#225: the stream is closed whether or not its flush or its close
       fails (C 7.21.5.1), and either failing is EOF, errno the first's
    */
    int rc = 0;
    int err = 0;

    _OOCLIB_LOCK( _OOCLIB_filelist_mtx );
    _OOCLIB_LOCK( stream->mtx );

    /* Flush buffer */
    if ( stream->status & _OOCLIB_FWRITE )
    {
        if ( _OOCLIB_flushbuffer( stream ) == EOF )
        {
            /* Flush failed, errno already set */
            rc = EOF;
            err = *_OOCLIB_errno_func();
        }
    }

    /* Close handle */
    if ( _OOCLIB_close( stream->handle ) != 0 && rc == 0 )
    {
        rc = EOF;
        err = *_OOCLIB_errno_func();
    }

    /* Remove stream from list */
    if ( _OOCLIB_getstream( stream ) )
    {
        _OOCLIB_UNLOCK( stream->mtx );
        _OOCLIB_UNLOCK( _OOCLIB_filelist_mtx );
        return EOF;
    }

    /* Delete tmpfile() */
    if ( stream->status & _OOCLIB_DELONCLOSE )
    {
        _OOCLIB_remove( stream->filename );
    }

    /* Free buffer */
    if ( stream->status & _OOCLIB_FREEBUFFER )
    {
        free( stream->buffer );
    }

    /* Free filename (standard streams do not have one, but free( NULL )
       is a valid no-op)
    */
    free( stream->filename );

    _OOCLIB_UNLOCK( stream->mtx );

#ifndef __STDC_NO_THREADS__
    mtx_destroy( &stream->mtx );
#endif

    /* Free stream */
    if ( stream != stdin && stream != stdout && stream != stderr )
    {
        free( stream );
    }

    _OOCLIB_UNLOCK( _OOCLIB_filelist_mtx );

    if ( rc != 0 )
    {
        *_OOCLIB_errno_func() = err;
    }

    return rc;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
#ifndef REGTEST
    struct _OOCLIB_file_t * file1;
    struct _OOCLIB_file_t * file2;
    remove( testfile1 );
    remove( testfile2 );
    TESTCASE( _OOCLIB_filelist == stdin );
    TESTCASE( ( file1 = fopen( testfile1, "w" ) ) != NULL );
    TESTCASE( _OOCLIB_filelist == file1 );
    TESTCASE( ( file2 = fopen( testfile2, "w" ) ) != NULL );
    TESTCASE( _OOCLIB_filelist == file2 );
    TESTCASE( fclose( file2 ) == 0 );
    TESTCASE( _OOCLIB_filelist == file1 );
    TESTCASE( ( file2 = fopen( testfile2, "w" ) ) != NULL );
    TESTCASE( _OOCLIB_filelist == file2 );
    TESTCASE( fclose( file1 ) == 0 );
    TESTCASE( _OOCLIB_filelist == file2 );
    TESTCASE( fclose( file2 ) == 0 );
    TESTCASE( _OOCLIB_filelist == stdin );
    TESTCASE( remove( testfile1 ) == 0 );
    TESTCASE( remove( testfile2 ) == 0 );
#else
    puts( " NOTEST fclose() test driver is PDCLib-specific." );
#endif
    return TEST_RESULTS;
}

#endif
