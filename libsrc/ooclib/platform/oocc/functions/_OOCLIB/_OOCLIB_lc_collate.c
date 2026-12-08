/* _OOCLIB_lc_collate

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc: the "C" locale's collation (strcoll(), strxfrm()).
   It was part of _OOCLIB_stdinit.c, which held all of the C locale's data
   with the standard streams; split out so that a program pays only for what
   it uses (plans/lean-start.md, the owner's answer 4): a program that calls
   isdigit() doesn't get the stream buffers, and one that writes a stream
   doesn't get the strerror() messages.
*/

#include <locale.h>

#ifndef REGTEST

struct _OOCLIB_lc_collate_t _OOCLIB_lc_collate_C = { 0 };
struct _OOCLIB_lc_collate_t * _OOCLIB_lc_collate = &_OOCLIB_lc_collate_C;

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Testing covered by the drivers of the functions that read it. */
    return TEST_RESULTS;
}

#endif
