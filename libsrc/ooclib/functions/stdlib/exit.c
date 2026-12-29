/* exit( int )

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
mtx_t _OOCLIB_exit_mtx;
#endif

/* TODO - "...except that a function is called after any previously registered
   functions that had already been called at the time it was registered."
*/

void ( *_OOCLIB_exitstack[ _OOCLIB_ATEXIT_SLOTS ] )( void );
size_t _OOCLIB_exitptr = 0;

void exit( int status )
{
    void ( *func )( void ); /* oocc: each taken under the lock, and called without it (oocc#254) */

    for ( ;; )
    {
        _OOCLIB_LOCK( _OOCLIB_exit_mtx );
        if ( _OOCLIB_exitptr == 0 )
        {
            _OOCLIB_UNLOCK( _OOCLIB_exit_mtx );
            break;
        }
        func = _OOCLIB_exitstack[ --_OOCLIB_exitptr ];
        _OOCLIB_UNLOCK( _OOCLIB_exit_mtx );
        func();
    }

    _Exit( status );
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Unwinding of regstack tested in atexit(). */
    return TEST_RESULTS;
}

#endif
