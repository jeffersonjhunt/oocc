/* fopen( const char *, const char * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>
#include <stdlib.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

#include <string.h>

#ifndef __STDC_NO_THREADS__
#include <threads.h>
extern mtx_t _OOCLIB_filelist_mtx;
#endif

extern struct _OOCLIB_file_t * _OOCLIB_filelist;

struct _OOCLIB_file_t * fopen( const char * _OOCLIB_restrict filename, const char * _OOCLIB_restrict mode )
{
    struct _OOCLIB_file_t * rc;
    unsigned int filemode = _OOCLIB_filemode( mode );

    if ( filemode == 0 )
    {
        /* mode invalid */
        return NULL;
    }

    if ( filename == NULL || filename[0] == '\0' )
    {
        /* filename invalid */
        return NULL;
    }

    /* See tmpfile(), which does much of the same. */

    if ( ( rc = _OOCLIB_init_file_t( NULL ) ) == NULL )
    {
        /* initializing FILE structure failed */
        return NULL;
    }

    /* oocc: fully buffered, as "when opened, a stream is fully buffered if
       and only if it can be determined not to refer to an interactive
       device" (C 7.21.3), and on oocc's systems it can: a name opened is
       always a file. OODOS's FS_OPEN opens only a file or a folder (its
       devices, the console and the serial ports among them, have calls of
       their own, and stdin, stdout and stderr are the console's, line-
       buffered, or stderr unbuffered: _OOCLIB_stdinit.c). The OO-2 under its
       ROM's monitor has no files, and run816's names are host paths, for a
       test's files (a host device named there is buffered as a file is).
       PDCLib's example platform, which couldn't tell, line-buffered every
       stream: under OODOS that made each line a file system write of its
       own, and each costs about as much whatever its size.
    */
    rc->status |= filemode | _IOFBF;

    /* _OOCLIB_realpath() gives us an absolute path to the file, which
       a later reopen() would need.
    */
    if ( ( rc->handle = _OOCLIB_open( filename, rc->status ) ) == _OOCLIB_NOHANDLE
            || ( rc->filename = _OOCLIB_realpath( filename ) ) == NULL )
    {
        /* OS open() or realpath() failed */
#ifndef __STDC_NO_THREADS__
        mtx_destroy( &rc->mtx );
#endif
        free( rc->buffer );
        free( rc );
        return NULL;
    }

    /* Adding to list of open files */
    _OOCLIB_LOCK( _OOCLIB_filelist_mtx );
    rc->next = _OOCLIB_filelist;
    _OOCLIB_filelist = rc;
    /* oocc: an open stream is closed at exit (_Exit.c) */
    _OOCLIB_closeall_hook = _OOCLIB_closeall;
    _OOCLIB_UNLOCK( _OOCLIB_filelist_mtx );
    return rc;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Some of the tests are not executed for regression tests, as the libc on
       my system is at once less forgiving (segfaults on mode NULL) and more
       forgiving (accepts undefined modes).
    */
    FILE * fh;
    remove( testfile );
    TESTCASE_NOREG( fopen( NULL, NULL ) == NULL );
    TESTCASE_NOREG( fopen( NULL, "w" ) == NULL );
    TESTCASE_NOREG( fopen( "", NULL ) == NULL );
    TESTCASE( fopen( "", "w" ) == NULL );
    TESTCASE( fopen( testfile, "" ) == NULL );
    TESTCASE_NOREG( fopen( testfile, "wq" ) == NULL ); /* Undefined mode */
    TESTCASE_NOREG( fopen( testfile, "wr" ) == NULL ); /* Undefined mode */
    TESTCASE( ( fh = fopen( testfile, "w" ) ) != NULL );
    TESTCASE( fclose( fh ) == 0 );
    TESTCASE( remove( testfile ) == 0 );
    return TEST_RESULTS;
}

#endif
