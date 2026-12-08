/* _Noreturn <stdnoreturn.h>

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#ifndef _OOCLIB_STDNORETURN_H
#define _OOCLIB_STDNORETURN_H _OOCLIB_STDNORETURN_H

#include "ooclib/_OOCLIB_internal.h"

/* This basically breaks the letter of the standard (which states that
   noreturn be defined to _Noreturn). This defines noreturn -> _Noreturn
   on C11 compliant compilers only (as older compilers do not know about
   _Noreturn).
*/
#define noreturn _OOCLIB_Noreturn

/* Extension hook for downstream projects that want to have non-standard
   extensions to standard headers.
*/
#ifdef _OOCLIB_EXTEND_STDNORETURN_H
#include _OOCLIB_EXTEND_STDNORETURN_H
#endif

#endif
