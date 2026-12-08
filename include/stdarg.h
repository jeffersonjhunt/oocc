/* Variable arguments <stdarg.h>

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#ifndef _OOCLIB_STDARG_H
#define _OOCLIB_STDARG_H _OOCLIB_STDARG_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ooclib/_OOCLIB_config.h"

typedef _OOCLIB_va_list va_list;

#define va_arg( ap, type )    _OOCLIB_va_arg( ap, type )
#define va_copy( dest, src )  _OOCLIB_va_copy( dest, src )
#define va_end( ap )          _OOCLIB_va_end( ap )
#define va_start( ap, parmN ) _OOCLIB_va_start( ap, parmN )

/* Extension hook for downstream projects that want to have non-standard
   extensions to standard headers.
*/
#ifdef _OOCLIB_EXTEND_STDARG_H
#include _OOCLIB_EXTEND_STDARG_H
#endif

#ifdef __cplusplus
}
#endif

#endif
