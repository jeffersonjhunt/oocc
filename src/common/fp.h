/*****************************************************************************/
/*                                                                           */
/*                                   fp.h                                    */
/*                                                                           */
/*                          Floating point support                           */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 2008      Ullrich von Bassewitz                                       */
/*               Roemerstrasse 52                                            */
/*               D-70794 Filderstadt                                         */
/* EMail:        uz@cc65.org                                                 */
/*                                                                           */
/*                                                                           */
/* This software is provided 'as-is', without any expressed or implied       */
/* warranty.  In no event will the authors be held liable for any damages    */
/* arising from the use of this software.                                    */
/*                                                                           */
/* Permission is granted to anyone to use this software for any purpose,     */
/* including commercial applications, and to alter it and redistribute it    */
/* freely, subject to the following restrictions:                            */
/*                                                                           */
/* 1. The origin of this software must not be misrepresented; you must not   */
/*    claim that you wrote the original software. If you use this software   */
/*    in a product, an acknowledgment in the product documentation would be  */
/*    appreciated but is not required.                                       */
/* 2. Altered source versions must be plainly marked as such, and must not   */
/*    be misrepresented as being the original software.                      */
/* 3. This notice may not be removed or altered from any source              */
/*    distribution.                                                          */
/*                                                                           */
/*****************************************************************************/



/* oocc: what the compiler needs of floating point, and no more (oocc#2). The
** native back end compiles no float or double (C1), so a floating constant is
** only ever read, negated and converted to an integer, with a warning that
** prints it when the conversion loses its fraction. A Double is that constant
** in integers: a 64-bit integer part and a 64-bit fraction, its sign apart,
** made from the constant's digits (up to 19 or so are kept) as an integer,
** then scaled by its exponent. So the compiler needs no floating point of its
** own, and gives the same answers on every host, the 65816 among them. Its
** integer part is exact where cc65's host double's was not (0.3e1 is 3, not
** 3.0000000000000004), and a value of 2^63 or more isn't converted as a host
** double was.
*/



#ifndef FP_H
#define FP_H



#include <stddef.h>



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* The limbs of a Double: 16 bits each, the least significant first; four of
** fraction (units of 2^-64), then four of integer part
*/
#define FP_D_LIMBS      8
#define FP_D_FRAC       4

typedef struct Double Double;
struct Double {
    unsigned short  W[FP_D_LIMBS];  /* The magnitude, fraction then integer */
    unsigned char   Neg;            /* Negative (never for zero) */
    unsigned char   Lost;           /* Nonzero bits were lost below W[0], or above */
};

/* The size of a buffer FP_D_ToStr fills: a sign, 20 digits, a point, 6 more
** and the terminator
*/
#define FP_D_STRSIZE    32



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



size_t FP_F_Size (void);
/* Return the size of the data type float */

size_t FP_D_Size (void);
/* Return the size of the data type double */

Double FP_D_FromUIVal (unsigned long long Val);
/* An integer as a Double (oocc#123: 64 bits on every host, cc65's IValT) */

int FP_D_AddDigit (Double* Val, unsigned Digit, unsigned Base);
/* *Val, an integer, times Base plus Digit: a constant's digits, the
** fraction's too, make an integer, which FP_D_Scale then scales. Return 0 if
** it has no room for another digit: *Val is unchanged, but for noting that a
** digit other than 0 was lost.
*/

Double FP_D_Scale (Double Val, unsigned Base, int Negative, unsigned Exp);
/* Val times Base to the power Exp, or divided by it if Negative */

Double FP_D_Neg (Double Val);
/* -Val */

long long FP_D_ToIVal (Double Val);
/* Val as a long long (oocc#123: cc65's IValT), its fraction dropped (towards
** zero), its integer part taken modulo 2^64 as a cast from unsigned long long
** takes it
*/

int FP_D_IsIVal (Double Val);
/* Is Val an integer that a 64-bit long long holds exactly, as converting it to
** one and back would show?
*/

void FP_D_ToStr (char* Buf, size_t Size, Double Val);
/* Val as printf's %f writes it: its integer part, a point and six digits,
** rounded to nearest (a tie to even). Size is at least FP_D_STRSIZE.
*/



/* End of fp.h */

#endif
