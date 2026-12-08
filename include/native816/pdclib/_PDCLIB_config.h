/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* Internal PDCLib configuration <_PDCLIB_config.h>
   oocc: the native 65816 back end (cc65 --native816), spec/abi-65816.md.

   Written for oocc from PDCLib's "example" platform configuration
   (platform/example/include/pdclib/_PDCLIB_config.h, PDCLib 38b588d), which
   is in the public domain (CC0). This is an altered version.

   The model: char 8 bits (unsigned, as cc65 has it), short and int 16, long
   32; data pointers 16 bits (bank 0) in the small data model and 24 bits in 4
   bytes in the large one (oocc C4), function pointers 4 bytes; no long
   long and no floating-point arithmetic (cc65 has neither). _PDCLIB_NO_LLONG
   is oocc's switch for that: the 64-bit and long long parts of PDCLib's
   headers and functions are left out under it, not removed. Floating point is
   for stage CF (BRIEF.md): its parts of the library aren't built.
*/

#ifndef _PDCLIB_CONFIG_H
#define _PDCLIB_CONFIG_H _PDCLIB_CONFIG_H

/* oocc: no long long and no 64-bit integers */
#define _PDCLIB_NO_LLONG 1

/* oocc: no floating point yet (stage CF, BRIEF.md): long double, math.h and the
   floating-point parts of the library are left out under this switch.
*/
#define _PDCLIB_NO_FLOAT 1

/* oocc: cc65 passes and returns a struct by value only up to 4 bytes, so ldiv(),
   lldiv() and imaxdiv() (8 bytes) are left out under this switch, as cc65's own
   library leaves out ldiv(); _PDCLIB_print_integer() takes the quotient and the
   remainder separately.
*/
#define _PDCLIB_NO_BIG_STRUCT_VALUE 1

/* Linked statically: no visibility attributes */
#define _PDCLIB_STATIC_DEFINE 1

/* -------------------------------------------------------------------------- */
/* Misc                                                                       */
/* -------------------------------------------------------------------------- */

#define _PDCLIB_cc( x, y )     x ## y
#define _PDCLIB_concat( x, y ) _PDCLIB_cc( x, y )

#define _PDCLIB_SUCCESS 0
#define _PDCLIB_FAILURE 1    /* oocc: cc65's EXIT_FAILURE; -1 would be status 255, run816's own failure */

#define _PDCLIB_memswp( i, j, size ) \
    char tmp; \
    do { \
        tmp = *i; \
        *i++ = *j; \
        *j++ = tmp; \
    } while ( --size );

/* cc65 has no noreturn attribute that goes after the parameter list */
#define _PDCLIB_NORETURN

/* -------------------------------------------------------------------------- */
/* Symbol Visibility                                                          */
/* -------------------------------------------------------------------------- */

#define _PDCLIB_PUBLIC
#define _PDCLIB_LOCAL

/* -------------------------------------------------------------------------- */
/* Integers                                                                   */
/* -------------------------------------------------------------------------- */

#define _PDCLIB_TWOS_COMPLEMENT 1

/* Little-endian; the value is only compared with these two */
#define _PDCLIB_ENDIANESS 1234

#define _PDCLIB_MIN_CALC( max ) ( ( - max ) - 1 )

#define _PDCLIB_CHAR_BIT 8

#define _PDCLIB_SCHAR_MAX 127
#define _PDCLIB_SCHAR_MIN _PDCLIB_MIN_CALC( 127 )
#define _PDCLIB_UCHAR_MAX 255

/* cc65's char is unsigned */
#define _PDCLIB_CHAR_MAX _PDCLIB_UCHAR_MAX
#define _PDCLIB_CHAR_MIN 0

#define _PDCLIB_SHRT_MAX 32767
#define _PDCLIB_SHRT_MIN _PDCLIB_MIN_CALC( 32767 )
#define _PDCLIB_USHRT_MAX 65535u

#define _PDCLIB_INT_MAX 32767
#define _PDCLIB_INT_MIN _PDCLIB_MIN_CALC( 32767 )
#define _PDCLIB_UINT_MAX 65535u

#define _PDCLIB_LONG_MAX 2147483647L
#define _PDCLIB_LONG_MIN _PDCLIB_MIN_CALC( 2147483647L )
#define _PDCLIB_ULONG_MAX 4294967295UL

/* No long long: its limits stand for long's, for the preprocessor's
   comparisons in _PDCLIB_internal.h only (oocc).
*/
#define _PDCLIB_LLONG_MAX _PDCLIB_LONG_MAX
#define _PDCLIB_LLONG_MIN _PDCLIB_LONG_MIN
#define _PDCLIB_ULLONG_MAX _PDCLIB_ULONG_MAX

#define _PDCLIB_int_fast8_t        signed char
#define _PDCLIB_INT_FAST8_MAX      127
#define _PDCLIB_INT_FAST8_MIN      _PDCLIB_MIN_CALC( 127 )
#define _PDCLIB_uint_fast8_t       unsigned char
#define _PDCLIB_UINT_FAST8_MAX     255

#define _PDCLIB_int_least8_t       signed char
#define _PDCLIB_INT_LEAST8_MAX     127
#define _PDCLIB_INT_LEAST8_MIN     _PDCLIB_MIN_CALC( 127 )
#define _PDCLIB_uint_least8_t      unsigned char
#define _PDCLIB_UINT_LEAST8_MAX    255

#define _PDCLIB_int_fast16_t       int
#define _PDCLIB_INT_FAST16_MAX     32767
#define _PDCLIB_INT_FAST16_MIN     _PDCLIB_MIN_CALC( 32767 )
#define _PDCLIB_uint_fast16_t      unsigned int
#define _PDCLIB_UINT_FAST16_MAX    65535u

#define _PDCLIB_int_least16_t      int
#define _PDCLIB_INT_LEAST16_MAX    32767
#define _PDCLIB_INT_LEAST16_MIN    _PDCLIB_MIN_CALC( 32767 )
#define _PDCLIB_uint_least16_t     unsigned int
#define _PDCLIB_UINT_LEAST16_MAX   65535u

#define _PDCLIB_int_fast32_t       long
#define _PDCLIB_INT_FAST32_MAX     2147483647L
#define _PDCLIB_INT_FAST32_MIN     _PDCLIB_MIN_CALC( 2147483647L )
#define _PDCLIB_uint_fast32_t      unsigned long
#define _PDCLIB_UINT_FAST32_MAX    4294967295UL

#define _PDCLIB_int_least32_t      long
#define _PDCLIB_INT_LEAST32_MAX    2147483647L
#define _PDCLIB_INT_LEAST32_MIN    _PDCLIB_MIN_CALC( 2147483647L )
#define _PDCLIB_uint_least32_t     unsigned long
#define _PDCLIB_UINT_LEAST32_MAX   4294967295UL

#define _PDCLIB_int8_t   signed char
#define _PDCLIB_int16_t  int
#define _PDCLIB_int32_t  long
#define _PDCLIB_uint8_t  unsigned char
#define _PDCLIB_uint16_t unsigned int
#define _PDCLIB_uint32_t unsigned long

#define _PDCLIB_INT_LEAST8_C( c )   c
#define _PDCLIB_UINT_LEAST8_C( c )  c
#define _PDCLIB_INT_LEAST16_C( c )  c
#define _PDCLIB_UINT_LEAST16_C( c ) _PDCLIB_concat( c, u )
#define _PDCLIB_INT_LEAST32_C( c )  _PDCLIB_concat( c, L )
#define _PDCLIB_UINT_LEAST32_C( c ) _PDCLIB_concat( c, UL )

struct _PDCLIB_div_t
{
    int quot;
    int rem;
};

struct _PDCLIB_ldiv_t
{
    long int quot;
    long int rem;
};

/* -------------------------------------------------------------------------- */
/* What follows are a couple of "special" typedefs and their limits.          */
/* -------------------------------------------------------------------------- */

#define _PDCLIB_ptrdiff_t   int
#define _PDCLIB_PTRDIFF_MAX 32767
#define _PDCLIB_PTRDIFF_MIN _PDCLIB_MIN_CALC( 32767 )

#define _PDCLIB_sig_atomic_t   int
#define _PDCLIB_SIG_ATOMIC_MAX 32767
#define _PDCLIB_SIG_ATOMIC_MIN _PDCLIB_MIN_CALC( 32767 )

#define _PDCLIB_size_t   unsigned int
#define _PDCLIB_SIZE_MAX 65535u

/* cc65's wchar_t is char (L"..." is a char array and L'x' a char); PDCLib's wide functions aren't built */
#define _PDCLIB_wchar_t   char
#define _PDCLIB_WCHAR_MAX 255
#define _PDCLIB_WCHAR_MIN 0

#define _PDCLIB_wint_t   long
#define _PDCLIB_WINT_MAX 2147483647L
#define _PDCLIB_WINT_MIN _PDCLIB_MIN_CALC( 2147483647L )

#ifdef __OOCC_LARGE__
/* oocc C4(c): the large data model's data pointer is 24 bits in 4 bytes (spec/abi-65816.md 9.2), so intptr_t and
   uintptr_t are 32 bits; size_t and ptrdiff_t stay 16
*/
#define _PDCLIB_intptr_t     long
#define _PDCLIB_INTPTR_MAX   2147483647L
#define _PDCLIB_INTPTR_MIN   _PDCLIB_MIN_CALC( 2147483647L )
#define _PDCLIB_uintptr_t    unsigned long
#define _PDCLIB_UINTPTR_MAX  4294967295UL
#else
/* A data pointer is 16 bits (spec/abi-65816.md section 2) */
#define _PDCLIB_intptr_t     int
#define _PDCLIB_INTPTR_MAX   32767
#define _PDCLIB_INTPTR_MIN   _PDCLIB_MIN_CALC( 32767 )
#define _PDCLIB_uintptr_t    unsigned int
#define _PDCLIB_UINTPTR_MAX  65535u
#endif

/* The largest integer type is long (oocc) */
#define _PDCLIB_intmax_t     long
#define _PDCLIB_INTMAX_MAX   2147483647L
#define _PDCLIB_INTMAX_MIN   _PDCLIB_MIN_CALC( 2147483647L )
#define _PDCLIB_INTMAX_C( c )  _PDCLIB_concat( c, L )
#define _PDCLIB_uintmax_t    unsigned long
#define _PDCLIB_UINTMAX_MAX  4294967295UL
#define _PDCLIB_UINTMAX_C( c ) _PDCLIB_concat( c, UL )

struct _PDCLIB_imaxdiv_t
{
    _PDCLIB_intmax_t quot;
    _PDCLIB_intmax_t rem;
};

/* -------------------------------------------------------------------------- */
/* Time types, limits, constants, and paths                                   */
/* -------------------------------------------------------------------------- */

#define _PDCLIB_clock_t long
#define _PDCLIB_CLOCKS_PER_SEC 1000

/* oocc: time.h and the time functions are cc65's (libsrc/native816/time), whose
   time_t is unsigned long (1970 to 2106); PDCLib's time.h isn't used.
*/
#define _PDCLIB_time_t unsigned long
#define _PDCLIB_TIME_MAX 4294967295UL
#define _PDCLIB_TIME_MIN 0

#define _PDCLIB_EPOCH_BIAS 0L

#define _PDCLIB_TIME_UTC 1

#define _PDCLIB_TZDIR "/zoneinfo/"
#define _PDCLIB_TZDEFAULT "/localtime"

/* -------------------------------------------------------------------------- */
/* Floating Point: IEEE binary32, for stage CF; nothing here is computed yet  */
/* -------------------------------------------------------------------------- */

#define _PDCLIB_FLT_ROUNDS -1
#define _PDCLIB_FLT_EVAL_METHOD   0
#define _PDCLIB_FLT_HAS_SUBNORM   1
#define _PDCLIB_DBL_HAS_SUBNORM   1
#define _PDCLIB_LDBL_HAS_SUBNORM  1
#define _PDCLIB_FLT_RADIX         2
#define _PDCLIB_FLT_MANT_DIG      24
#define _PDCLIB_DBL_MANT_DIG      24
#define _PDCLIB_LDBL_MANT_DIG     24
#define _PDCLIB_FLT_DECIMAL_DIG   9
#define _PDCLIB_DBL_DECIMAL_DIG   9
#define _PDCLIB_LDBL_DECIMAL_DIG  9
#define _PDCLIB_DECIMAL_DIG       9
#define _PDCLIB_FLT_DIG           6
#define _PDCLIB_DBL_DIG           6
#define _PDCLIB_LDBL_DIG          6
#define _PDCLIB_FLT_MIN_EXP       (-125)
#define _PDCLIB_DBL_MIN_EXP       (-125)
#define _PDCLIB_LDBL_MIN_EXP      (-125)
#define _PDCLIB_FLT_MIN_10_EXP    (-37)
#define _PDCLIB_DBL_MIN_10_EXP    (-37)
#define _PDCLIB_LDBL_MIN_10_EXP   (-37)
#define _PDCLIB_FLT_MAX_EXP       128
#define _PDCLIB_DBL_MAX_EXP       128
#define _PDCLIB_LDBL_MAX_EXP      128
#define _PDCLIB_FLT_MAX_10_EXP    38
#define _PDCLIB_DBL_MAX_10_EXP    38
#define _PDCLIB_LDBL_MAX_10_EXP   38
#define _PDCLIB_FLT_MAX           3.40282347e+38F
#define _PDCLIB_DBL_MAX           3.40282347e+38F
#define _PDCLIB_LDBL_MAX          3.40282347e+38F
#define _PDCLIB_FLT_EPSILON       1.19209290e-07F
#define _PDCLIB_DBL_EPSILON       1.19209290e-07F
#define _PDCLIB_LDBL_EPSILON      1.19209290e-07F
#define _PDCLIB_FLT_MIN           1.17549435e-38F
#define _PDCLIB_DBL_MIN           1.17549435e-38F
#define _PDCLIB_LDBL_MIN          1.17549435e-38F
#define _PDCLIB_FLT_TRUE_MIN      1.40129846e-45F
#define _PDCLIB_DBL_TRUE_MIN      1.40129846e-45F
#define _PDCLIB_LDBL_TRUE_MIN     1.40129846e-45F
#define _PDCLIB_HUGE_VALF         _PDCLIB_FLT_MAX
#define _PDCLIB_HUGE_VAL          _PDCLIB_DBL_MAX
#define _PDCLIB_HUGE_VALL         _PDCLIB_LDBL_MAX

#define _PDCLIB_FLT_OP -

/* -------------------------------------------------------------------------- */
/* Big Integer Arithmetic                                                     */
/* -------------------------------------------------------------------------- */

#define _PDCLIB_BIGINT_DIGIT_BITS 16

/* -------------------------------------------------------------------------- */
/* Platform-dependent macros defined by the standard headers.                 */
/* -------------------------------------------------------------------------- */

#ifdef __OOCC_LARGE__
/* oocc C4(c): through unsigned long, as a 24-bit pointer converted to size_t
   is warned of (the bank lost); still a constant expression
*/
#define _PDCLIB_offsetof( type, member ) ( (size_t) (unsigned long) &( ( (type *) 0 )->member ) )
#else
#define _PDCLIB_offsetof( type, member ) ( (size_t) &( ( (type *) 0 )->member ) )
#endif

/* Variable arguments (spec/abi-65816.md section 3): every argument of a
   variadic function on the stack, the first nearest S, in slots of 2 bytes
   (char, int, data pointers) or 4 (long, function pointers), the next at the
   higher address. The stack is in bank 0, so a 16-bit pointer reaches it.
*/
#define _PDCLIB_va_round( type ) ( ( sizeof( type ) + 1 ) & ~1 )
typedef unsigned char * _PDCLIB_va_list;
#define _PDCLIB_va_arg( ap, type ) ( *(type *) ( ( (ap) += _PDCLIB_va_round( type ) ) - _PDCLIB_va_round( type ) ) )
#define _PDCLIB_va_copy( dest, src ) ( (dest) = (src), (void)0 )
#define _PDCLIB_va_end( ap ) ( (ap) = (void *)0, (void)0 )
#define _PDCLIB_va_start( ap, parmN ) ( (ap) = (unsigned char *) &parmN + _PDCLIB_va_round( parmN ), (void)0 )

/* -------------------------------------------------------------------------- */
/* OS "glue", part 1                                                          */
/* -------------------------------------------------------------------------- */

typedef int _PDCLIB_fd_t;

#define _PDCLIB_NOHANDLE ( (_PDCLIB_fd_t) -1 )

#define _PDCLIB_BUFSIZ 256

#define _PDCLIB_FOPEN_MAX 8

#define _PDCLIB_FILENAME_MAX 64

#define _PDCLIB_L_tmpnam 16

#define _PDCLIB_TMP_MAX 50

#define _PDCLIB_SEEK_SET 0
#define _PDCLIB_SEEK_CUR 1
#define _PDCLIB_SEEK_END 2

#define _PDCLIB_UNGETCBUFSIZE 1

#define _PDCLIB_ATEXIT_SLOTS 40

/* -------------------------------------------------------------------------- */
/* errno values as defined by POSIX, as the example platform has them         */
/* -------------------------------------------------------------------------- */

#define _PDCLIB_E2BIG             7
#define _PDCLIB_EACCES           13
#define _PDCLIB_EADDRINUSE       98
#define _PDCLIB_EADDRNOTAVAIL    99
#define _PDCLIB_EAFNOSUPPORT     97
#define _PDCLIB_EAGAIN           11
#define _PDCLIB_EALREADY        114
#define _PDCLIB_EBADF             9
#define _PDCLIB_EBADMSG          74
#define _PDCLIB_EBUSY            16
#define _PDCLIB_ECANCELED       125
#define _PDCLIB_ECHILD           10
#define _PDCLIB_ECONNABORTED    103
#define _PDCLIB_ECONNREFUSED    111
#define _PDCLIB_ECONNRESET      104
#define _PDCLIB_EDEADLK          35
#define _PDCLIB_EDESTADDRREQ     89
#define _PDCLIB_EDOM             33
#define _PDCLIB_EEXIST           17
#define _PDCLIB_EFAULT           14
#define _PDCLIB_EFBIG            27
#define _PDCLIB_EHOSTUNREACH    113
#define _PDCLIB_EIDRM            43
#define _PDCLIB_EILSEQ           84
#define _PDCLIB_EINPROGRESS     115
#define _PDCLIB_EINTR             4
#define _PDCLIB_EINVAL           22
#define _PDCLIB_EIO               5
#define _PDCLIB_EISCONN         106
#define _PDCLIB_EISDIR           21
#define _PDCLIB_ELOOP            40
#define _PDCLIB_EMFILE           24
#define _PDCLIB_EMLINK           31
#define _PDCLIB_EMSGSIZE         90
#define _PDCLIB_ENAMETOOLONG     36
#define _PDCLIB_ENETDOWN        100
#define _PDCLIB_ENETRESET       102
#define _PDCLIB_ENETUNREACH     101
#define _PDCLIB_ENFILE           23
#define _PDCLIB_ENOBUFS         105
#define _PDCLIB_ENODATA          61
#define _PDCLIB_ENODEV           19
#define _PDCLIB_ENOENT            2
#define _PDCLIB_ENOEXEC           8
#define _PDCLIB_ENOLCK           37
#define _PDCLIB_ENOLINK          67
#define _PDCLIB_ENOMEM           12
#define _PDCLIB_ENOMSG           42
#define _PDCLIB_ENOPROTOOPT      92
#define _PDCLIB_ENOSPC           28
#define _PDCLIB_ENOSR            63
#define _PDCLIB_ENOSTR           60
#define _PDCLIB_ENOSYS           38
#define _PDCLIB_ENOTCONN        107
#define _PDCLIB_ENOTDIR          20
#define _PDCLIB_ENOTEMPTY        39
#define _PDCLIB_ENOTRECOVERABLE 131
#define _PDCLIB_ENOTSOCK         88
#define _PDCLIB_ENOTSUP          95
#define _PDCLIB_ENOTTY           25
#define _PDCLIB_ENXIO             6
#define _PDCLIB_EOPNOTSUPP       95
#define _PDCLIB_EOVERFLOW        75
#define _PDCLIB_EOWNERDEAD      130
#define _PDCLIB_EPERM             1
#define _PDCLIB_EPIPE            32
#define _PDCLIB_EPROTO           71
#define _PDCLIB_EPROTONOSUPPORT  93
#define _PDCLIB_EPROTOTYPE       91
#define _PDCLIB_ERANGE           34
#define _PDCLIB_EROFS            30
#define _PDCLIB_ESPIPE           29
#define _PDCLIB_ESRCH             3
#define _PDCLIB_ETIME            62
#define _PDCLIB_ETIMEDOUT       110
#define _PDCLIB_ETXTBSY          26
#define _PDCLIB_EWOULDBLOCK      11
#define _PDCLIB_EXDEV            18

#define _PDCLIB_ERRNO_MAX 132

#define _PDCLIB_EUNKNOWN_TEXT (char*)"unknown error"

/* locale data isn't loaded from files here */
#define _PDCLIB_LOCALE_PATH "/locale/"
#define _PDCLIB_LOCALE_PATH_ENV PDCLIB_I18N

/* -------------------------------------------------------------------------- */
/* Threads: none                                                              */
/* -------------------------------------------------------------------------- */

#define __STDC_NO_THREADS__ 1

/* oocc: cc65's library beyond C (plans/c1e-libc.md, answer 6), declared through PDCLib's extension hooks, so
   PDCLib's headers stay as they are; each file is in include/native816/oocc.
*/
#define _PDCLIB_EXTEND_STRING_H "oocc/string.h"
#define _PDCLIB_EXTEND_STDLIB_H "oocc/stdlib.h"
#define _PDCLIB_EXTEND_CTYPE_H "oocc/ctype.h"
#define _PDCLIB_EXTEND_STDIO_H "oocc/stdio.h"

#endif
