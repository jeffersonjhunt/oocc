/* Sizes of integer types <limits.h>

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#ifndef _OOCLIB_LIMITS_H
#define _OOCLIB_LIMITS_H _OOCLIB_LIMITS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ooclib/_OOCLIB_internal.h"

/* TODO: Defined to 1 as multibyte characters are not supported yet. */
#define MB_LEN_MAX 1

#define LLONG_MIN  _OOCLIB_LLONG_MIN
#define LLONG_MAX  _OOCLIB_LLONG_MAX
#define ULLONG_MAX _OOCLIB_ULLONG_MAX

#define CHAR_BIT   _OOCLIB_CHAR_BIT
#define CHAR_MAX   _OOCLIB_CHAR_MAX
#define CHAR_MIN   _OOCLIB_CHAR_MIN
#define SCHAR_MAX  _OOCLIB_SCHAR_MAX
#define SCHAR_MIN  _OOCLIB_SCHAR_MIN
#define UCHAR_MAX  _OOCLIB_UCHAR_MAX
#define SHRT_MAX   _OOCLIB_SHRT_MAX
#define SHRT_MIN   _OOCLIB_SHRT_MIN
#define INT_MAX    _OOCLIB_INT_MAX
#define INT_MIN    _OOCLIB_INT_MIN
#define LONG_MAX   _OOCLIB_LONG_MAX
#define LONG_MIN   _OOCLIB_LONG_MIN
#define USHRT_MAX  _OOCLIB_USHRT_MAX
#define UINT_MAX   _OOCLIB_UINT_MAX
#define ULONG_MAX  _OOCLIB_ULONG_MAX

/* oocc#178: POSIX's, ssize_t's limit (<sys/types.h>: a long) */
#define SSIZE_MAX  2147483647L

/* Extension hook for downstream projects that want to have non-standard
   extensions to standard headers.
*/
#ifdef _OOCLIB_EXTEND_LIMITS_H
#include _OOCLIB_EXTEND_LIMITS_H
#endif

#ifdef __cplusplus
}
#endif

#endif
