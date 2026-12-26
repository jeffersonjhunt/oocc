/* _OOCLIB_print_ll( const char *, struct _OOCLIB_status_t * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc#216 (design D5): printf's ll and j conversions, in a module of their
   own: _OOCLIB_print() calls them through _OOCLIB_print_ll_hook, which the
   constructor in libsrc/stdlib/printll.s sets when a program links this
   module (the compiler imports it for a long long passed to a variadic or
   unprototyped function). The digits of a value too large for a long are
   made here, in 64 bits, and the rest by _OOCLIB_print_integer(), the 32-bit
   path, unchanged: so the padding, the prefixes and the precision are the
   same code for every width.
*/

#include <stdarg.h>
#include <stddef.h>
#include <limits.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_print.h"

/* _OOCLIB_print_integer()'s recursion, for a quotient beyond a long */
static void print_ll( long long quot, long long rem, struct _OOCLIB_status_t * status )
{
    if ( quot >= LONG_MIN && quot <= LONG_MAX )
    {
        _OOCLIB_print_integer( ( long )quot, ( long )rem, status );
        return;
    }

    ++( status->current );
    print_ll( quot / status->base, quot % status->base, status );

    if ( rem < 0 )
    {
        rem = -rem;
    }

    if ( status->flags & E_lower )
    {
        PUT( _OOCLIB_digits[ ( int )rem ] );
    }
    else
    {
        PUT( _OOCLIB_Xdigits[ ( int )rem ] );
    }
}

const char * _OOCLIB_print_ll( const char * spec, struct _OOCLIB_status_t * status )
{
    switch ( *spec )
    {
        case 'd':
        case 'i':
            status->base = 10;
            break;

        case 'o':
            status->base = 8;
            status->flags |= E_unsigned;
            break;

        case 'u':
            status->base = 10;
            status->flags |= E_unsigned;
            break;

        case 'x':
            status->base = 16;
            status->flags |= ( E_lower | E_unsigned );
            break;

        case 'X':
            status->base = 16;
            status->flags |= E_unsigned;
            break;

        case 'n':
            {
                long long * val = va_arg( status->arg, long long * );
                *val = status->i;
                return ++spec;
            }

        default:
            /* Not an integer conversion: printed as it stands, its 8 bytes
               consumed, as _OOCLIB_print() does without the hook
            */
            ( void )va_arg( status->arg, unsigned long long );
            return NULL;
    }

    /* Having a precision cancels out any zero flag. */
    if ( status->prec != EOF )
    {
        status->flags &= ~E_zero;
    }

    if ( status->flags & E_unsigned )
    {
        unsigned long long value = va_arg( status->arg, unsigned long long );
        /* The quotient is below 2^61, so a long long from here */
        print_ll( ( long long )( value / ( unsigned )status->base ), ( long long )( value % ( unsigned )status->base ), status );
    }
    else
    {
        long long value = va_arg( status->arg, long long );
        print_ll( value / status->base, value % status->base, status );
    }

    if ( status->flags & E_minus )
    {
        /* Left-aligned filling */
        while ( status->current < status->width )
        {
            PUT( ' ' );
            ++( status->current );
        }
    }

    if ( status->i >= status->n && status->n > 0 )
    {
        status->s[status->n - 1] = '\0';
    }

    return ++spec;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* tested by printf's drivers (printf_testcases.h), which link it */
    return TEST_RESULTS;
}

#endif
