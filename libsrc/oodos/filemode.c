/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* _OOCLIB_filemode( const char * ) for OODOS 2.x

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.

   oocc C6(a): oodos.lib's in place of PDCLib's (plans/c6-oodos-programs.md,
   part 3): it takes C11's x too, after w ("wx", "wbx", "w+x", "w+bx"), as
   OODOS's FSO_EXCL: refused if the file is there. x is a flag of oodos.lib's
   own, bit 14 of the stream's status (PDCLib's take bits 0-13), which sys.c's
   _oocc_open reads; the other libraries keep PDCLib's.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <stddef.h>
#include <stdio.h>

#include "ooclib/_OOCLIB_internal.h"

#define OODOS_FEXCL     (1u << 14)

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

    for ( i = 1; i < 5; ++i )
    {
        switch ( mode[i] )
        {
            case '+':
                if ( rc & ( _OOCLIB_FRW | OODOS_FEXCL ) )
                {
                    /* Duplicates, or + after x, are invalid */
                    return 0;
                }

                rc |= _OOCLIB_FRW;
                break;

            case 'b':
                if ( rc & ( _OOCLIB_FBIN | OODOS_FEXCL ) )
                {
                    /* Duplicates, or b after x, are invalid */
                    return 0;
                }

                rc |= _OOCLIB_FBIN;
                break;

            case 'x':
                if ( mode[0] != 'w' || ( rc & OODOS_FEXCL ) )
                {
                    /* x only with w, and once (C11 7.21.5.3) */
                    return 0;
                }

                rc |= OODOS_FEXCL;
                break;

            case '\0':
                /* End of mode */
                return rc;

            default:
                /* Other than read/write, binary or exclusive - invalid. */
                return 0;
        }
    }

    /* Longer than four chars - invalid. */
    return 0;
}
