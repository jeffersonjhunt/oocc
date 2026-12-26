/*****************************************************************************/
/*                                                                           */
/*                                  ival.h                                   */
/*                                                                           */
/*      oocc: the type of the compiler's integer constants (oocc#123)       */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



#ifndef IVAL_H
#define IVAL_H



/* Every compile-time integer (a constant expression's value, a token's, a
** case label's, a code generator operand) is held in IValT: 64 bits on every
** host, so that the compiler folds long long constants the same whether the
** host's long is 64 bits (Linux, macOS) or 32 (CC65.816 on OODOS, a 32-bit
** host). A value is held sign-extended if its type is signed and
** zero-extended if not, each from its type's width (LimitExprValue). The
** types are long long itself, so nothing comes from <stdint.h>, which OODOS's
** library has no 64-bit types in yet.
*/
typedef long long           IValT;      /* a compile-time integer */
typedef unsigned long long  UIValT;     /* the same, unsigned: what folding computes in */

#define IVAL_MIN    (-0x7FFFFFFFFFFFFFFFLL - 1)
#define IVAL_MAX    0x7FFFFFFFFFFFFFFFLL
#define UIVAL_MAX   0xFFFFFFFFFFFFFFFFULL
#define IVAL_BITS   64      /* their width, in bits */

/* The compiler needs 64 bits here: a host with a narrower long long can't
** build it
*/
typedef char IValIs64Bits[sizeof (IValT) == 8 ? 1 : -1];



const char* IValStr (IValT V);
/* V in decimal (common's FmtIVal), in one of a few static buffers used in
** turn, for a message that prints a value: a message may print up to four
** before the first is reused
*/

const char* UIValStr (UIValT V);
/* The same, unsigned */



/* End of ival.h */

#endif
