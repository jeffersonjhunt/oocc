/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* Internal PDCLib configuration <_OOCLIB_config.h>
   oocc: the native 65816 back end (cc65), spec/abi-65816.md.

   Written for oocc from PDCLib's "example" platform configuration
   (platform/example/include/pdclib/_PDCLIB_config.h, PDCLib 38b588d), which
   is in the public domain (CC0). This is an altered version.

   The model: char 8 bits (unsigned, as cc65 has it), short and int 16, long
   32, long long 64 (oocc#123); data pointers 16 bits (bank 0) in the small
   data model and 24 bits in 4 bytes in the large one (oocc C4), function
   pointers 4 bytes; no floating-point arithmetic. intmax_t is long long
   (oocc#216, design D2), but the library's 32-bit paths (%d and %ld, strtol,
   atoi) compute in _OOCLIB_xmax_t, long, as they did when intmax_t was long:
   the 64-bit conversions are modules of their own, linked only by a program
   that passes a long long to a variadic or unprototyped function (printf's
   and scanf's hooks) or calls a long long function. Floating point is for
   stage CF (BRIEF.md): its parts of the library aren't built.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#ifndef _OOCLIB_CONFIG_H
#define _OOCLIB_CONFIG_H _OOCLIB_CONFIG_H

/* oocc#216: a file's offset (fpos_t's, and the system layer's seek) stays 32
   bits, as before long long: the FILE structure and every stdio module are as
   they were. (_OOCLIB_NO_LLONG, which left long long out of the library, is
   gone.)
*/
#define _OOCLIB_FILE_OFFSET32 1

/* oocc: no floating point yet (stage CF, BRIEF.md): long double, math.h and the
   floating-point parts of the library are left out under this switch.
*/
#define _OOCLIB_NO_FLOAT 1

/* oocc: cc65 passed and returned a struct by value only up to 4 bytes, so
   _OOCLIB_print_integer() takes the quotient and the remainder separately
   under this switch. Since 1.5 a struct of any size is passed: lldiv() and
   imaxdiv() (16 bytes, oocc#216) and ldiv() (8 bytes, oocc#210) are built, and
   the 32-bit printing stays as it is.
*/
#define _OOCLIB_NO_BIG_STRUCT_VALUE 1

/* Linked statically: no visibility attributes */
#define _OOCLIB_STATIC_DEFINE 1

/* -------------------------------------------------------------------------- */
/* Misc                                                                       */
/* -------------------------------------------------------------------------- */

#define _OOCLIB_cc( x, y )     x ## y
#define _OOCLIB_concat( x, y ) _OOCLIB_cc( x, y )

#define _OOCLIB_SUCCESS 0
#define _OOCLIB_FAILURE 1    /* oocc: cc65's EXIT_FAILURE; -1 would be status 255, run816's own failure */

#define _OOCLIB_memswp( i, j, size ) \
    char tmp; \
    do { \
        tmp = *i; \
        *i++ = *j; \
        *j++ = tmp; \
    } while ( --size );

/* cc65 has no noreturn attribute that goes after the parameter list */
#define _OOCLIB_NORETURN

/* -------------------------------------------------------------------------- */
/* Symbol Visibility                                                          */
/* -------------------------------------------------------------------------- */

#define _OOCLIB_PUBLIC
#define _OOCLIB_LOCAL

/* -------------------------------------------------------------------------- */
/* Integers                                                                   */
/* -------------------------------------------------------------------------- */

#define _OOCLIB_TWOS_COMPLEMENT 1

/* Little-endian; the value is only compared with these two */
#define _OOCLIB_ENDIANESS 1234

#define _OOCLIB_MIN_CALC( max ) ( ( - max ) - 1 )

#define _OOCLIB_CHAR_BIT 8

#define _OOCLIB_SCHAR_MAX 127
#define _OOCLIB_SCHAR_MIN _OOCLIB_MIN_CALC( 127 )
#define _OOCLIB_UCHAR_MAX 255

/* cc65's char is unsigned */
#define _OOCLIB_CHAR_MAX _OOCLIB_UCHAR_MAX
#define _OOCLIB_CHAR_MIN 0

#define _OOCLIB_SHRT_MAX 32767
#define _OOCLIB_SHRT_MIN _OOCLIB_MIN_CALC( 32767 )
#define _OOCLIB_USHRT_MAX 65535u

#define _OOCLIB_INT_MAX 32767
#define _OOCLIB_INT_MIN _OOCLIB_MIN_CALC( 32767 )
#define _OOCLIB_UINT_MAX 65535u

#define _OOCLIB_LONG_MAX 2147483647L
#define _OOCLIB_LONG_MIN _OOCLIB_MIN_CALC( 2147483647L )
#define _OOCLIB_ULONG_MAX 4294967295UL

/* oocc#123: long long is 64 bits (spec/abi-65816.md section 2), its limits
   written with no LL suffix (a hexadecimal constant takes the first type it
   fits), so that they read the same under C89.
*/
#define _OOCLIB_LLONG_MAX 0x7FFFFFFFFFFFFFFF
#define _OOCLIB_LLONG_MIN ( -_OOCLIB_LLONG_MAX - 1 )
#define _OOCLIB_ULLONG_MAX 0xFFFFFFFFFFFFFFFFU

#define _OOCLIB_int_fast8_t        signed char
#define _OOCLIB_INT_FAST8_MAX      127
#define _OOCLIB_INT_FAST8_MIN      _OOCLIB_MIN_CALC( 127 )
#define _OOCLIB_uint_fast8_t       unsigned char
#define _OOCLIB_UINT_FAST8_MAX     255

#define _OOCLIB_int_least8_t       signed char
#define _OOCLIB_INT_LEAST8_MAX     127
#define _OOCLIB_INT_LEAST8_MIN     _OOCLIB_MIN_CALC( 127 )
#define _OOCLIB_uint_least8_t      unsigned char
#define _OOCLIB_UINT_LEAST8_MAX    255

#define _OOCLIB_int_fast16_t       int
#define _OOCLIB_INT_FAST16_MAX     32767
#define _OOCLIB_INT_FAST16_MIN     _OOCLIB_MIN_CALC( 32767 )
#define _OOCLIB_uint_fast16_t      unsigned int
#define _OOCLIB_UINT_FAST16_MAX    65535u

#define _OOCLIB_int_least16_t      int
#define _OOCLIB_INT_LEAST16_MAX    32767
#define _OOCLIB_INT_LEAST16_MIN    _OOCLIB_MIN_CALC( 32767 )
#define _OOCLIB_uint_least16_t     unsigned int
#define _OOCLIB_UINT_LEAST16_MAX   65535u

#define _OOCLIB_int_fast32_t       long
#define _OOCLIB_INT_FAST32_MAX     2147483647L
#define _OOCLIB_INT_FAST32_MIN     _OOCLIB_MIN_CALC( 2147483647L )
#define _OOCLIB_uint_fast32_t      unsigned long
#define _OOCLIB_UINT_FAST32_MAX    4294967295UL

#define _OOCLIB_int_least32_t      long
#define _OOCLIB_INT_LEAST32_MAX    2147483647L
#define _OOCLIB_INT_LEAST32_MIN    _OOCLIB_MIN_CALC( 2147483647L )
#define _OOCLIB_uint_least32_t     unsigned long
#define _OOCLIB_UINT_LEAST32_MAX   4294967295UL

/* oocc#216: the 64-bit types, long long */
#define _OOCLIB_int_fast64_t       long long
#define _OOCLIB_INT_FAST64_MAX     _OOCLIB_LLONG_MAX
#define _OOCLIB_INT_FAST64_MIN     _OOCLIB_LLONG_MIN
#define _OOCLIB_uint_fast64_t      unsigned long long
#define _OOCLIB_UINT_FAST64_MAX    _OOCLIB_ULLONG_MAX

#define _OOCLIB_int_least64_t      long long
#define _OOCLIB_INT_LEAST64_MAX    _OOCLIB_LLONG_MAX
#define _OOCLIB_INT_LEAST64_MIN    _OOCLIB_LLONG_MIN
#define _OOCLIB_uint_least64_t     unsigned long long
#define _OOCLIB_UINT_LEAST64_MAX   _OOCLIB_ULLONG_MAX

#define _OOCLIB_int8_t   signed char
#define _OOCLIB_int16_t  int
#define _OOCLIB_int32_t  long
#define _OOCLIB_int64_t  long long
#define _OOCLIB_uint8_t  unsigned char
#define _OOCLIB_uint16_t unsigned int
#define _OOCLIB_uint32_t unsigned long
#define _OOCLIB_uint64_t unsigned long long

#define _OOCLIB_INT_LEAST8_C( c )   c
#define _OOCLIB_UINT_LEAST8_C( c )  c
#define _OOCLIB_INT_LEAST16_C( c )  c
#define _OOCLIB_UINT_LEAST16_C( c ) _OOCLIB_concat( c, u )
#define _OOCLIB_INT_LEAST32_C( c )  _OOCLIB_concat( c, L )
#define _OOCLIB_UINT_LEAST32_C( c ) _OOCLIB_concat( c, UL )
#define _OOCLIB_INT_LEAST64_C( c )  _OOCLIB_concat( c, LL )
#define _OOCLIB_UINT_LEAST64_C( c ) _OOCLIB_concat( c, ULL )

struct _OOCLIB_div_t
{
    int quot;
    int rem;
};

struct _OOCLIB_ldiv_t
{
    long int quot;
    long int rem;
};

struct _OOCLIB_lldiv_t
{
    long long int quot;
    long long int rem;
};

/* -------------------------------------------------------------------------- */
/* What follows are a couple of "special" typedefs and their limits.          */
/* -------------------------------------------------------------------------- */

#define _OOCLIB_ptrdiff_t   int
#define _OOCLIB_PTRDIFF_MAX 32767
#define _OOCLIB_PTRDIFF_MIN _OOCLIB_MIN_CALC( 32767 )

#define _OOCLIB_sig_atomic_t   int
#define _OOCLIB_SIG_ATOMIC_MAX 32767
#define _OOCLIB_SIG_ATOMIC_MIN _OOCLIB_MIN_CALC( 32767 )

#define _OOCLIB_size_t   unsigned int
#define _OOCLIB_SIZE_MAX 65535u

/* cc65's wchar_t is char (L"..." is a char array and L'x' a char); PDCLib's wide functions aren't built */
#define _OOCLIB_wchar_t   char
#define _OOCLIB_WCHAR_MAX 255
#define _OOCLIB_WCHAR_MIN 0

#define _OOCLIB_wint_t   long
#define _OOCLIB_WINT_MAX 2147483647L
#define _OOCLIB_WINT_MIN _OOCLIB_MIN_CALC( 2147483647L )

#ifdef __OOCC_LARGE__
/* oocc C4(c): the large data model's data pointer is 24 bits in 4 bytes (spec/abi-65816.md 9.2), so intptr_t and
   uintptr_t are 32 bits; size_t and ptrdiff_t stay 16
*/
#define _OOCLIB_intptr_t     long
#define _OOCLIB_INTPTR_MAX   2147483647L
#define _OOCLIB_INTPTR_MIN   _OOCLIB_MIN_CALC( 2147483647L )
#define _OOCLIB_uintptr_t    unsigned long
#define _OOCLIB_UINTPTR_MAX  4294967295UL
#else
/* A data pointer is 16 bits (spec/abi-65816.md section 2) */
#define _OOCLIB_intptr_t     int
#define _OOCLIB_INTPTR_MAX   32767
#define _OOCLIB_INTPTR_MIN   _OOCLIB_MIN_CALC( 32767 )
#define _OOCLIB_uintptr_t    unsigned int
#define _OOCLIB_UINTPTR_MAX  65535u
#endif

/* The largest integer type is long long (oocc#216, design D2: C99 wants
   intmax_t to hold every signed type; it was long before)
*/
#define _OOCLIB_intmax_t     long long
#define _OOCLIB_INTMAX_MAX   _OOCLIB_LLONG_MAX
#define _OOCLIB_INTMAX_MIN   _OOCLIB_LLONG_MIN
#define _OOCLIB_INTMAX_C( c )  _OOCLIB_concat( c, LL )
#define _OOCLIB_uintmax_t    unsigned long long
#define _OOCLIB_UINTMAX_MAX  _OOCLIB_ULLONG_MAX
#define _OOCLIB_UINTMAX_C( c ) _OOCLIB_concat( c, ULL )

/* oocc#216: what the 32-bit paths compute in (printf's %d and %ld, scanf's,
   strtol's and atoi's), the widest type before long long; the 64-bit
   conversions are in modules of their own
*/
#define _OOCLIB_xmax_t       long
#define _OOCLIB_uxmax_t      unsigned long

struct _OOCLIB_imaxdiv_t
{
    _OOCLIB_intmax_t quot;
    _OOCLIB_intmax_t rem;
};

/* -------------------------------------------------------------------------- */
/* Time types, limits, constants, and paths                                   */
/* -------------------------------------------------------------------------- */

#define _OOCLIB_clock_t long
#define _OOCLIB_CLOCKS_PER_SEC 1000

/* oocc: time.h and the time functions are cc65's (libsrc/time), whose
   time_t is unsigned long (1970 to 2106); PDCLib's time.h isn't used.
*/
#define _OOCLIB_time_t unsigned long
#define _OOCLIB_TIME_MAX 4294967295UL
#define _OOCLIB_TIME_MIN 0

#define _OOCLIB_EPOCH_BIAS 0L

#define _OOCLIB_TIME_UTC 1

#define _OOCLIB_TZDIR "/zoneinfo/"
#define _OOCLIB_TZDEFAULT "/localtime"

/* -------------------------------------------------------------------------- */
/* Floating Point: IEEE binary32, for stage CF; nothing here is computed yet  */
/* -------------------------------------------------------------------------- */

#define _OOCLIB_FLT_ROUNDS -1
#define _OOCLIB_FLT_EVAL_METHOD   0
#define _OOCLIB_FLT_HAS_SUBNORM   1
#define _OOCLIB_DBL_HAS_SUBNORM   1
#define _OOCLIB_LDBL_HAS_SUBNORM  1
#define _OOCLIB_FLT_RADIX         2
#define _OOCLIB_FLT_MANT_DIG      24
#define _OOCLIB_DBL_MANT_DIG      24
#define _OOCLIB_LDBL_MANT_DIG     24
#define _OOCLIB_FLT_DECIMAL_DIG   9
#define _OOCLIB_DBL_DECIMAL_DIG   9
#define _OOCLIB_LDBL_DECIMAL_DIG  9
#define _OOCLIB_DECIMAL_DIG       9
#define _OOCLIB_FLT_DIG           6
#define _OOCLIB_DBL_DIG           6
#define _OOCLIB_LDBL_DIG          6
#define _OOCLIB_FLT_MIN_EXP       (-125)
#define _OOCLIB_DBL_MIN_EXP       (-125)
#define _OOCLIB_LDBL_MIN_EXP      (-125)
#define _OOCLIB_FLT_MIN_10_EXP    (-37)
#define _OOCLIB_DBL_MIN_10_EXP    (-37)
#define _OOCLIB_LDBL_MIN_10_EXP   (-37)
#define _OOCLIB_FLT_MAX_EXP       128
#define _OOCLIB_DBL_MAX_EXP       128
#define _OOCLIB_LDBL_MAX_EXP      128
#define _OOCLIB_FLT_MAX_10_EXP    38
#define _OOCLIB_DBL_MAX_10_EXP    38
#define _OOCLIB_LDBL_MAX_10_EXP   38
#define _OOCLIB_FLT_MAX           3.40282347e+38F
#define _OOCLIB_DBL_MAX           3.40282347e+38F
#define _OOCLIB_LDBL_MAX          3.40282347e+38F
#define _OOCLIB_FLT_EPSILON       1.19209290e-07F
#define _OOCLIB_DBL_EPSILON       1.19209290e-07F
#define _OOCLIB_LDBL_EPSILON      1.19209290e-07F
#define _OOCLIB_FLT_MIN           1.17549435e-38F
#define _OOCLIB_DBL_MIN           1.17549435e-38F
#define _OOCLIB_LDBL_MIN          1.17549435e-38F
#define _OOCLIB_FLT_TRUE_MIN      1.40129846e-45F
#define _OOCLIB_DBL_TRUE_MIN      1.40129846e-45F
#define _OOCLIB_LDBL_TRUE_MIN     1.40129846e-45F
#define _OOCLIB_HUGE_VALF         _OOCLIB_FLT_MAX
#define _OOCLIB_HUGE_VAL          _OOCLIB_DBL_MAX
#define _OOCLIB_HUGE_VALL         _OOCLIB_LDBL_MAX

#define _OOCLIB_FLT_OP -

/* -------------------------------------------------------------------------- */
/* Big Integer Arithmetic                                                     */
/* -------------------------------------------------------------------------- */

#define _OOCLIB_BIGINT_DIGIT_BITS 16

/* -------------------------------------------------------------------------- */
/* Platform-dependent macros defined by the standard headers.                 */
/* -------------------------------------------------------------------------- */

#ifdef __OOCC_LARGE__
/* oocc C4(c): through unsigned long, as a 24-bit pointer converted to size_t
   is warned of (the bank lost); still a constant expression
*/
#define _OOCLIB_offsetof( type, member ) ( (size_t) (unsigned long) &( ( (type *) 0 )->member ) )
#else
#define _OOCLIB_offsetof( type, member ) ( (size_t) &( ( (type *) 0 )->member ) )
#endif

/* Variable arguments (spec/abi-65816.md section 3): every argument of a
   variadic function on the stack, the first nearest S, in slots of 2 bytes
   (char, int, data pointers) or 4 (long, function pointers), the next at the
   higher address. The stack is in bank 0, so a 16-bit pointer reaches it.
*/
#define _OOCLIB_va_round( type ) ( ( sizeof( type ) + 1 ) & ~1 )
typedef unsigned char * _OOCLIB_va_list;
#define _OOCLIB_va_arg( ap, type ) ( *(type *) ( ( (ap) += _OOCLIB_va_round( type ) ) - _OOCLIB_va_round( type ) ) )
#define _OOCLIB_va_copy( dest, src ) ( (dest) = (src), (void)0 )
#define _OOCLIB_va_end( ap ) ( (ap) = (void *)0, (void)0 )
#define _OOCLIB_va_start( ap, parmN ) ( (ap) = (unsigned char *) &parmN + _OOCLIB_va_round( parmN ), (void)0 )

/* -------------------------------------------------------------------------- */
/* OS "glue", part 1                                                          */
/* -------------------------------------------------------------------------- */

typedef int _OOCLIB_fd_t;

#define _OOCLIB_NOHANDLE ( (_OOCLIB_fd_t) -1 )

#define _OOCLIB_BUFSIZ 256

/* oocc: the buffer fopen(), freopen() and tmpfile() give a stream on a file,
   which is fully buffered (fopen.c), from the heap: 2 KB, so that a program
   writing a line at a time makes one OODOS write each 2 KB rather than one a
   line (each FS_WRITE costs about the same whatever its size). BUFSIZ stays
   256: the standard streams' buffers are static, and a program's BUFSIZ arrays
   are often on its stack, 4 KB by default under OODOS. If 2 KB can't be had,
   the stream gets BUFSIZ (_OOCLIB_init_file_t.c).
*/
#define _OOCLIB_FILEBUFSIZ 2048

#define _OOCLIB_FOPEN_MAX 8

#define _OOCLIB_FILENAME_MAX 64

#define _OOCLIB_L_tmpnam 16

#define _OOCLIB_TMP_MAX 50

#define _OOCLIB_SEEK_SET 0
#define _OOCLIB_SEEK_CUR 1
#define _OOCLIB_SEEK_END 2

#define _OOCLIB_UNGETCBUFSIZE 1

#define _OOCLIB_ATEXIT_SLOTS 40

/* -------------------------------------------------------------------------- */
/* errno values as defined by POSIX, as the example platform has them         */
/* -------------------------------------------------------------------------- */

#define _OOCLIB_E2BIG             7
#define _OOCLIB_EACCES           13
#define _OOCLIB_EADDRINUSE       98
#define _OOCLIB_EADDRNOTAVAIL    99
#define _OOCLIB_EAFNOSUPPORT     97
#define _OOCLIB_EAGAIN           11
#define _OOCLIB_EALREADY        114
#define _OOCLIB_EBADF             9
#define _OOCLIB_EBADMSG          74
#define _OOCLIB_EBUSY            16
#define _OOCLIB_ECANCELED       125
#define _OOCLIB_ECHILD           10
#define _OOCLIB_ECONNABORTED    103
#define _OOCLIB_ECONNREFUSED    111
#define _OOCLIB_ECONNRESET      104
#define _OOCLIB_EDEADLK          35
#define _OOCLIB_EDESTADDRREQ     89
#define _OOCLIB_EDOM             33
#define _OOCLIB_EEXIST           17
#define _OOCLIB_EFAULT           14
#define _OOCLIB_EFBIG            27
#define _OOCLIB_EHOSTUNREACH    113
#define _OOCLIB_EIDRM            43
#define _OOCLIB_EILSEQ           84
#define _OOCLIB_EINPROGRESS     115
#define _OOCLIB_EINTR             4
#define _OOCLIB_EINVAL           22
#define _OOCLIB_EIO               5
#define _OOCLIB_EISCONN         106
#define _OOCLIB_EISDIR           21
#define _OOCLIB_ELOOP            40
#define _OOCLIB_EMFILE           24
#define _OOCLIB_EMLINK           31
#define _OOCLIB_EMSGSIZE         90
#define _OOCLIB_ENAMETOOLONG     36
#define _OOCLIB_ENETDOWN        100
#define _OOCLIB_ENETRESET       102
#define _OOCLIB_ENETUNREACH     101
#define _OOCLIB_ENFILE           23
#define _OOCLIB_ENOBUFS         105
#define _OOCLIB_ENODATA          61
#define _OOCLIB_ENODEV           19
#define _OOCLIB_ENOENT            2
#define _OOCLIB_ENOEXEC           8
#define _OOCLIB_ENOLCK           37
#define _OOCLIB_ENOLINK          67
#define _OOCLIB_ENOMEM           12
#define _OOCLIB_ENOMSG           42
#define _OOCLIB_ENOPROTOOPT      92
#define _OOCLIB_ENOSPC           28
#define _OOCLIB_ENOSR            63
#define _OOCLIB_ENOSTR           60
#define _OOCLIB_ENOSYS           38
#define _OOCLIB_ENOTCONN        107
#define _OOCLIB_ENOTDIR          20
#define _OOCLIB_ENOTEMPTY        39
#define _OOCLIB_ENOTRECOVERABLE 131
#define _OOCLIB_ENOTSOCK         88
#define _OOCLIB_ENOTSUP          95
#define _OOCLIB_ENOTTY           25
#define _OOCLIB_ENXIO             6
#define _OOCLIB_EOPNOTSUPP       95
#define _OOCLIB_EOVERFLOW        75
#define _OOCLIB_EOWNERDEAD      130
#define _OOCLIB_EPERM             1
#define _OOCLIB_EPIPE            32
#define _OOCLIB_EPROTO           71
#define _OOCLIB_EPROTONOSUPPORT  93
#define _OOCLIB_EPROTOTYPE       91
#define _OOCLIB_ERANGE           34
#define _OOCLIB_EROFS            30
#define _OOCLIB_ESPIPE           29
#define _OOCLIB_ESRCH             3
#define _OOCLIB_ETIME            62
#define _OOCLIB_ETIMEDOUT       110
#define _OOCLIB_ETXTBSY          26
#define _OOCLIB_EWOULDBLOCK      11
#define _OOCLIB_EXDEV            18

#define _OOCLIB_ERRNO_MAX 132

#define _OOCLIB_EUNKNOWN_TEXT (char*)"unknown error"

/* locale data isn't loaded from files here */
#define _OOCLIB_LOCALE_PATH "/locale/"
#define _OOCLIB_LOCALE_PATH_ENV OOCLIB_I18N

/* -------------------------------------------------------------------------- */
/* Threads: OODOS 2.17's, for cl65 -t oodos (oocc#254); none elsewhere         */
/* -------------------------------------------------------------------------- */

/* oocc: <threads.h> is OODOS's alone (its threads, TH_START to TH_WAKE, OODOS
   2.17). run816 and the OO-2's monitor have no threads, so the macro stays
   there. The library's objects shared by every LARGE library are built without
   __OODOS__; those with lock points are built again for oodos.lib with it
   (libsrc/Makefile's OODOS_LOCKED).
*/
#ifndef __OODOS__
#define __STDC_NO_THREADS__ 1
#endif

/* oocc: cc65's library beyond C (plans/c1e-libc.md, answer 6), declared through PDCLib's extension hooks, so
   PDCLib's headers stay as they are; each file is in include/oocc.
*/
#define _OOCLIB_EXTEND_STRING_H "oocc/string.h"
#define _OOCLIB_EXTEND_STDLIB_H "oocc/stdlib.h"
#define _OOCLIB_EXTEND_CTYPE_H "oocc/ctype.h"
#define _OOCLIB_EXTEND_STDIO_H "oocc/stdio.h"

#endif
