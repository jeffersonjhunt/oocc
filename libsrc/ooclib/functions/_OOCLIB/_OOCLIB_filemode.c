/* _OOCLIB_filemode( const char * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stddef.h>

#ifndef REGTEST

/* Helper function that parses the C-style mode string passed to fopen() into
   the PDCLib flags FREAD, FWRITE, FAPPEND, FRW (read-write) and FBIN (binary
   mode).
*/
unsigned int _OOCLIB_filemode( const char * const mode )
{
    unsigned rc = 0;
    size_t i;

    if ( mode == NULL )
    {
        return 0;
    }

    switch ( mode[0] )
    {
        case 'r':
            rc |= _OOCLIB_FREAD;
            break;

        case 'w':
            rc |= _OOCLIB_FWRITE;
            break;

        case 'a':
            rc |= _OOCLIB_FAPPEND | _OOCLIB_FWRITE;
            break;

        default:
            /* Other than read, write, or append - invalid */
            return 0;
    }

    for ( i = 1; i < 4; ++i )
    {
        switch ( mode[i] )
        {
            case '+':
                if ( rc & _OOCLIB_FRW )
                {
                    /* Duplicates are invalid */
                    return 0;
                }

                rc |= _OOCLIB_FRW;
                break;

            case 'b':
                if ( rc & _OOCLIB_FBIN )
                {
                    /* Duplicates are invalid */
                    return 0;
                }

                rc |= _OOCLIB_FBIN;
                break;

            case '\0':
                /* End of mode */
                return rc;

            default:
                /* Other than read/write or binary - invalid. */
                return 0;
        }
    }

    /* Longer than three chars - invalid. */
    return 0;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
#ifndef REGTEST
    TESTCASE( _OOCLIB_filemode( "r" ) == _OOCLIB_FREAD );
    TESTCASE( _OOCLIB_filemode( "w" ) == _OOCLIB_FWRITE );
    TESTCASE( _OOCLIB_filemode( "a" ) == ( _OOCLIB_FAPPEND | _OOCLIB_FWRITE ) );
    TESTCASE( _OOCLIB_filemode( "r+" ) == ( _OOCLIB_FREAD | _OOCLIB_FRW ) );
    TESTCASE( _OOCLIB_filemode( "w+" ) == ( _OOCLIB_FWRITE | _OOCLIB_FRW ) );
    TESTCASE( _OOCLIB_filemode( "a+" ) == ( _OOCLIB_FAPPEND | _OOCLIB_FWRITE | _OOCLIB_FRW ) );
    TESTCASE( _OOCLIB_filemode( "rb" ) == ( _OOCLIB_FREAD | _OOCLIB_FBIN ) );
    TESTCASE( _OOCLIB_filemode( "wb" ) == ( _OOCLIB_FWRITE | _OOCLIB_FBIN ) );
    TESTCASE( _OOCLIB_filemode( "ab" ) == ( _OOCLIB_FAPPEND | _OOCLIB_FWRITE | _OOCLIB_FBIN ) );
    TESTCASE( _OOCLIB_filemode( "r+b" ) == ( _OOCLIB_FREAD | _OOCLIB_FRW | _OOCLIB_FBIN ) );
    TESTCASE( _OOCLIB_filemode( "w+b" ) == ( _OOCLIB_FWRITE | _OOCLIB_FRW | _OOCLIB_FBIN ) );
    TESTCASE( _OOCLIB_filemode( "a+b" ) == ( _OOCLIB_FAPPEND | _OOCLIB_FWRITE | _OOCLIB_FRW | _OOCLIB_FBIN ) );
    TESTCASE( _OOCLIB_filemode( "rb+" ) == ( _OOCLIB_FREAD | _OOCLIB_FRW | _OOCLIB_FBIN ) );
    TESTCASE( _OOCLIB_filemode( "wb+" ) == ( _OOCLIB_FWRITE | _OOCLIB_FRW | _OOCLIB_FBIN ) );
    TESTCASE( _OOCLIB_filemode( "ab+" ) == ( _OOCLIB_FAPPEND | _OOCLIB_FWRITE | _OOCLIB_FRW | _OOCLIB_FBIN ) );
    TESTCASE( _OOCLIB_filemode( "x" ) == 0 );
    TESTCASE( _OOCLIB_filemode( "r++" ) == 0 );
    TESTCASE( _OOCLIB_filemode( "wbb" ) == 0 );
    TESTCASE( _OOCLIB_filemode( "a+bx" ) == 0 );
#endif
    return TEST_RESULTS;
}

#endif
