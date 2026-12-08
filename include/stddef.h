/* Common definitions <stddef.h>

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#ifndef _OOCLIB_STDDEF_H
#define _OOCLIB_STDDEF_H _OOCLIB_STDDEF_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ooclib/_OOCLIB_lib_ext1.h"
#include "ooclib/_OOCLIB_internal.h"

typedef _OOCLIB_ptrdiff_t ptrdiff_t;

#ifndef _OOCLIB_SIZE_T_DEFINED
#define _OOCLIB_SIZE_T_DEFINED _OOCLIB_SIZE_T_DEFINED
typedef _OOCLIB_size_t size_t;
#endif

#ifndef __cplusplus
typedef _OOCLIB_wchar_t   wchar_t;
#endif

#ifndef _OOCLIB_NULL_DEFINED
#define _OOCLIB_NULL_DEFINED _OOCLIB_NULL_DEFINED
/* oocc: unless a cc65 header (time.h) has defined it */
#ifndef NULL
#define NULL _OOCLIB_NULL
#endif
#endif

#define offsetof( type, member ) _OOCLIB_offsetof( type, member )

/* Annex K -- Bounds-checking interfaces */

#if ( __STDC_WANT_LIB_EXT1__ + 0 ) != 0
#ifndef _OOCLIB_RSIZE_T_DEFINED
#define _OOCLIB_RSIZE_T_DEFINED _OOCLIB_RSIZE_T_DEFINED
typedef size_t rsize_t;
#endif
#endif

/* Extension hook for downstream projects that want to have non-standard
   extensions to standard headers.
*/
#ifdef _OOCLIB_EXTEND_STDDEF_H
#include _OOCLIB_EXTEND_STDDEF_H
#endif

#ifdef __cplusplus
}
#endif

#endif
