/* _OOCLIB_load_lc_messages( const char *, const char * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#ifndef REGTEST

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ooclib/_OOCLIB_internal.h"

struct _OOCLIB_lc_messages_t * _OOCLIB_load_lc_messages( const char * path, const char * locale )
{
    struct _OOCLIB_lc_messages_t * rc = NULL;
    const char * extension = "_messages.dat";
    char * file = (char *)malloc( strlen( path ) + strlen( locale ) + strlen( extension ) + 1 );

    if ( file )
    {
        FILE * fh;

        strcpy( file, path );
        strcat( file, locale );
        strcat( file, extension );

        if ( ( fh = fopen( file, "rb" ) ) != NULL )
        {
            if ( ( rc = (struct _OOCLIB_lc_messages_t *)malloc( sizeof( struct _OOCLIB_lc_messages_t ) ) ) != NULL )
            {
                char * data = _OOCLIB_load_lines( fh, _OOCLIB_ERRNO_MAX );

                if ( data != NULL )
                {
                    size_t i;

                    for ( i = 0; i < _OOCLIB_ERRNO_MAX; ++i )
                    {
                        rc->errno_texts[ i ] = data;
                        data += strlen( data ) + 1;
                    }

                    rc->alloced = 1;
                }
                else
                {
                    free( rc );
                    rc = NULL;
                }
            }

            fclose( fh );
        }

        free( file );
    }

    return rc;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
#ifndef REGTEST
    FILE * fh = fopen( "test_messages.dat", "wb" );
    struct _OOCLIB_lc_messages_t * lc;
    size_t i;

    TESTCASE( fh != NULL );
    for ( i = 0; i < _OOCLIB_ERRNO_MAX; ++i )
    {
        TESTCASE( fprintf( fh, "Errno %zu\n", i ) > 0 );
    }
    fclose( fh );

    TESTCASE( ( lc = _OOCLIB_load_lc_messages( "./", "test" ) ) != NULL );
    remove( "test_messages.dat" );

    for ( i = 0; i < _OOCLIB_ERRNO_MAX; ++i )
    {
        char buffer[ 32 ];
        sprintf( buffer, "Errno %zu", i );
        TESTCASE( strcmp( lc->errno_texts[ i ], buffer ) == 0 );
    }
#endif

    return TEST_RESULTS;
}

#endif
