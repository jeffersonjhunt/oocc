/* _PDCLIB_rename

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.

   oocc: the native 65816 platform (libsrc/native816), written for oocc after
   PDCLib's example platform; it calls oocc's system layer (libsrc/native816/sys).
*/

#include <stdio.h>

#ifndef REGTEST

#include "pdclib/_PDCLIB_glue.h"
#include "oocc_sys.h"

int _PDCLIB_rename( const char * oldpath, const char * newpath )
{
    return _oocc_rename( oldpath, newpath );
}

#endif

#ifdef TEST

#include "_PDCLIB_test.h"

int main( void )
{
    /* Testing covered by the stdio functions that use it */
    return TEST_RESULTS;
}

#endif
