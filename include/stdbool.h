/* Boolean type and values <stdbool.h>

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#ifndef _OOCLIB_STDBOOL_H
#define _OOCLIB_STDBOOL_H _OOCLIB_STDBOOL_H

#ifndef __cplusplus
/* oocc#176: _Bool is the compiler's own type (C99's, with c99 and cc65's
   --standard): a store into it gives 0 or 1. C89 has none, so under
   --standard c89 bool is cc65's unsigned char, which keeps a value's low
   byte, as before. */
#if defined (__OOCC_STD__) && __OOCC_STD__ == __OOCC_STD_C89__
typedef unsigned char _Bool;
#endif
#define bool                          _Bool
#define true                          1
#define false                         0
#endif
#define __bool_true_false_are_defined 1

/* Extension hook for downstream projects that want to have non-standard
   extensions to standard headers.
*/
#ifdef _OOCLIB_EXTEND_STDBOOL_H
#include _OOCLIB_EXTEND_STDBOOL_H
#endif

#endif
