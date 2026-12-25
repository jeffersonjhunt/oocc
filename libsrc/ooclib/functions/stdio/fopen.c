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

    /* oocc#203: an update stream's first operation may be a read or a write (C 7.21.5.3): the first sets the
       direction, as after an fseek(). filemode's FWRITE ("w+", "a+") and FREAD ("r+") were for the open alone */
    if ( rc->status & _OOCLIB_FRW )
    {
        rc->status &= ~( _OOCLIB_FREAD | _OOCLIB_FWRITE );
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
    /* oocc#203: an update stream's first operation either way; ftell on an append stream counts from the end */
    {
        char buf[ 8 ];
        TESTCASE( ( fh = fopen( testfile, "w+" ) ) != NULL );
        TESTCASE( fread( buf, 1, 4, fh ) == 0 && feof( fh ) && !ferror( fh ) );
        TESTCASE( fclose( fh ) == 0 );
        TESTCASE( ( fh = fopen( testfile, "w" ) ) != NULL );
        TESTCASE( fwrite( "abcdefgh", 1, 8, fh ) == 8 && fclose( fh ) == 0 );
        TESTCASE( ( fh = fopen( testfile, "r+" ) ) != NULL );
        TESTCASE( fwrite( "XY", 1, 2, fh ) == 2 && ftell( fh ) == 2 && !ferror( fh ) );
        TESTCASE( fseek( fh, 0, SEEK_SET ) == 0 && fread( buf, 1, 8, fh ) == 8 && memcmp( buf, "XYcdefgh", 8 ) == 0 );
        TESTCASE( fclose( fh ) == 0 );
        TESTCASE( ( fh = fopen( testfile, "a+" ) ) != NULL );
        TESTCASE( fread( buf, 1, 3, fh ) == 3 && memcmp( buf, "XYc", 3 ) == 0 );
        TESTCASE( fclose( fh ) == 0 );
        TESTCASE( ( fh = fopen( testfile, "a" ) ) != NULL );
        TESTCASE( fwrite( "ij", 1, 2, fh ) == 2 && ftell( fh ) == 10 );
        TESTCASE( fflush( fh ) == 0 && ftell( fh ) == 10 );
        TESTCASE( fputc( 'k', fh ) == 'k' && ftell( fh ) == 11 && fclose( fh ) == 0 );
        TESTCASE( ( fh = fopen( testfile, "a+" ) ) != NULL );
        TESTCASE( fseek( fh, 2, SEEK_SET ) == 0 && fgetc( fh ) == 'c' );
        TESTCASE( fseek( fh, 0, SEEK_CUR ) == 0 && fwrite( "l", 1, 1, fh ) == 1 && ftell( fh ) == 12 );
        TESTCASE( fclose( fh ) == 0 );
        /* output straight after input that met the end, no fseek (C 7.21.5.3) */
        TESTCASE( ( fh = fopen( testfile, "a+" ) ) != NULL );
        TESTCASE( fread( buf, 1, 8, fh ) == 8 && fread( buf, 1, 8, fh ) == 4 && feof( fh ) );
        TESTCASE( fwrite( "mn", 1, 2, fh ) == 2 && !ferror( fh ) && ftell( fh ) == 14 && fclose( fh ) == 0 );
        TESTCASE( ( fh = fopen( testfile, "r+" ) ) != NULL );
        TESTCASE( fseek( fh, 10, SEEK_SET ) == 0 && fread( buf, 1, 8, fh ) == 4 && feof( fh ) );
        TESTCASE( fputc( 'o', fh ) == 'o' && !ferror( fh ) && ftell( fh ) == 15 );
        TESTCASE( fseek( fh, 12, SEEK_SET ) == 0 && fread( buf, 1, 8, fh ) == 3 && memcmp( buf, "mno", 3 ) == 0 );
        /* not with an ungetc() byte pending: still refused */
        TESTCASE( feof( fh ) && ungetc( 'x', fh ) == 'x' );
        TESTCASE_NOREG( fputc( 'p', fh ) == EOF && ferror( fh ) );
        TESTCASE( fclose( fh ) == 0 );
        TESTCASE( remove( testfile ) == 0 );
    }
    return TEST_RESULTS;
}

#endif
