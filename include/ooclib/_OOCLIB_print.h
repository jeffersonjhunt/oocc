/* PDCLib printf logic <_OOCLIB_print.h>

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#ifndef _OOCLIB_PRINT_H
#define _OOCLIB_PRINT_H _OOCLIB_PRINT_H

#include "ooclib/_OOCLIB_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* This macro delivers a given character to either a memory buffer or a stream,
   depending on the contents of 'status' (struct _OOCLIB_status_t).
   x - the character to be delivered
   i - pointer to number of characters already delivered in this call
   n - pointer to maximum number of characters to be delivered in this call
   s - the buffer into which the character shall be delivered
   oocc#225: once a putc() on the stream has failed (its error flag set), no
   more are made: each would be refused, errno EBADF over the failure's own.
*/
#define PUT( x ) \
    do { \
        int character = x; \
        if ( status->i < status->n ) { \
            if ( status->stream != NULL ) { \
                if ( ! ( status->stream->status & _OOCLIB_ERRORFLAG ) ) \
                    putc( character, status->stream ); \
            } \
            else \
                status->s[status->i] = character; \
        } \
        ++(status->i); \
    } while ( 0 )


/* Using an integer's bits as flags for both the conversion flags and length
   modifiers.
*/
#define E_minus    (INT32_C(1)<<0)
#define E_plus     (INT32_C(1)<<1)
#define E_alt      (INT32_C(1)<<2)
#define E_space    (INT32_C(1)<<3)

#define E_zero     (INT32_C(1)<<4)
#define E_done     (INT32_C(1)<<5)
#define E_char     (INT32_C(1)<<6)
#define E_short    (INT32_C(1)<<7)

#define E_long     (INT32_C(1)<<8)
#define E_llong    (INT32_C(1)<<9)
#define E_intmax   (INT32_C(1)<<10)
#define E_size     (INT32_C(1)<<11)

#define E_ptrdiff  (INT32_C(1)<<12)
#define E_pointer  (INT32_C(1)<<13)
#define E_double   (INT32_C(1)<<14)
#define E_ldouble  (INT32_C(1)<<15)

#define E_lower    (INT32_C(1)<<16)
#define E_unsigned (INT32_C(1)<<17)
#define E_decimal  (INT32_C(1)<<18)
#define E_exponent (INT32_C(1)<<19)

#define E_generic  (INT32_C(1)<<20)
#define E_hexa     (INT32_C(1)<<21)

/* -------------------------------------------------------------------------- */
/* _OOCLIB_bigint_t support (required for floating point conversions)         */
/* -------------------------------------------------------------------------- */

/* Must be divisible by 32.                                                   */
/* 1120 is enough for 64bit floats. A 128 float takes 16544 bits.             */
#define _OOCLIB_BIGINT_BITS 1120

#if _OOCLIB_BIGINT_DIGIT_BITS == 32
#define _OOCLIB_BIGINT_DIGIT_MAX _OOCLIB_UINT_LEAST32_C( 0xFFFFFFFF )
typedef _OOCLIB_uint_least32_t _OOCLIB_bigint_digit_t;
typedef _OOCLIB_int_least32_t _OOCLIB_bigint_sdigit_t;
typedef _OOCLIB_uint_least64_t _OOCLIB_bigint_arith_t;
#elif _OOCLIB_BIGINT_DIGIT_BITS == 16
#define _OOCLIB_BIGINT_DIGIT_MAX _OOCLIB_UINT_LEAST16_C( 0xFFFF )
typedef _OOCLIB_uint_least16_t _OOCLIB_bigint_digit_t;
typedef _OOCLIB_int_least16_t _OOCLIB_bigint_sdigit_t;
typedef _OOCLIB_uint_least32_t _OOCLIB_bigint_arith_t;
#else
#error _OOCLIB_BIGINT_DIGIT_BITS.needs to be 16 or 32.
#endif

/* How many "digits" a _OOCLIB_bigint_t holds.                                */
#define _OOCLIB_BIGINT_DIGITS _OOCLIB_BIGINT_BITS / _OOCLIB_BIGINT_DIGIT_BITS

/* Maximum number of characters needed for _OOCLIB_bigint_tostring()          */
#define _OOCLIB_BIGINT_CHARS ( _OOCLIB_BIGINT_BITS / 4 + _OOCLIB_BIGINT_DIGITS + 2 )

/* Type */
/* ---- */

typedef struct
{
    /* Number of digits used; zero value == zero size */
    _OOCLIB_size_t size;
    /* Least significant digit first */
    _OOCLIB_bigint_digit_t data[ _OOCLIB_BIGINT_DIGITS ];
} _OOCLIB_bigint_t;

typedef struct
{
    _OOCLIB_bigint_t mantissa;
    _OOCLIB_int_least16_t exponent;
    _OOCLIB_int_least16_t scale;
    enum
    {
        _OOCLIB_FP_NORMAL,
        _OOCLIB_FP_SUBNORMAL,
        _OOCLIB_FP_INF,
        _OOCLIB_FP_NAN
    } state;
    char sign;
} _OOCLIB_fp_t;

/* oocc: no floating point yet (stage CF) */
#ifndef _OOCLIB_NO_FLOAT
void _OOCLIB_fp_from_dbl( _OOCLIB_fp_t * fp, double value );
void _OOCLIB_fp_from_ldbl( _OOCLIB_fp_t * fp, long double value );
#endif

void _OOCLIB_bigint_from_digit( _OOCLIB_bigint_t * bigint, _OOCLIB_bigint_digit_t digit );
void _OOCLIB_bigint_from_pow2( _OOCLIB_bigint_t * bigint, unsigned pow );
void _OOCLIB_bigint_from_pow10( _OOCLIB_bigint_t * bigint, unsigned pow );
void _OOCLIB_bigint_from_bigint( _OOCLIB_bigint_t * bigint, _OOCLIB_bigint_t const * other );
void _OOCLIB_bigint_add( _OOCLIB_bigint_t * bigint, _OOCLIB_bigint_t const * other );
void _OOCLIB_bigint_mul( _OOCLIB_bigint_t * bigint, _OOCLIB_bigint_t const * other );
void _OOCLIB_bigint_mul_pow10( _OOCLIB_bigint_t * bigint, int pow10 );
int _OOCLIB_bigint_cmp( _OOCLIB_bigint_t const * lhs, _OOCLIB_bigint_t const * rhs );
void _OOCLIB_bigint_shl( _OOCLIB_bigint_t * bigint, _OOCLIB_size_t bits );
void _OOCLIB_bigint_mul10( _OOCLIB_bigint_t * bigint );
int _OOCLIB_bigint_digit_log2( _OOCLIB_bigint_digit_t digit );
int _OOCLIB_bigint_log2( _OOCLIB_bigint_t const * bigint );
unsigned _OOCLIB_bigint_div( _OOCLIB_bigint_t * dividend, _OOCLIB_bigint_t const * divisor );

#ifndef _OOCLIB_NO_BIG_STRUCT_VALUE
void _OOCLIB_print_integer( struct _OOCLIB_imaxdiv_t div, struct _OOCLIB_status_t * status );
#else
/* oocc: no 8-byte struct by value; and (oocc#216) the 32-bit path's type,
   not intmax_t, which is 64 bits
*/
void _OOCLIB_print_integer( _OOCLIB_xmax_t quot, _OOCLIB_xmax_t rem, struct _OOCLIB_status_t * status );
#endif

/* oocc#216 (design D5): printf's ll and j conversions. _OOCLIB_print() calls
   through the hook at either, with spec at the conversion specifier and status
   holding the flags, width and precision; it returns the specifier's end, or
   NULL for one it doesn't do, which is then printed as it stands. The hook is
   null unless the program links _OOCLIB_print_ll (the compiler imports it for
   a long long passed to a variadic or unprototyped function), whose
   constructor sets it; null, ll and j consume their 8 bytes (%lln and %jn
   still store their count) and print as they stand.
*/
extern const char * ( * _OOCLIB_print_ll_hook )( const char * spec, struct _OOCLIB_status_t * status );
const char * _OOCLIB_print_ll( const char * spec, struct _OOCLIB_status_t * status );
void _OOCLIB_print_string( const char * s, struct _OOCLIB_status_t * status );
void _OOCLIB_print_fp( _OOCLIB_fp_t * fp, struct _OOCLIB_status_t * status );
int _OOCLIB_print_fp_deci( _OOCLIB_fp_t * fp, struct _OOCLIB_status_t * status, char * buffer );
void _OOCLIB_print_fp_hexa( _OOCLIB_fp_t * fp, struct _OOCLIB_status_t * status, char * buffer );
void _OOCLIB_print_fp_dragon4( _OOCLIB_bigint_t * fp, struct _OOCLIB_status_t * status );

#endif
