/* _OOCLIB_print_ll_hook

   oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE); part of OOCLib, oocc. */

/* oocc#216 (design D5): printf's hook for its ll and j conversions, a module
   of its own so that _OOCLIB_print() links only the pointer. Null unless
   _OOCLIB_print_ll is linked, whose constructor (libsrc/stdlib/printll.s) sets
   it.
*/

#ifndef REGTEST

#include <stddef.h>

#include "ooclib/_OOCLIB_print.h"

const char * ( * _OOCLIB_print_ll_hook )( const char * spec, struct _OOCLIB_status_t * status ) = NULL;

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* tested by _OOCLIB_print_ll's driver, and printf's */
    return TEST_RESULTS;
}

#endif
