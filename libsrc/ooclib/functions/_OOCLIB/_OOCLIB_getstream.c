/* _OOCLIB_getstream( FILE * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_internal.h"

extern struct _OOCLIB_file_t * _OOCLIB_filelist;

int _OOCLIB_getstream( struct _OOCLIB_file_t * stream )
{
    struct _OOCLIB_file_t * previous;

    if ( ! _OOCLIB_isstream( stream, &previous ) )
    {
        *_OOCLIB_errno_func() = _OOCLIB_EBADF;
        return EOF;
    }

    if ( previous != NULL )
    {
        previous->next = stream->next;
    }
    else
    {
        _OOCLIB_filelist = stream->next;
    }

    return 0;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* No testdriver */
    return TEST_RESULTS;
}

#endif
