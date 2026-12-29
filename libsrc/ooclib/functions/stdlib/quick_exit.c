/* quick_exit( int )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdlib.h>

#ifndef REGTEST

#ifndef __STDC_NO_THREADS__
/* oocc (oocc#254): the table under a lock of its own (not the stream list's,
   which would bring stdio's streams into every program)
*/
#include <threads.h>
mtx_t _OOCLIB_quickexit_mtx;
#endif

/* TODO - "...except that a function is called after any previously registered
   functions that had already been called at the time it was registered."
*/

void ( *_OOCLIB_quickexitstack[ _OOCLIB_ATEXIT_SLOTS ] )( void );
size_t _OOCLIB_quickexitptr = 0;

void quick_exit( int status )
{
    void ( *func )( void ); /* oocc: each taken under the lock, and called without it (oocc#254) */

    for ( ;; )
    {
        _OOCLIB_LOCK( _OOCLIB_quickexit_mtx );
        if ( _OOCLIB_quickexitptr == 0 )
        {
            _OOCLIB_UNLOCK( _OOCLIB_quickexit_mtx );
            break;
        }
        func = _OOCLIB_quickexitstack[ --_OOCLIB_quickexitptr ];
        _OOCLIB_UNLOCK( _OOCLIB_quickexit_mtx );
        func();
    }

    _Exit( status );
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Unwinding of regstack tested in at_quick_exit(). */
    return TEST_RESULTS;
}

#endif
