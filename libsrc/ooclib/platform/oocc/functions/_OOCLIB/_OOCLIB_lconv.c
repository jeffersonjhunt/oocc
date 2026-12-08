/* _OOCLIB_lconv

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc: the "C" locale's numeric and monetary formatting (localeconv()).
   It was part of _OOCLIB_stdinit.c, which held all of the C locale's data
   with the standard streams; split out so that a program pays only for what
   it uses (plans/lean-start.md, the owner's answer 4): a program that calls
   isdigit() doesn't get the stream buffers, and one that writes a stream
   doesn't get the strerror() messages.
*/

#include <locale.h>
#include <limits.h>

#ifndef REGTEST

struct lconv _OOCLIB_lconv =
{
    /* decimal_point      */ ( char * )".",
    /* thousands_sep      */ ( char * )"",
    /* grouping           */ ( char * )"",
    /* mon_decimal_point  */ ( char * )"",
    /* mon_thousands_sep  */ ( char * )"",
    /* mon_grouping       */ ( char * )"",
    /* positive_sign      */ ( char * )"",
    /* negative_sign      */ ( char * )"",
    /* currency_symbol    */ ( char * )"",
    /* int_curr_symbol    */ ( char * )"",
    /* frac_digits        */ CHAR_MAX,
    /* p_cs_precedes      */ CHAR_MAX,
    /* n_cs_precedes      */ CHAR_MAX,
    /* p_sep_by_space     */ CHAR_MAX,
    /* n_sep_by_space     */ CHAR_MAX,
    /* p_sign_posn        */ CHAR_MAX,
    /* n_sign_posn        */ CHAR_MAX,
    /* int_frac_digits    */ CHAR_MAX,
    /* int_p_cs_precedes  */ CHAR_MAX,
    /* int_n_cs_precedes  */ CHAR_MAX,
    /* int_p_sep_by_space */ CHAR_MAX,
    /* int_n_sep_by_space */ CHAR_MAX,
    /* int_p_sign_posn    */ CHAR_MAX,
    /* int_n_sign_posn    */ CHAR_MAX
};

struct _OOCLIB_lc_numeric_monetary_t _OOCLIB_lc_numeric_monetary =
{
    &_OOCLIB_lconv,
    0, /* numeric_allocated  */
    0  /* monetary_allocated */
};

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Testing covered by the drivers of the functions that read it. */
    return TEST_RESULTS;
}

#endif
