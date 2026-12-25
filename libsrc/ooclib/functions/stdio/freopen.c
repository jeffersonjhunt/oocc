/* freopen( const char *, const char *, FILE * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

#ifndef __STDC_NO_THREADS__
#include <threads.h>
extern mtx_t _OOCLIB_filelist_mtx;
#endif

extern struct _OOCLIB_file_t * _OOCLIB_filelist;

struct _OOCLIB_file_t * freopen( const char * _OOCLIB_restrict filename, const char * _OOCLIB_restrict mode, struct _OOCLIB_file_t * _OOCLIB_restrict stream )
{
    unsigned int filemode = _OOCLIB_filemode( mode );

    if ( stream == NULL )
    {
        errno = EBADF;
        return NULL;
    }

    _OOCLIB_LOCK( _OOCLIB_filelist_mtx );

    if ( _OOCLIB_isstream( stream, NULL ) )
    {
        /* May lock only after established that stream is valid */
        _OOCLIB_LOCK( stream->mtx );

        /* Flush buffer */
        if ( stream->status & _OOCLIB_FWRITE )
        {
            _OOCLIB_flushbuffer( stream );
        }

        if ( filename == NULL )
        {
            /* Attempt to change mode without closing stream */
            switch ( _OOCLIB_changemode( stream, filemode ) )
            {
                case INT_MIN:
                    /* fail completely */
                    _OOCLIB_UNLOCK( stream->mtx );
                    _OOCLIB_UNLOCK( _OOCLIB_filelist_mtx );
                    return NULL;

                case 0:
                    /* fail; try close / reopen */
                    filename = stream->filename;
                    /* Setting to NULL to make the free() below a non-op. */
                    stream->filename = NULL;
                    break;

                default:
                    /* success */
                    _OOCLIB_UNLOCK( stream->mtx );
                    _OOCLIB_UNLOCK( _OOCLIB_filelist_mtx );
                    return stream;
            }
        }

        /* Close handle */
        _OOCLIB_close( stream->handle );

        /* Remove stream from list */
        _OOCLIB_getstream( stream );

        /* Delete tmpfile() */
        if ( stream->status & _OOCLIB_DELONCLOSE )
        {
            /* Have to switch here; stream->filename may have moved to
               filename after failed in-place mode change above.
            */
            _OOCLIB_remove( ( stream->filename == NULL ) ? filename : stream->filename );
            stream->status &= ~_OOCLIB_DELONCLOSE;
        }

        /* Free buffer */
        if ( stream->status & _OOCLIB_FREEBUFFER )
        {
            free( stream->buffer );
        }

        if ( filename == NULL )
        {
            /* Input was filename NULL, stream->filename NULL.
               No filename means there is nothing to reopen. In-place
               mode change was already attempted (and failed) above.
            */
            return NULL;
        }
        else
        {
            /* We have a filename, either from input or (if filename
               was NULL) from stream. We will attempt the re-open with
               that, and will retrieve _OOCLIB_realpath() from that.
               So stream->filename is no longer needed.
            */
            free( stream->filename );
        }
    }
    else
    {
        /* Not a valid stream. As _OOCLIB_init_file_t() cannot tell the
           difference, only knows that it has been called by freopen()
           (by the non-NULL parameter), we need to initialize the mutex
           here (so that either way, _OOCLIB_init_file_t() gets a pre-
           initialized mutex).
        */
#ifndef __STDC_NO_THREADS__
        if ( mtx_init( &stream->mtx, mtx_plain | mtx_recursive ) != thrd_success )
        {
            /* Could not initialize stream mutex */
            _OOCLIB_UNLOCK( _OOCLIB_filelist_mtx );
            return NULL;
        }

#endif

        /* Locking the mutex, so we come out of the if-else with a locked
           mutex either way.
        */
        _OOCLIB_LOCK( stream->mtx );
    }

    /* Stream is closed, or never was open (even though its mutex exists
       and is locked) at this point.
       Now we check if we have the whereabouts to open it.
    */

    if ( filemode == 0 )
    {
        /* Mode invalid */
        _OOCLIB_UNLOCK( stream->mtx );
#ifndef __STDC_NO_THREADS__
        mtx_destroy( &stream->mtx );
#endif
        free( stream->filename );
        free( stream );
        _OOCLIB_UNLOCK( _OOCLIB_filelist_mtx );
        return NULL;
    }

    if ( filename == NULL || filename[0] == '\0' )
    {
        /* No filename available (standard stream?) */
        _OOCLIB_UNLOCK( stream->mtx );
#ifndef __STDC_NO_THREADS__
        mtx_destroy( &stream->mtx );
#endif
        free( stream->filename );
        free( stream );
        _OOCLIB_UNLOCK( _OOCLIB_filelist_mtx );
        return NULL;
    }

    /* (Re-)initializing the structure. */
    if ( _OOCLIB_init_file_t( stream ) == NULL )
    {
        /* Re-init failed. */
        _OOCLIB_UNLOCK( stream->mtx );
#ifndef __STDC_NO_THREADS__
        mtx_destroy( &stream->mtx );
#endif
        free( stream->filename );
        free( stream );
        _OOCLIB_UNLOCK( _OOCLIB_filelist_mtx );
        return NULL;
    }

    /* Resetting buffer mode and filemode. oocc: fully buffered, as a name
       opened is always a file (fopen.c)
    */
    stream->status |= filemode | _IOFBF;

    /* Attempt open */
    if ( ( stream->handle = _OOCLIB_open( filename, stream->status ) ) == _OOCLIB_NOHANDLE )
    {
        /* OS open() failed */
        _OOCLIB_UNLOCK( stream->mtx );
#ifndef __STDC_NO_THREADS__
        mtx_destroy( &stream->mtx );
#endif
        free( stream->filename );
        free( stream->buffer );
        free( stream );
        _OOCLIB_UNLOCK( _OOCLIB_filelist_mtx );
        return NULL;
    }

    /* oocc#203: an update stream's first operation may be a read or a write (C 7.21.5.3): the first sets the
       direction, as after an fseek(). filemode's FWRITE ("w+", "a+") and FREAD ("r+") were for the open alone */
    if ( stream->status & _OOCLIB_FRW )
    {
        stream->status &= ~( _OOCLIB_FREAD | _OOCLIB_FWRITE );
    }

    /* oocc#203: an append stream's position comes from the file's end */
    if ( stream->status & _OOCLIB_FAPPEND )
    {
        _OOCLIB_appendpos_hook = _OOCLIB_appendpos;
    }

    /* Getting absolute filename */
    stream->filename = _OOCLIB_realpath( filename );

    /* Adding to list of open files */
    stream->next = _OOCLIB_filelist;
    _OOCLIB_filelist = stream;

    /* oocc: an open stream is closed at exit (_Exit.c) */
    _OOCLIB_closeall_hook = _OOCLIB_closeall;

    _OOCLIB_UNLOCK( stream->mtx );
    _OOCLIB_UNLOCK( _OOCLIB_filelist_mtx );

    return stream;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    FILE * fin;
    FILE * fout;
    TESTCASE( ( fin = fopen( testfile1, "wb+" ) ) != NULL );
    TESTCASE( fputc( 'x', fin ) == 'x' );
    TESTCASE( fclose( fin ) == 0 );
    TESTCASE( ( fin = freopen( testfile1, "rb", stdin ) ) != NULL );
    TESTCASE( getchar() == 'x' );

    TESTCASE( ( fout = freopen( testfile2, "wb+", stdout ) ) != NULL );
    TESTCASE( putchar( 'x' ) == 'x' );
    rewind( fout );
    TESTCASE( fgetc( fout ) == 'x' );

    TESTCASE( fclose( fin ) == 0 );
    TESTCASE( fclose( fout ) == 0 );
    TESTCASE( remove( testfile1 ) == 0 );
    TESTCASE( remove( testfile2 ) == 0 );

    return TEST_RESULTS;
}

#endif
