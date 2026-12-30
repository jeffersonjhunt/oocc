/* PDCLib internal logic <_OOCLIB_internal.h>

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#ifndef _OOCLIB_INTERNAL_H
#define _OOCLIB_INTERNAL_H _OOCLIB_INTERNAL_H

#ifdef __cplusplus
extern "C" {
#endif

/* -------------------------------------------------------------------------- */
/* You should not have to edit anything in this file; if you DO have to, it   */
/* would be considered a bug / missing feature: notify the author(s).         */
/* -------------------------------------------------------------------------- */

#include "ooclib/_OOCLIB_config.h"

/* -------------------------------------------------------------------------- */
/* Standard Version                                                           */
/* -------------------------------------------------------------------------- */

/* Many a compiler gets this wrong, so you might have to hardcode it instead. */

/* oocc: cc65 defines neither (it isn't a conforming compiler: no long long, no
   floating point); oocc's native library is hosted.
*/
#ifndef __OOCC__
#if __STDC__ != 1
#error Compiler does not define _ _STDC_ _ to 1 (not standard-compliant)!
#endif

#ifndef __STDC_HOSTED__
#error Compiler does not define _ _STDC_HOSTED_ _ (not standard-compliant)!
#elif __STDC_HOSTED__ != 0 && __STDC_HOSTED__ != 1
#error Compiler does not define _ _STDC_HOSTED_ _ to 0 or 1 (not standard-compliant)!
#endif
#endif

/* null pointer constant -- ((void *)0) in C, 0 in C++98, nullptr since C++11 */
#ifdef __cplusplus
#if __cplusplus >= 201103L
#define _OOCLIB_NULL nullptr
#else
#define _OOCLIB_NULL 0
#endif
#else
#define _OOCLIB_NULL ((void *)0)
#endif

/* restrict / inline enabled for C99 onward only */
#if defined( __cplusplus ) || ! defined( __STDC_VERSION ) ||  __STDC_VERSION__ < 199901L
#define _OOCLIB_restrict
#define _OOCLIB_inline
#else
#define _OOCLIB_restrict restrict
#define _OOCLIB_inline inline
#endif

/* noreturn enabled for C11 onward only */
#if defined( __cplusplus ) && __cplusplus >= 201103L
#define _OOCLIB_Noreturn [[noreturn]]
#else
#if defined( __STDC_VERSION__ ) >= 201112L
#define _OOCLIB_Noreturn _Noreturn
#else
#define _OOCLIB_Noreturn
#endif
#endif

/* -------------------------------------------------------------------------- */
/* Helper macros:                                                             */
/*                                                                            */
/* (defined in _OOCLIB_config.h)                                              */
/* _OOCLIB_cc( x, y ) concatenates two preprocessor tokens without extending. */
/* _OOCLIB_concat( x, y ) concatenates two preprocessor tokens with extending */
/*                                                                            */
/* (defined below)                                                            */
/* _OOCLIB_static_assert( e, m ) does a compile-time assertion of expression  */
/*                               e, with m as the failure message.            */
/* _OOCLIB_symbol2string( x ) turn symbol into string literal (by adding ""). */
/* _OOCLIB_value2string( x ) expands a preprocessor token and turns it into a */
/*                           string literal (by adding "").                   */
/* _OOCLIB_TYPE_SIGNED( type ) resolves to true if type is signed.            */
/* _OOCLIB_LOCK( mtx ) lock a mutex if library has threads support.           */
/* _OOCLIB_UNLOCK( mtx ) unlock a mutex if library has threads support.       */
/* _OOCLIB_CONSTRAINT_VIOLATION( e ) expand errno number e to parameter list  */
/*                                   fit for Annex K constraint violation     */
/*                                   handler.                                 */
/* _OOCLIB_Generic( f, fp ) expand to _OOCLIB_f, _OOCLIB_ff, _OOCLIB_fl       */
/*                          depending on fp being sizeof double, float, or    */
/*                          long double.                                      */
/* -------------------------------------------------------------------------- */

#define _OOCLIB_static_assert( e, m ) enum { _OOCLIB_concat( _OOCLIB_assert_, __LINE__ ) = 1 / ( !!(e) ) }

#define _OOCLIB_TYPE_SIGNED( type ) (((type) -1) < 0)

#define _OOCLIB_symbol2string( x ) #x
#define _OOCLIB_value2string( x ) _OOCLIB_symbol2string( x )

/* oocc (oocc#254): C11's mtx_t, cnd_t, once_flag and tss_t (<threads.h>, OODOS
   only), defined in every target, since every FILE holds an mtx_t:
   - mtx_t, 8 bytes: the lock's byte (bit 0 held, bit 1 a thread may wait:
     OODOS's struct th_lock), a spare byte, the owner's thread ID and depth (a
     recursive one's), and its type (mtx_plain, mtx_timed, mtx_recursive);
   - cnd_t, 6 bytes: a sequence word, an internal lock's byte, a byte of
     waiters, and a spare word;
   - once_flag, 1 byte: bit 7 claimed, bit 0 done;
   - tss_t: a key, 0 to 15.
*/
typedef struct
{
    unsigned char state;
    unsigned char spare;
    unsigned int owner;
    unsigned int depth;
    unsigned int type;
} _OOCLIB_mtx_t;
typedef struct
{
    unsigned int seq;
    unsigned char lock;
    unsigned char waiters;
    unsigned int spare;
} _OOCLIB_cnd_t;
typedef struct
{
    unsigned char state;
} _OOCLIB_once_flag;
typedef unsigned int _OOCLIB_tss_t;
#define _OOCLIB_MTX_PLAIN_INIT { 0, 0, 0, 0, 0 }
#define _OOCLIB_MTX_RECURSIVE_INIT { 0, 0, 0, 0, 1 }
#define _OOCLIB_ONCE_FLAG_INIT { 0 }

#ifndef __STDC_NO_THREADS__
/* oocc (oocc#254, oocc#264): a lock point tests __thrd_live (crt0's: a
   second thread has existed) in line, and only then calls __thrd_take or
   __thrd_drop (libsrc/oodos/thhook.s), which go on through __thrd_lock or
   __thrd_unlock. Those point at a function that does nothing until the first
   thrd_create points them at mtx_lock and mtx_unlock and sets __thrd_live
   (before its TH_START; never put back). So only thrd_create links the locks'
   code: a program that starts no thread links none of it, and pays a load and
   a branch at each lock point, not a call (getc and fgetc choose by
   __thrd_live too). No library code that holds one of these locks calls back
   into the program, so no thread can be started between a lock point and its
   unlock.
*/
extern unsigned char __thrd_live;
extern int ( * __thrd_lock )( _OOCLIB_mtx_t * mtx );
extern int ( * __thrd_unlock )( _OOCLIB_mtx_t * mtx );
void __thrd_take( _OOCLIB_mtx_t * mtx );
void __thrd_drop( _OOCLIB_mtx_t * mtx );
#define _OOCLIB_LOCK( mtx ) do { if ( __thrd_live ) { __thrd_take( &(mtx) ); } } while ( 0 )
#define _OOCLIB_UNLOCK( mtx ) do { if ( __thrd_live ) { __thrd_drop( &(mtx) ); } } while ( 0 )
#else
#define _OOCLIB_LOCK( mtx )
#define _OOCLIB_UNLOCK( mtx )
#endif

#define _OOCLIB_CONSTRAINT_VIOLATION( e ) _OOCLIB_lc_messages->errno_texts[e], NULL, e

#define _OOCLIB_GETC( fh ) ( ( fh->ungetidx == 0 ) ? ( unsigned char )fh->buffer[ fh->bufidx++ ] : ( unsigned char )fh->ungetbuf[ --fh->ungetidx ] )

#define _OOCLIB_CHECKBUFFER( fh ) ( ( ( fh->bufidx == fh->bufend ) && ( fh->ungetidx == 0 ) ) ? _OOCLIB_fillbuffer( fh ) : 0 )

/* oocc: a byte can be read straight from fh's buffer, as fgetc() would read it, when fh is already a byte stream
   being read (_OOCLIB_prepread() has passed it: it would change nothing), with no error, end of file, write or
   ungetc()'s byte pending, and a byte waiting in its buffer. _OOCLIB_FASTGETC( fh ) is fgetc( fh ) by that way when
   it can be, else by the call. */
#define _OOCLIB_FASTREAD( fh ) ( ( ( ( fh )->status & ( _OOCLIB_FREAD | _OOCLIB_BYTESTREAM | _OOCLIB_FWRITE | _OOCLIB_ERRORFLAG | _OOCLIB_WIDESTREAM | _OOCLIB_EOFFLAG ) ) == ( _OOCLIB_FREAD | _OOCLIB_BYTESTREAM ) ) && ( ( fh )->ungetidx == 0 ) && ( ( fh )->bufidx < ( fh )->bufend ) )
#define _OOCLIB_FASTGETC( fh ) ( _OOCLIB_FASTREAD( fh ) ? ( int )( unsigned char )( fh )->buffer[ ( fh )->bufidx++ ] : fgetc( fh ) )

#define _OOCLIB_GENERIC( func, x ) ( ( sizeof( x ) == sizeof( double ) ) ? _OOCLIB_ ## func ## d( x ) : \
                                     ( sizeof( x ) == sizeof( float ) ) ? _OOCLIB_ ## func ## f( x ) : \
                                     ( _OOCLIB_ ## func ## l( x ) ) )

/* -------------------------------------------------------------------------- */
/* Preparing the length modifiers used in <inttypes.h>.                       */
/* -------------------------------------------------------------------------- */

/* We use the _MAX value as a proxy for the actual type here. That is crude
   but the best we can do, cross-platform wise.
   Identifying which type the leastN_t / fastN_t / intmax_t / intptr_t are
   and providing the appropriate printf()/scanf() length modifier.
*/

#if _OOCLIB_INT_FAST8_MAX == _OOCLIB_SCHAR_MAX
#define _OOCLIB_INT_FAST8_PREFIX hh
#elif _OOCLIB_INT_FAST8_MAX == _OOCLIB_SHRT_MAX
#define _OOCLIB_INT_FAST8_PREFIX h
#elif _OOCLIB_INT_FAST8_MAX == _OOCLIB_INT_MAX
#define _OOCLIB_INT_FAST8_PREFIX
#elif _OOCLIB_INT_FAST8_MAX == _OOCLIB_LONG_MAX
#define _OOCLIB_INT_FAST8_PREFIX l
#elif _OOCLIB_INT_FAST8_MAX == _OOCLIB_LLONG_MAX
#define _OOCLIB_INT_FAST8_PREFIX ll
#else
#error No matching native type for int_fast8_t. Please check your setup.
#endif

#if _OOCLIB_INT_FAST16_MAX == _OOCLIB_SCHAR_MAX
#define _OOCLIB_INT_FAST16_PREFIX hh
#elif _OOCLIB_INT_FAST16_MAX == _OOCLIB_SHRT_MAX
#define _OOCLIB_INT_FAST16_PREFIX h
#elif _OOCLIB_INT_FAST16_MAX == _OOCLIB_INT_MAX
#define _OOCLIB_INT_FAST16_PREFIX
#elif _OOCLIB_INT_FAST16_MAX == _OOCLIB_LONG_MAX
#define _OOCLIB_INT_FAST16_PREFIX l
#elif _OOCLIB_INT_FAST16_MAX == _OOCLIB_LLONG_MAX
#define _OOCLIB_INT_FAST16_PREFIX ll
#else
#error No matching native type for int_fast16_t. Please check your setup.
#endif

#if _OOCLIB_INT_FAST32_MAX == _OOCLIB_SCHAR_MAX
#define _OOCLIB_INT_FAST32_PREFIX hh
#elif _OOCLIB_INT_FAST32_MAX == _OOCLIB_SHRT_MAX
#define _OOCLIB_INT_FAST32_PREFIX h
#elif _OOCLIB_INT_FAST32_MAX == _OOCLIB_INT_MAX
#define _OOCLIB_INT_FAST32_PREFIX
#elif _OOCLIB_INT_FAST32_MAX == _OOCLIB_LONG_MAX
#define _OOCLIB_INT_FAST32_PREFIX l
#elif _OOCLIB_INT_FAST32_MAX == _OOCLIB_LLONG_MAX
#define _OOCLIB_INT_FAST32_PREFIX ll
#else
#error No matching native type for int_fast32_t. Please check your setup.
#endif

#if _OOCLIB_INT_FAST64_MAX == _OOCLIB_SCHAR_MAX
#define _OOCLIB_INT_FAST64_PREFIX hh
#elif _OOCLIB_INT_FAST64_MAX == _OOCLIB_SHRT_MAX
#define _OOCLIB_INT_FAST64_PREFIX h
#elif _OOCLIB_INT_FAST64_MAX == _OOCLIB_INT_MAX
#define _OOCLIB_INT_FAST64_PREFIX
#elif _OOCLIB_INT_FAST64_MAX == _OOCLIB_LONG_MAX
#define _OOCLIB_INT_FAST64_PREFIX l
#elif _OOCLIB_INT_FAST64_MAX == _OOCLIB_LLONG_MAX
#define _OOCLIB_INT_FAST64_PREFIX ll
#else
#error No matching native type for int_fast64_t. Please check your setup.
#endif

/* Many of the combinations below can very likely be ruled out logically.
   All combinations are still listed for simplicity's sake (and to not fall
   into the trap of false assumptions).
*/

#if _OOCLIB_INT_LEAST8_MAX == _OOCLIB_SCHAR_MAX
#define _OOCLIB_INT_LEAST8_PREFIX hh
#elif _OOCLIB_INT_LEAST8_MAX == _OOCLIB_SHRT_MAX
#define _OOCLIB_INT_LEAST8_PREFIX h
#elif _OOCLIB_INT_LEAST8_MAX == _OOCLIB_INT_MAX
#define _OOCLIB_INT_LEAST8_PREFIX
#elif _OOCLIB_INT_LEAST8_MAX == _OOCLIB_LONG_MAX
#define _OOCLIB_INT_LEAST8_PREFIX l
#elif _OOCLIB_INT_LEAST8_MAX == _OOCLIB_LLONG_MAX
#define _OOCLIB_INT_LEAST8_PREFIX ll
#else
#error No matching native type for int_least8_t. Please check your setup.
#endif

#if _OOCLIB_INT_LEAST16_MAX == _OOCLIB_SCHAR_MAX
#define _OOCLIB_INT_LEAST16_PREFIX hh
#elif _OOCLIB_INT_LEAST16_MAX == _OOCLIB_SHRT_MAX
#define _OOCLIB_INT_LEAST16_PREFIX h
#elif _OOCLIB_INT_LEAST16_MAX == _OOCLIB_INT_MAX
#define _OOCLIB_INT_LEAST16_PREFIX
#elif _OOCLIB_INT_LEAST16_MAX == _OOCLIB_LONG_MAX
#define _OOCLIB_INT_LEAST16_PREFIX l
#elif _OOCLIB_INT_LEAST16_MAX == _OOCLIB_LLONG_MAX
#define _OOCLIB_INT_LEAST16_PREFIX ll
#else
#error No matching native type for int_least16_t. Please check your setup.
#endif

#if _OOCLIB_INT_LEAST32_MAX == _OOCLIB_SCHAR_MAX
#define _OOCLIB_INT_LEAST32_PREFIX hh
#elif _OOCLIB_INT_LEAST32_MAX == _OOCLIB_SHRT_MAX
#define _OOCLIB_INT_LEAST32_PREFIX h
#elif _OOCLIB_INT_LEAST32_MAX == _OOCLIB_INT_MAX
#define _OOCLIB_INT_LEAST32_PREFIX
#elif _OOCLIB_INT_LEAST32_MAX == _OOCLIB_LONG_MAX
#define _OOCLIB_INT_LEAST32_PREFIX l
#elif _OOCLIB_INT_LEAST32_MAX == _OOCLIB_LLONG_MAX
#define _OOCLIB_INT_LEAST32_PREFIX ll
#else
#error No matching native type for int_least32_t. Please check your setup.
#endif

#if _OOCLIB_INT_LEAST64_MAX == _OOCLIB_SCHAR_MAX
#define _OOCLIB_INT_LEAST64_PREFIX hh
#elif _OOCLIB_INT_LEAST64_MAX == _OOCLIB_SHRT_MAX
#define _OOCLIB_INT_LEAST64_PREFIX h
#elif _OOCLIB_INT_LEAST64_MAX == _OOCLIB_INT_MAX
#define _OOCLIB_INT_LEAST64_PREFIX
#elif _OOCLIB_INT_LEAST64_MAX == _OOCLIB_LONG_MAX
#define _OOCLIB_INT_LEAST64_PREFIX l
#elif _OOCLIB_INT_LEAST64_MAX == _OOCLIB_LLONG_MAX
#define _OOCLIB_INT_LEAST64_PREFIX ll
#else
#error No matching native type for int_least64_t. Please check your setup.
#endif

#if _OOCLIB_INTMAX_MAX == _OOCLIB_SCHAR_MAX
#define _OOCLIB_INTMAX_PREFIX hh
#elif _OOCLIB_INTMAX_MAX == _OOCLIB_SHRT_MAX
#define _OOCLIB_INTMAX_PREFIX h
#elif _OOCLIB_INTMAX_MAX == _OOCLIB_INT_MAX
#define _OOCLIB_INTMAX_PREFIX
#elif _OOCLIB_INTMAX_MAX == _OOCLIB_LONG_MAX
#define _OOCLIB_INTMAX_PREFIX l
#elif _OOCLIB_INTMAX_MAX == _OOCLIB_LLONG_MAX
#define _OOCLIB_INTMAX_PREFIX ll
#else
#error No matching native type for intmax_t. Please check your setup.
#endif

#if _OOCLIB_INTPTR_MAX == _OOCLIB_SCHAR_MAX
#define _OOCLIB_INTPTR_PREFIX hh
#elif _OOCLIB_INTPTR_MAX == _OOCLIB_SHRT_MAX
#define _OOCLIB_INTPTR_PREFIX h
#elif _OOCLIB_INTPTR_MAX == _OOCLIB_INT_MAX
#define _OOCLIB_INTPTR_PREFIX
#elif _OOCLIB_INTPTR_MAX == _OOCLIB_LONG_MAX
#define _OOCLIB_INTPTR_PREFIX l
#elif _OOCLIB_INTPTR_MAX == _OOCLIB_LLONG_MAX
#define _OOCLIB_INTPTR_PREFIX ll
#else
#error No matching native type for intptr_t. Please check your setup.
#endif

/* We might not have a type definition for sig_atomic_t at this point. The    */
/* clang compiler does not provide an appropriate predefine for it. So if we  */
/* do not have _OOCLIB_sig_atomic_t, identify the type trough its MAX value.  */

#ifndef _OOCLIB_sig_atomic_t

#if _OOCLIB_SIG_ATOMIC_MAX == _OOCLIB_SCHAR_MAX
#define _OOCLIB_sig_atomic_t char
#elif _OOCLIB_SIG_ATOMIC_MAX == _OOCLIB_SHRT_MAX
#define _OOCLIB_sig_atomic_t short
#elif _OOCLIB_SIG_ATOMIC_MAX == _OOCLIB_INT_MAX
#define _OOCLIB_sig_atomic_t int
#elif _OOCLIB_SIG_ATOMIC_MAX == _OOCLIB_LONG_MAX
#define _OOCLIB_sig_atomic_t long
#elif _OOCLIB_SIG_ATOMIC_MAX == _OOCLIB_LLONG_MAX
#define _OOCLIB_sig_atomic_t long long
#else
#error No matching native type for sig_atomic_t. Please check your setup.
#endif

#endif

/* -------------------------------------------------------------------------- */
/* Various <stdio.h> internals                                                */
/* -------------------------------------------------------------------------- */

/* Flags for representing mode (see fopen()). Note these must fit the same
   status field as the _IO?BF flags in <stdio.h> and the internal flags below.
*/
#define _OOCLIB_FREAD   (1u<<3)
#define _OOCLIB_FWRITE  (1u<<4)
#define _OOCLIB_FAPPEND (1u<<5)
#define _OOCLIB_FRW     (1u<<6)
#define _OOCLIB_FBIN    (1u<<7)

/* Internal flags, made to fit the same status field as the flags above. */
/* -------------------------------------------------------------------------- */
/* free() the buffer memory on closing (setvbuf()) */
#define _OOCLIB_FREEBUFFER  (1u<<8)
/* stream has encountered error / EOF */
#define _OOCLIB_ERRORFLAG   (1u<<9)
#define _OOCLIB_EOFFLAG     (1u<<10)
/* stream is wide-oriented */
#define _OOCLIB_WIDESTREAM  (1u<<11)
/* stream is byte-oriented */
#define _OOCLIB_BYTESTREAM  (1u<<12)
/* file associated with stream should be remove()d on closing (tmpfile()) */
#define _OOCLIB_DELONCLOSE  (1u<<13)

/* Position / status structure for getpos() / fsetpos(). */
struct _OOCLIB_fpos_t
{
#ifndef _OOCLIB_FILE_OFFSET32
    _OOCLIB_uint_least64_t offset; /* File position offset */
#else
    _OOCLIB_uint_least32_t offset; /* oocc: 32 bits, as before long long (oocc#216) */
#endif
    int                    status; /* Multibyte parsing state (unused, reserved) */
};

/* FILE structure */
struct _OOCLIB_file_t
{
    _OOCLIB_fd_t            handle;   /* OS file handle */
    char *                  buffer;   /* Pointer to buffer memory */
    _OOCLIB_size_t          bufsize;  /* Size of buffer */
    _OOCLIB_size_t          bufidx;   /* Index of current position in buffer */
    _OOCLIB_size_t          bufend;   /* Index of last pre-read character in buffer */
    struct _OOCLIB_fpos_t   pos;      /* Offset and multibyte parsing state */
    _OOCLIB_size_t          ungetidx; /* Number of ungetc()'ed characters */
    unsigned char           ungetbuf[_OOCLIB_UNGETCBUFSIZE]; /* ungetc() buffer */
    unsigned int            status;   /* Status flags; see above */
    /* multibyte parsing status to be added later */
    _OOCLIB_mtx_t           mtx;      /* Multithreading safety (oocc: in every target, so that the objects
                                         built with threads and without agree on the layout) */
    char *                  filename; /* Name the current stream has been opened with */
    struct _OOCLIB_file_t * next;     /* Pointer to next struct (internal) */
};

/* -------------------------------------------------------------------------- */
/* Internal data types                                                        */
/* -------------------------------------------------------------------------- */

/* Structure required by both atexit() and exit() for handling atexit functions */
struct _OOCLIB_exitfunc_t
{
    struct _OOCLIB_exitfunc_t * next;
    void ( *func )( void );
};

/* Status structure required by _OOCLIB_print(). */
struct _OOCLIB_status_t
{
    int              base;   /* base to which the value shall be converted   */
    _OOCLIB_int_fast32_t flags; /* flags and length modifiers                */
    _OOCLIB_size_t   n;      /* print: maximum characters to be written      */
                             /* scan:  number matched conversion specifiers  */
    _OOCLIB_size_t   i;      /* number of characters read/written            */
    _OOCLIB_size_t   current;/* chars read/written in the CURRENT conversion */
    char *           s;      /* *sprintf(): target buffer                    */
                             /* *sscanf():  source string                    */
    _OOCLIB_size_t   width;  /* specified field width                        */
    int              prec;   /* specified field precision                    */
    struct _OOCLIB_file_t * stream; /* *fprintf() / *fscanf() stream         */
    _OOCLIB_va_list  arg;    /* argument stack                               */
};

/* -------------------------------------------------------------------------- */
/* Declaration of helper functions (implemented in functions/_OOCLIB).        */
/* -------------------------------------------------------------------------- */

/* This is the main function called by atoi(), atol() and atoll().            */
/* oocc#216: in the 32-bit path's type; atoll() has its own */
_OOCLIB_LOCAL _OOCLIB_xmax_t _OOCLIB_atomax( const char * s );

/* Two helper functions used by strtol(), strtoul() and long long variants.   */
_OOCLIB_LOCAL const char * _OOCLIB_strtox_prelim( const char * p, char * sign, int * base );
/* oocc#216: strtox_main() is the 32-bit path's (strtol(), strtoul()), and
   strtox_ll() the same in 64 bits (strtoll(), strtoull(), strtoimax(),
   strtoumax()), a module of its own
*/
_OOCLIB_LOCAL _OOCLIB_uxmax_t _OOCLIB_strtox_main( const char ** p, unsigned int base, _OOCLIB_uxmax_t error, _OOCLIB_uxmax_t limit, char * sign );
_OOCLIB_LOCAL unsigned long long _OOCLIB_strtox_ll( const char ** p, unsigned int base, unsigned long long error, unsigned long long limit, char * sign );

/* Helper function used by strtof(), strtod(), and strtold().                 */
_OOCLIB_LOCAL int _OOCLIB_strtod_prelim( const char * p, char * sign, char ** endptr );

/* Digits arrays used by various integer conversion functions */
extern const char _OOCLIB_digits[];
extern const char _OOCLIB_Xdigits[];

/* The worker for all printf() type of functions. The pointer spec should point
   to the introducing '%' of a conversion specifier. The status structure is to
   be that of the current printf() function, of which the members n, s, stream
   and arg will be preserved; i will be updated; and all others will be trashed
   by the function.
   Returns a pointer to the first character not parsed as conversion specifier.
*/
_OOCLIB_LOCAL const char * _OOCLIB_print( const char * spec, struct _OOCLIB_status_t * status );

/* The worker for all scanf() type of functions. The pointer spec should point
   to the introducing '%' of a conversion specifier. The status structure is to
   be that of the current scanf() function, of which the member stream will be
   preserved; n, i, and s will be updated; and all others will be trashed by
   the function.
   Returns a pointer to the first character not parsed as conversion specifier,
   or NULL in case of error.
   FIXME: Should distinguish between matching and input error
*/
_OOCLIB_LOCAL const char * _OOCLIB_scan( const char * spec, struct _OOCLIB_status_t * status );

/* oocc#216 (design D5): scanf's ll and j conversions, as printf's are
   (_OOCLIB_print.h): _OOCLIB_scan() calls through the hook at either, with
   spec at the conversion specifier; it returns what _OOCLIB_scan() would. The
   hook is null unless the program links _OOCLIB_scan_ll (the compiler imports
   it for a pointer to a long long passed to a variadic or unprototyped
   function); null, ll and j are a bad conversion, and the scan stops there.
*/
extern const char * ( * _OOCLIB_scan_ll_hook )( const char * spec, struct _OOCLIB_status_t * status );
_OOCLIB_LOCAL const char * _OOCLIB_scan_ll( const char * spec, struct _OOCLIB_status_t * status );
/* _OOCLIB_scan()'s input, a character read and put back, the two modules' */
_OOCLIB_LOCAL int _OOCLIB_scan_get( struct _OOCLIB_status_t * status );
_OOCLIB_LOCAL void _OOCLIB_scan_unget( int c, struct _OOCLIB_status_t * status );

/* Parsing any fopen() style filemode string into a number of flags. */
_OOCLIB_LOCAL unsigned int _OOCLIB_filemode( const char * mode );

/* Initialize a FILE structure. If the parameter is NULL, a new FILE structure
   is malloc'ed. Returns a pointer to the stream if successful, NULL otherwise.
*/
_OOCLIB_LOCAL struct _OOCLIB_file_t * _OOCLIB_init_file_t( struct _OOCLIB_file_t * stream );

/* Sanity checking and preparing of read buffer, should be called first thing
   by any stdio read-data function.
   Returns 0 on success, EOF on error.
   On error, EOF / error flags and errno are set appropriately.
*/
_OOCLIB_LOCAL int _OOCLIB_prepread( struct _OOCLIB_file_t * stream );

/* Sanity checking, should be called first thing by any stdio write-data
   function.
   Returns 0 on success, EOF on error.
   On error, error flags and errno are set appropriately.
*/
_OOCLIB_LOCAL int _OOCLIB_prepwrite( struct _OOCLIB_file_t * stream );

/* Closing all streams on program exit */
_OOCLIB_LOCAL void _OOCLIB_closeall( void );

/* oocc: what _Exit() calls to flush and close the streams, null until a
   stream is opened (fopen(), freopen(), and so tmpfile()) or written
   (_OOCLIB_prepwrite()), when it becomes _OOCLIB_closeall. A program that
   never does links no stdio (plans/lean-start.md).
*/
_OOCLIB_LOCAL extern void ( * _OOCLIB_closeall_hook )( void );

/* Check if a given year is a leap year. Parameter is offset to 1900. */
_OOCLIB_LOCAL int _OOCLIB_is_leap( int year_offset );

/* Read a specified number of lines from a file stream; return a pointer to
   allocated memory holding the lines (newlines replaced with zero terminators)
   or NULL in case of error.
*/
_OOCLIB_LOCAL char * _OOCLIB_load_lines( struct _OOCLIB_file_t * stream, _OOCLIB_size_t lines );

/* Returns the (locale dependent) error message associated with the argument
   errno value.
*/
_OOCLIB_LOCAL char * _OOCLIB_geterrtext( int errnum );

/* Returns non-zero if the given stream is on the internal list of open files,
   zero otherwise. Sets the second paramenter (if not NULL) to the previous
   stream on the list (or NULL if the given stream is the first on the list).
   This function does not lock _OOCLIB_filelist_mtx, this needs to be done by
   the calling function (_OOCLIB_getstream() or freopen()).
*/
_OOCLIB_LOCAL int _OOCLIB_isstream( struct _OOCLIB_file_t * stream, struct _OOCLIB_file_t ** previous );

/* Removes the given stream from the internal list of open files. Returns zero
   if successful, non-zero otherwise. In case of error, sets errno to EBADF.
   This function does not lock _OOCLIB_filelist_mtx, this needs to be done by
   the calling function (fclose()).
*/
_OOCLIB_LOCAL int _OOCLIB_getstream( struct _OOCLIB_file_t * stream );

/* Backend for strtok and strtok_s (plus potential extensions like strtok_r). */
_OOCLIB_LOCAL char * _OOCLIB_strtok( char * _OOCLIB_restrict s1, _OOCLIB_size_t * _OOCLIB_restrict s1max, const char * _OOCLIB_restrict s2, char ** _OOCLIB_restrict ptr );

/* oocc: no floating point yet (stage CF) */
#ifndef _OOCLIB_NO_FLOAT
/* Conversion of exponent notation to floating point */
_OOCLIB_LOCAL long double _OOCLIB_naive_etod( const char * s, char ** endptr );

/* Conversion of hexadecimal notation to floating point */
_OOCLIB_LOCAL long double _OOCLIB_naive_ptod( const char * s, char ** endptr );

/* -------------------------------------------------------------------------- */
/* Declaration of math helper functions (implemented in functions/math).      */
/* -------------------------------------------------------------------------- */

int _OOCLIB_isnand( double x );
int _OOCLIB_isnanf( float x );
int _OOCLIB_isnanl( long double x );

int _OOCLIB_isinfd( double x );
int _OOCLIB_isinff( float x );
int _OOCLIB_isinfl( long double x );

int _OOCLIB_signbitd( double x );
int _OOCLIB_signbitf( float x );
int _OOCLIB_signbitl( long double x );

int _OOCLIB_isfinited( double x );
int _OOCLIB_isfinitef( float x );
int _OOCLIB_isfinitel( long double x );

int _OOCLIB_isnormald( double x );
int _OOCLIB_isnormalf( float x );
int _OOCLIB_isnormall( long double x );

int _OOCLIB_fpclassifyd( double x );
int _OOCLIB_fpclassifyf( float x );
int _OOCLIB_fpclassifyl( long double x );
#endif

/* -------------------------------------------------------------------------- */
/* errno                                                                      */
/* -------------------------------------------------------------------------- */

/* A mechanism for delayed evaluation.
   If PDCLib would call its error number "errno" directly, there would be no way
   to catch its value from underlying system calls that also use it (i.e., POSIX
   operating systems). That is why we use an internal name, providing a means to
   access it through <errno.h>.
*/
_OOCLIB_PUBLIC int * _OOCLIB_errno_func( void );

/* -------------------------------------------------------------------------- */
/* <locale.h> support                                                         */
/* -------------------------------------------------------------------------- */

#define _OOCLIB_LC_ALL        0
#define _OOCLIB_LC_COLLATE    1
#define _OOCLIB_LC_CTYPE      2
#define _OOCLIB_LC_MONETARY   3
#define _OOCLIB_LC_NUMERIC    4
#define _OOCLIB_LC_TIME       5
#define _OOCLIB_LC_MESSAGES   6
#define _OOCLIB_LC_COUNT      7

#define _OOCLIB_CTYPE_ALPHA   1
#define _OOCLIB_CTYPE_BLANK   2
#define _OOCLIB_CTYPE_CNTRL   4
#define _OOCLIB_CTYPE_GRAPH   8
#define _OOCLIB_CTYPE_PUNCT  16
#define _OOCLIB_CTYPE_SPACE  32
#define _OOCLIB_CTYPE_LOWER  64
#define _OOCLIB_CTYPE_UPPER 128

#define _OOCLIB_CHARSET_SIZE ( 1 << _OOCLIB_CHAR_BIT )

struct _OOCLIB_lc_lconv_numeric_t
{
    char * decimal_point;
    char * thousands_sep;
    char * grouping;
};

struct _OOCLIB_lc_lconv_monetary_t
{
    char * mon_decimal_point;
    char * mon_thousands_sep;
    char * mon_grouping;
    char * positive_sign;
    char * negative_sign;
    char * currency_symbol;
    char * int_curr_symbol;
    char frac_digits;
    char p_cs_precedes;
    char n_cs_precedes;
    char p_sep_by_space;
    char n_sep_by_space;
    char p_sign_posn;
    char n_sign_posn;
    char int_frac_digits;
    char int_p_cs_precedes;
    char int_n_cs_precedes;
    char int_p_sep_by_space;
    char int_n_sep_by_space;
    char int_p_sign_posn;
    char int_n_sign_posn;
};

struct _OOCLIB_lc_numeric_monetary_t
{
    struct lconv * lconv;
    int numeric_alloced;
    int monetary_alloced;
};

extern struct _OOCLIB_lc_numeric_monetary_t _OOCLIB_lc_numeric_monetary;

struct _OOCLIB_lc_collate_t
{
    int alloced;
    /* 1..3 code points */
    /* 1..8, 18 collation elements of 3 16-bit integers */
};

extern struct _OOCLIB_lc_collate_t _OOCLIB_lc_collate_C;
extern struct _OOCLIB_lc_collate_t * _OOCLIB_lc_collate;

/* One entry to the _OOCLIB_lc_ctype_t.entry data table */
struct _OOCLIB_lc_ctype_entry_t
{
    _OOCLIB_uint_least16_t flags;  /* Whether a character is of a given CTYPE */
    unsigned char upper;           /* Result for toupper() */
    unsigned char lower;           /* Result for tolower() */
};

struct _OOCLIB_lc_ctype_t
{
    int alloced;                             /* .entry dynamically allocated? */
    int digits_low;                          /* Where decimal digits start */
    int digits_high;                         /* Where decimal digits end */
    int Xdigits_low;                         /* Where A..F start */
    int Xdigits_high;                        /* Where A..F end */
    int xdigits_low;                         /* Where a..f start */
    int xdigits_high;                        /* Where a..f end */
    struct _OOCLIB_lc_ctype_entry_t * entry; /* The data table */
};

extern struct _OOCLIB_lc_ctype_t _OOCLIB_lc_ctype_C;
extern struct _OOCLIB_lc_ctype_t * _OOCLIB_lc_ctype;

struct _OOCLIB_lc_messages_t
{
    int alloced;
    char * errno_texts[_OOCLIB_ERRNO_MAX]; /* strerror() / perror()   */
};

extern struct _OOCLIB_lc_messages_t _OOCLIB_lc_messages_C;
extern struct _OOCLIB_lc_messages_t * _OOCLIB_lc_messages;

struct _OOCLIB_lc_time_t
{
    int alloced;
    char * month_name_abbr[12]; /* month names, abbreviated                   */
    char * month_name_full[12]; /* month names, full                          */
    char * day_name_abbr[7];    /* weekday names, abbreviated                 */
    char * day_name_full[7];    /* weekday names, full                        */
    char * date_time_format;    /* date / time format for strftime( "%c" )    */
    char * time_format_12h;     /* 12-hour time format for strftime( "%r" )   */
    char * date_format;         /* date format for strftime( "%x" )           */
    char * time_format;         /* time format for strftime( "%X" )           */
    char * am_pm[2];            /* AM / PM designation                        */
};

extern struct _OOCLIB_lc_time_t _OOCLIB_lc_time_C;
extern struct _OOCLIB_lc_time_t * _OOCLIB_lc_time;

_OOCLIB_LOCAL struct _OOCLIB_lc_lconv_numeric_t * _OOCLIB_load_lc_numeric( const char * path, const char * locale );
_OOCLIB_LOCAL struct _OOCLIB_lc_lconv_monetary_t * _OOCLIB_load_lc_monetary( const char * path, const char * locale );
_OOCLIB_LOCAL struct _OOCLIB_lc_collate_t * _OOCLIB_load_lc_collate( const char * path, const char * locale );
_OOCLIB_LOCAL struct _OOCLIB_lc_ctype_t * _OOCLIB_load_lc_ctype( const char * path, const char * locale );
_OOCLIB_LOCAL struct _OOCLIB_lc_time_t * _OOCLIB_load_lc_time( const char * path, const char * locale );
_OOCLIB_LOCAL struct _OOCLIB_lc_messages_t * _OOCLIB_load_lc_messages( const char * path, const char * locale );

/* -------------------------------------------------------------------------- */
/* Sanity checks                                                              */
/* -------------------------------------------------------------------------- */

/* signed-ness of char */
_OOCLIB_static_assert( _OOCLIB_CHAR_MIN == ((((char) -1) < 0) ? _OOCLIB_SCHAR_MIN : 0), "Compiler disagrees on signed-ness of 'char'." );

/* two's complement */
#if _OOCLIB_TWOS_COMPLEMENT == 1
#if _OOCLIB_CHAR_MIN < 0
_OOCLIB_static_assert( ((char) ~ (char) 0 < 0), "Not two's complement on 'char'." );
#endif
_OOCLIB_static_assert( ((short) ~ (short) 0 < 0), "Not two's complement on 'short'." );
_OOCLIB_static_assert( ((int) ~ (int) 0 < 0), "Not two's complement on 'int'." );
_OOCLIB_static_assert( ((long) ~ (long) 0 < 0), "Not two's complement on 'long'." );
_OOCLIB_static_assert( ((long long) ~ (long long) 0 < 0), "Not two's complement on 'long long'." );
#endif

/* size_t as the result of sizeof */
_OOCLIB_static_assert( sizeof( sizeof( int ) ) == sizeof( _OOCLIB_size_t ), "Compiler disagrees on size_t." );

/* wchar_t as the type of wide character literals */
#ifdef __OOCC__
/* oocc: cc65 gives L'x' int's type, as it does 'x', but makes L"x" an array of char: wchar_t follows the array */
_OOCLIB_static_assert( sizeof( _OOCLIB_wchar_t ) == sizeof( L"x"[0] ), "Compiler disagrees on wchar_t." );
#else
_OOCLIB_static_assert( sizeof( _OOCLIB_wchar_t ) == sizeof( L'x' ), "Compiler disagrees on wchar_t." );
#endif
#ifdef __cplusplus
_OOCLIB_static_assert( sizeof( _OOCLIB_wchar_t ) == sizeof( wchar_t ), "Compiler disagrees on wchar_t (C++)." );
#endif

/* intptr_t/uintptr_t being wide enough to store the value of a pointer */
_OOCLIB_static_assert( sizeof( void * ) == sizeof( _OOCLIB_intptr_t ), "Compiler disagrees on intptr_t." );
_OOCLIB_static_assert( sizeof( void * ) == sizeof( _OOCLIB_uintptr_t ), "Compiler disagrees on uintptr_t." );

/* ptrdiff_t as the result of pointer arithmetic */
_OOCLIB_static_assert( sizeof( &_OOCLIB_digits[1] - &_OOCLIB_digits[0] ) == sizeof( _OOCLIB_ptrdiff_t ), "Compiler disagrees on ptrdiff_t." );

#ifdef __cplusplus
}
#endif

#endif
