/* Diagnostics <assert.h>

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#ifdef __cplusplus
extern "C" {
#endif

#include "ooclib/_OOCLIB_internal.h"

#ifndef _OOCLIB_ASSERT_H
#define _OOCLIB_ASSERT_H _OOCLIB_ASSERT_H
_OOCLIB_PUBLIC void _OOCLIB_assert99( const char * const, const char * const, const char * const );
_OOCLIB_PUBLIC void _OOCLIB_assert89( const char * const );
#endif

/* If NDEBUG is set, assert() is a null operation. */
#undef assert

#ifdef NDEBUG
#define assert( ignore ) ( (void) 0 )
#else
#if __STDC_VERSION__ >= 199901L
#define assert( expression ) ( ( expression ) ? (void) 0 \
        : _OOCLIB_assert99( "Assertion failed: " #expression \
                            ", function ", __func__, \
                            ", file " __FILE__ \
                            ", line " _OOCLIB_value2string( __LINE__ ) \
                            ".\n" ) )
#else
#define assert( expression ) ( ( expression ) ? (void) 0 \
        : _OOCLIB_assert89( "Assertion failed: " #expression \
                            ", file " __FILE__ \
                            ", line " _OOCLIB_value2string( __LINE__ ) \
                            ".\n" ) )
#endif
#endif

/* oocc: C11's static_assert, as cc65's assert.h gives it (cc65 has _Static_assert) */
#if __OOCC_STD__ > __OOCC_STD_C99__
#define static_assert _Static_assert
#endif

/* Extension hook for downstream projects that want to have non-standard
   extensions to standard headers.
*/
#ifdef _OOCLIB_EXTEND_ASSERT_H
#include _OOCLIB_EXTEND_ASSERT_H
#endif

#ifdef __cplusplus
}
#endif
