/* _OOCLIB_scan_ll( const char *, struct _OOCLIB_status_t * )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc#216 (design D5): scanf's ll and j conversions, in a module of their
   own: _OOCLIB_scan() calls them through _OOCLIB_scan_ll_hook, which the
   constructor in libsrc/stdlib/scanll.s sets when a program links this module
   (the compiler imports it for a pointer to a long long passed to a variadic
   or unprototyped function). The integer conversion is _OOCLIB_scan()'s, read
   into a 64-bit value.
*/

#include <stdio.h>
#include <stdarg.h>
#include <stddef.h>
#include <ctype.h>
#include <string.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"

/* _OOCLIB_scan()'s flags (_OOCLIB_scan.c), those used here */
#define E_suppressed 1<<0
#define E_unsigned   (1L<<16)

#define GET   _OOCLIB_scan_get
#define UNGET _OOCLIB_scan_unget

const char * _OOCLIB_scan_ll( const char * spec, struct _OOCLIB_status_t * status )
{
    int rc = EOF;
    int value_parsed = 0;
    unsigned long long value = 0;   /* absolute value read */
    int prefix_parsed = 0;
    int sign = 0;

    switch ( *spec )
    {
        case 'd':
            status->base = 10;
            break;

        case 'i':
            status->base = 0;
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
            status->flags |= E_unsigned;
            break;

        case 'n':
        {
            if ( !( status->flags & E_suppressed ) )
            {
                long long * val = va_arg( status->arg, long long * );
                *val = status->i;
            }

            return ++spec;
        }

        default:
            /* Not an integer conversion: a bad conversion, as without the hook */
            return NULL;
    }

    while ( ( status->current < status->width ) &&
            ( ( rc = GET( status ) ) != EOF ) )
    {
        if ( isspace( (unsigned char)rc ) )
        {
            if ( sign )
            {
                /* matching sequence terminated by whitespace */
                UNGET( rc, status );
                break;
            }
            else
            {
                /* leading whitespace not counted against width */
                status->current--;
            }
        }
        else
        {
            if ( ! sign )
            {
                /* no sign parsed yet */
                switch ( rc )
                {
                    case '-':
                        sign = -1;
                        break;

                    case '+':
                        sign = 1;
                        break;

                    default:
                        /* not a sign; put back character */
                        sign = 1;
                        UNGET( rc, status );
                        break;
                }
            }
            else
            {
                if ( ! prefix_parsed )
                {
                    /* no prefix (0x... for hex, 0... for octal) parsed yet */
                    prefix_parsed = 1;

                    if ( rc != '0' )
                    {
                        /* not a prefix; if base not yet set, set to decimal */
                        if ( status->base == 0 )
                        {
                            status->base = 10;
                        }

                        UNGET( rc, status );
                    }
                    else
                    {
                        /* starts with zero, so it might be a prefix. */
                        /* check what follows next (might be 0x...) */
                        if ( ( status->current < status->width ) &&
                             ( ( rc = GET( status ) ) != EOF ) )
                        {
                            if ( tolower( (unsigned char)rc ) == 'x' )
                            {
                                /* 0x... would be prefix for hex base... */
                                if ( ( status->base == 0 ) ||
                                     ( status->base == 16 ) )
                                {
                                    status->base = 16;
                                }
                                else
                                {
                                    /* ...unless already set to other value */
                                    UNGET( rc, status );
                                    value_parsed = 1;
                                }
                            }
                            else
                            {
                                /* 0... but not 0x.... would be octal prefix */
                                UNGET( rc, status );

                                if ( status->base == 0 )
                                {
                                    status->base = 8;
                                }

                                /* in any case we have read a zero */
                                value_parsed = 1;
                            }
                        }
                        else
                        {
                            /* failed to read beyond the initial zero */
                            value_parsed = 1;
                            break;
                        }
                    }
                }
                else
                {
                    char * digitptr = (char *)memchr( _OOCLIB_digits, tolower( (unsigned char)rc ), status->base );

                    if ( digitptr == NULL )
                    {
                        /* end of input item */
                        UNGET( rc, status );
                        break;
                    }

                    value *= status->base;
                    value += digitptr - _OOCLIB_digits;
                    value_parsed = 1;
                }
            }
        }
    }

    /* width or input exhausted, or non-matching character */
    if ( ! value_parsed )
    {
        /* out of input before anything could be parsed - input error */
        /* FIXME: if first character does not match, value_parsed is not set - but it is NOT an input error */
        if ( ( status->n == 0 ) && ( rc == EOF ) )
        {
            status->n = -1;
        }

        return NULL;
    }

    /* assign to the parameter */
    if ( !( status->flags & E_suppressed ) )
    {
        if ( status->flags & E_unsigned )
        {
            *( va_arg( status->arg, unsigned long long * ) ) = value * sign;
        }
        else
        {
            *( va_arg( status->arg, long long * ) ) = ( long long )( value * sign );
        }

        ++( status->n );
    }

    return ++spec;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* tested by scanf's drivers (scanf_testcases.h), which link it */
    return TEST_RESULTS;
}

#endif
