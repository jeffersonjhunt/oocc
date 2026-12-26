/* _OOCLIB_scan_ll_hook

   oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE); part of OOCLib, oocc. */

/* oocc#216 (design D5): scanf's hook for its ll and j conversions, a module
   of its own so that _OOCLIB_scan() links only the pointer. Null unless
   _OOCLIB_scan_ll is linked, whose constructor (libsrc/stdlib/scanll.s) sets
   it.
*/

#ifndef REGTEST

#include <stddef.h>

#include "ooclib/_OOCLIB_internal.h"

const char * ( * _OOCLIB_scan_ll_hook )( const char * spec, struct _OOCLIB_status_t * status ) = NULL;

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* tested by _OOCLIB_scan_ll's driver, and scanf's */
    return TEST_RESULTS;
}

#endif
