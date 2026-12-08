/* _OOCLIB_isstream( FILE *, FILE ** )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stdio.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_internal.h"

extern struct _OOCLIB_file_t * _OOCLIB_filelist;

int _OOCLIB_isstream( struct _OOCLIB_file_t * stream, struct _OOCLIB_file_t ** previous )
{
    struct _OOCLIB_file_t * current = _OOCLIB_filelist;

    if ( previous != NULL )
    {
        *previous = NULL;
    }

    while ( ( current != NULL ) && ( current != stream ) )
    {
        if ( previous != NULL )
        {
            *previous = current;
        }

        current = current->next;
    }

    return current != NULL;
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
