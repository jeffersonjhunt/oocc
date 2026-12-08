/* tmpfile( void )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.

   oocc: the native 65816 platform (libsrc/native816), written for oocc after
   PDCLib's example platform; it calls oocc's system layer (libsrc/native816/sys).
   A temporary file is a host file through run816 (plans/c1e2-hostio.md), named
   "tmpNNNNN.ooc" in run816's working directory: the first such name not taken,
   opened "wb+" and removed when it is closed (fclose()'s _PDCLIB_DELONCLOSE).
*/

#include <errno.h>
#include <stdio.h>

#ifndef REGTEST

#include "pdclib/_PDCLIB_glue.h"

FILE * tmpfile( void )
{
    static unsigned serial;
    char name[ L_tmpnam ];
    FILE * rc;
    unsigned tries;

    for ( tries = 0; tries < TMP_MAX; ++tries )
    {
        sprintf( name, "tmp%05u.ooc", ++serial );

        /* Taken already? A name that can't be opened for any reason but
           its absence is taken. Not atomic: two run816s in one folder could
           both choose a name (spec/run816-hostio.md). */
        errno = 0;
        if ( ( rc = fopen( name, "rb" ) ) != NULL )
        {
            fclose( rc );
            continue;
        }
        if ( errno != ENOENT )
        {
            continue;
        }

        if ( ( rc = fopen( name, "wb+" ) ) == NULL )
        {
            return NULL;
        }

        /* removed when closed: at exit too, as fopen() has set the exit
           hook that closes the streams (_Exit.c; plans/lean-start.md) */
        rc->status |= _PDCLIB_DELONCLOSE;
        return rc;
    }

    errno = EEXIST;
    return NULL;
}

#endif

#ifdef TEST

#include "_PDCLIB_test.h"

int main( void )
{
    return TEST_RESULTS;
}

#endif
