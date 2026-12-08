/* qsort( void *, size_t, size_t, int(*)( const void *, const void * ) )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#define __STDC_WANT_LIB_EXT1__ 1
#include <stdlib.h>
#include <stdint.h>

#ifndef REGTEST

/* This implementation is taken from Paul Edward's PDPCLIB.

   Original code is credited to Raymond Gardner, Englewood CO.
   Minor mods are credited to Paul Edwards.
   Some reformatting and simplification done by Martin Baute.
   All code is still Public Domain.
*/

/* Wrapper for _OOCLIB_memswp protects against multiple argument evaluation. */
static _OOCLIB_inline void memswp( char * i, char * j, size_t size )
{
    _OOCLIB_memswp( i, j, size );
}

/* For small sets, insertion sort is faster than quicksort.
   T is the threshold below which insertion sort will be used.
   Must be 3 or larger.
*/
#define T 7

/* Macros for handling the QSort stack */
#define PREPARE_STACK char * stack[STACKSIZE]; char ** stackptr = stack
#define PUSH( base, limit ) stackptr[0] = base; stackptr[1] = limit; stackptr += 2
#define POP( base, limit ) stackptr -= 2; base = stackptr[0]; limit = stackptr[1]
/* TODO: Stack usage is log2( nmemb ) (minus what T shaves off the worst case).
         Worst-case nmemb is platform dependent and should probably be
         configured through _OOCLIB_config.h.
*/
#ifdef __OOCC_LARGE__
/* oocc C4(c): 64 4-byte pointers put the frame past what the native back end
   reaches from S (255 bytes). The larger part is the one stacked, so each
   level stacked at least halves what is left; where size_t is 16 bits, fewer
   than 65,536 bytes, and a part of T elements or fewer is not partitioned, so
   at most about 14 levels of 2 entries: 16 are enough.
*/
#define STACKSIZE 32
#else
#define STACKSIZE 64
#endif

errno_t qsort_s( void * base, rsize_t nmemb, rsize_t size, int ( *compar )( const void *, const void *, void * ), void * context )
{
    char * i;
    char * j;
    _OOCLIB_size_t thresh = T * size;
    char * base_          = ( char * )base;
    char * limit          = base_ + nmemb * size;
    PREPARE_STACK;

    if ( nmemb > RSIZE_MAX || size > RSIZE_MAX || ( nmemb > 0 && ( base == NULL || compar == NULL ) ) )
    {
        _OOCLIB_constraint_handler( _OOCLIB_CONSTRAINT_VIOLATION( _OOCLIB_EINVAL ) );
        return _OOCLIB_EINVAL;
    }

    for ( ;; )
    {
        if ( ( size_t )( limit - base_ ) > thresh ) /* QSort for more than T elements. */
        {
            /* We work from second to last - first will be pivot element. */
            i = base_ + size;
            j = limit - size;
            /* We swap first with middle element, then sort that with second
               and last element so that eventually first element is the median
               of the three - avoiding pathological pivots.
               TODO: Instead of middle element, chose one randomly.
            */
            memswp( ( ( ( ( size_t )( limit - base_ ) ) / size ) / 2 ) * size + base_, base_, size );

            if ( compar( i, j, context ) > 0 )
            {
                memswp( i, j, size );
            }

            if ( compar( base_, j, context ) > 0 )
            {
                memswp( base_, j, size );
            }

            if ( compar( i, base_, context ) > 0 )
            {
                memswp( i, base_, size );
            }

            /* Now we have the median for pivot element, entering main Quicksort. */
            for ( ;; )
            {
                do
                {
                    /* move i right until *i >= pivot */
                    i += size;
                } while ( compar( i, base_, context ) < 0 );

                do
                {
                    /* move j left until *j <= pivot */
                    j -= size;
                } while ( compar( j, base_, context ) > 0 );

                if ( i > j )
                {
                    /* break loop if pointers crossed */
                    break;
                }

                /* else swap elements, keep scanning */
                memswp( i, j, size );
            }

            /* move pivot into correct place */
            memswp( base_, j, size );

            /* larger subfile base / limit to stack, sort smaller */
            /* oocc C4(c) review F1: compared as size_t; as ptrdiff_t, which is
               16 bits, a part over 32,767 bytes compared as negative, so the
               smaller part was stacked and the stack overran (in both models).
            */
            if ( ( size_t )( j - base_ ) > ( size_t )( limit - i ) )
            {
                /* left is larger */
                PUSH( base_, j );
                base_ = i;
            }
            else
            {
                /* right is larger */
                PUSH( i, limit );
                limit = j;
            }
        }
        else /* insertion sort for less than T elements              */
        {
            for ( j = base_, i = j + size; i < limit; j = i, i += size )
            {
                for ( ; compar( j, j + size, context ) > 0; j -= size )
                {
                    memswp( j, j + size, size );

                    if ( j == base_ )
                    {
                        break;
                    }
                }
            }

            if ( stackptr != stack )           /* if any entries on stack  */
            {
                POP( base_, limit );
            }
            else                       /* else stack empty, done   */
            {
                break;
            }
        }
    }

    return 0;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

#include <string.h>
#include <limits.h>

#if ! defined( REGTEST ) || defined( __STDC_LIB_EXT1__ )

static int compare( const void * left, const void * right, void * context )
{
    return *( ( unsigned char * )left ) - *( ( unsigned char * )right );
}

#endif

int main( void )
{
#if ! defined( REGTEST ) || defined( __STDC_LIB_EXT1__ )
    char presort[] = { "shreicnyjqpvozxmbt" };
    char sorted1[] = { "bcehijmnopqrstvxyz" };
    char sorted2[] = { "bticjqnyozpvreshxm" };
    char s[19];
    strcpy( s, presort );
    qsort_s( s, 18, 1, compare, NULL );
    TESTCASE( strcmp( s, sorted1 ) == 0 );
    strcpy( s, presort );
    qsort_s( s, 9, 2, compare, NULL );
    TESTCASE( strcmp( s, sorted2 ) == 0 );
    strcpy( s, presort );
    qsort_s( s, 1, 1, compare, NULL );
    TESTCASE( strcmp( s, presort ) == 0 );
#if defined( REGTEST ) && ( defined( __BSD_VISIBLE ) || defined( __APPLE__ ) )
    puts( "qsort_s.c: Skipping test #4 for BSD as it goes into endless loop here." );
#else
    qsort_s( s, 100, 0, compare, NULL );
    TESTCASE( strcmp( s, presort ) == 0 );
#endif
#endif
    return TEST_RESULTS;
}

#endif
