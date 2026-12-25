/* OS glue functions declaration <_OOCLIB_glue.h>

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#ifndef _OOCLIB_GLUE_H
#define _OOCLIB_GLUE_H _OOCLIB_GLUE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ooclib/_OOCLIB_internal.h"

/* -------------------------------------------------------------------------- */
/* OS "glue", part 2                                                          */
/* These are the functions you will have to touch, as they are where PDCLib   */
/* interfaces with the operating system.                                      */
/* They operate on data types partially defined by _OOCLIB_config.h.          */
/* -------------------------------------------------------------------------- */

/* stdlib.h */

/* A system call that terminates the calling process, returning a given status
   to the environment.
*/
_OOCLIB_LOCAL _OOCLIB_Noreturn void _OOCLIB_Exit( int status ) _OOCLIB_NORETURN;


/* stdio.h */

/* A system call that opens a file identified by name in a given mode. Return
   a file descriptor uniquely identifying that file.
   (The mode is the return value of the _OOCLIB_filemode() function.)
*/
_OOCLIB_LOCAL _OOCLIB_fd_t _OOCLIB_open( const char * const filename, unsigned int mode );

/* A system call that writes a stream's buffer.
   Returns 0 on success, EOF on write error.
   Sets stream error flags and errno appropriately on error.
*/
_OOCLIB_LOCAL int _OOCLIB_flushbuffer( struct _OOCLIB_file_t * stream );

/* oocc#203: an append stream about to be written with nothing buffered
   takes its position from the system, the file's end, where each write goes
   wherever the stream was: so ftell() and fgetpos() count from there, the
   buffered bytes and those written added as for any stream
*/
_OOCLIB_LOCAL void _OOCLIB_appendpos( struct _OOCLIB_file_t * stream );

/* oocc#203: _OOCLIB_appendpos, once fopen() or freopen() has opened an
   append stream (prepwrite calls it); NULL before, so a program that opens
   none doesn't link it
*/
_OOCLIB_LOCAL extern void ( * _OOCLIB_appendpos_hook )( struct _OOCLIB_file_t * stream );

/* A system call that fills a stream's buffer.
   Returns 0 on success, EOF on read error / EOF.
   Sets stream EOF / error flags and errno appropriately on error.
*/
_OOCLIB_LOCAL int _OOCLIB_fillbuffer( struct _OOCLIB_file_t * stream );

/* oocc#177: a request of total bytes at p that goes straight between the
   caller's memory and the file: on a file's stream (not the console's, 0 to
   2, whose streams are as they were), one at least as large as the buffer,
   or one whose bytes cross a bank (through the buffer, a C step and memcpy
   would wrap within the bank: spec/abi-65816.md 9.5)
*/
#define _OOCLIB_LARGEIO( stream, p, total ) ( ( stream )->handle > 2 && ( ( total ) >= ( stream )->bufsize || \
    ( ( unsigned long )( p ) & 0xFFFFUL ) + ( total ) > 0x10000UL ) )

/* oocc#177: fread()'s large request, after _OOCLIB_prepread(): ungetc()'s
   byte, what the buffer holds, then the rest straight from the file into
   dest. Returns the bytes read; sets the stream's EOF or error flag (and
   errno) if fewer.
*/
_OOCLIB_LOCAL _OOCLIB_size_t _OOCLIB_readlarge( struct _OOCLIB_file_t * stream, char * dest, _OOCLIB_size_t total );

/* oocc#177: fwrite()'s large request, after _OOCLIB_prepwrite() and the
   buffer written: straight from src to the file. Returns the bytes written;
   sets the stream's error flag (and errno) if fewer.
*/
_OOCLIB_LOCAL _OOCLIB_size_t _OOCLIB_writelarge( struct _OOCLIB_file_t * stream, const char * src, _OOCLIB_size_t total );

/* A system call that repositions within a file. Returns new offset on success,
   -1 / errno on error.
*/
#ifndef _OOCLIB_NO_LLONG
_OOCLIB_LOCAL _OOCLIB_int_least64_t _OOCLIB_seek( struct _OOCLIB_file_t * stream, _OOCLIB_int_least64_t offset, int whence );
#else
/* oocc: no 64-bit integers */
_OOCLIB_LOCAL _OOCLIB_int_least32_t _OOCLIB_seek( struct _OOCLIB_file_t * stream, _OOCLIB_int_least32_t offset, int whence );
#endif

/* A system call that closes a file identified by given file descriptor. Return
   zero on success, non-zero otherwise.
*/
_OOCLIB_LOCAL int _OOCLIB_close( _OOCLIB_fd_t fd );

/* A system call that changes the mode of a given stream to that passed as
   argument (the argument being the value returned by _OOCLIB_filemode()),
   *without* closing the stream. See comments in example implementation
   for details. Return zero if the requested mode change is not supported
   for this stream and freopen() should try to close and reopen the stream;
   return INT_MIN if the change is not supported and freopen() should close
   and NOT try to close / reopen (i.e., fail). Return any other value on
   success.
*/
_OOCLIB_LOCAL int _OOCLIB_changemode( struct _OOCLIB_file_t * stream, unsigned int mode );

/* A system call that returns a canonicalized absolute filename in
   dynamically allocated memory, or NULL if the file does not exist.
*/
_OOCLIB_LOCAL char * _OOCLIB_realpath( const char * path );

/* A system call that removes a file. Return zero on success, non-zero
   otherwise.
*/
_OOCLIB_LOCAL int _OOCLIB_remove( const char * pathname );

/* A system call that renames a file from given old name to given new name.
   Return zero on success, non-zero otherwise. In case of failure, the file
   must still be accessible by old name. Any handling of open files etc. is
   done by standard rename() already.
*/
_OOCLIB_LOCAL int _OOCLIB_rename( const char * oldpath, const char * newpath );

#ifdef __cplusplus
}
#endif

#endif
