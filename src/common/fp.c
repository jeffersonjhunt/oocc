/*****************************************************************************/
/*                                                                           */
/*                                   fp.c                                    */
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



/* oocc: what the compiler needs of floating point, in integers (fp.h, oocc#2) */



#include <string.h>

/* common */
#include "fp.h"



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



size_t FP_F_Size (void)
/* Return the size of the data type float */
{
    return 4;
}



size_t FP_D_Size (void)
/* Return the size of the data type double */
{
    return 4;           /* NOT double's 8: cc65's double is a float */
}



static int IsZero (const Double* D, unsigned From, unsigned To)
/* Are D's limbs From to To-1 all zero? */
{
    while (From < To) {
        if (D->W[From++] != 0) {
            return 0;
        }
    }
    return 1;
}



static unsigned MulSmall (Double* D, unsigned From, unsigned M)
/* D's limbs from From up times M (at most 16); return what carries out of the
** top limb
*/
{
    unsigned long Carry = 0;
    unsigned I;
    for (I = From; I < FP_D_LIMBS; ++I) {
        Carry += (unsigned long) D->W[I] * M;
        D->W[I] = (unsigned short) (Carry & 0xFFFF);
        Carry >>= 16;
    }
    return (unsigned) Carry;
}



static unsigned DivSmall (Double* D, unsigned From, unsigned M)
/* D's limbs from From up divided by M (at most 16); return the remainder */
{
    unsigned long Rem = 0;
    unsigned I = FP_D_LIMBS;
    while (I > From) {
        --I;
        Rem = (Rem << 16) | D->W[I];
        D->W[I] = (unsigned short) (Rem / M);
        Rem %= M;
    }
    return (unsigned) Rem;
}



Double FP_D_FromUIVal (unsigned long long Val)
/* An integer as a Double (oocc#123: 64 bits on every host, cc65's IValT) */
{
    Double D;
    unsigned I;
    memset (&D, 0, sizeof (D));
    for (I = FP_D_FRAC; I < FP_D_LIMBS && Val != 0; ++I) {
        D.W[I] = (unsigned short) (Val & 0xFFFF);
        /* (two shifts: one of 16 is the whole of a 16-bit type) */
        Val = (Val >> 8) >> 8;
    }
    return D;
}



int FP_D_AddDigit (Double* Val, unsigned Digit, unsigned Base)
/* *Val, an integer, times Base plus Digit: a constant's digits, the
** fraction's too, make an integer, which FP_D_Scale then scales. Return 0 if
** it has no room for another digit: *Val is unchanged, but for noting that a
** digit other than 0 was lost.
*/
{
    Double D = *Val;
    unsigned long Carry;
    unsigned I;
    if (MulSmall (&D, FP_D_FRAC, Base) != 0 || (D.W[FP_D_LIMBS - 1] & 0x8000) != 0) {
        /* (kept below 2^63, so that the digits are all an integer) */
        if (Digit != 0) {
            Val->Lost = 1;
        }
        return 0;
    }
    Carry = Digit;
    for (I = FP_D_FRAC; I < FP_D_LIMBS && Carry != 0; ++I) {
        Carry += D.W[I];
        D.W[I] = (unsigned short) (Carry & 0xFFFF);
        Carry >>= 16;
    }
    *Val = D;
    return 1;
}



Double FP_D_Scale (Double Val, unsigned Base, int Negative, unsigned Exp)
/* Val times Base to the power Exp, or divided by it if Negative */
{
    while (Exp-- > 0) {
        if (Negative) {
            if (DivSmall (&Val, 0, Base) != 0) {
                Val.Lost = 1;
            }
        } else if (MulSmall (&Val, 0, Base) != 0) {
            Val.Lost = 1;
        }
    }
    if (IsZero (&Val, 0, FP_D_LIMBS)) {
        Val.Neg = 0;
    }
    return Val;
}



Double FP_D_Neg (Double Val)
/* -Val */
{
    if (!IsZero (&Val, 0, FP_D_LIMBS) || Val.Lost) {
        Val.Neg = !Val.Neg;
    }
    return Val;
}



long long FP_D_ToIVal (Double Val)
/* Val as a long long (oocc#123: cc65's IValT), its fraction dropped (towards
** zero), its integer part taken modulo 2^64 as a cast from unsigned long long
** takes it
*/
{
    unsigned long long V = 0;
    unsigned I = FP_D_LIMBS;
    while (I > FP_D_FRAC) {
        /* (two shifts: one of 16 is the whole of a 16-bit type) */
        V = ((V << 8) << 8) | Val.W[--I];
    }
    if (Val.Neg) {
        V = 0 - V;
    }
    return (long long) V;
}



int FP_D_IsIVal (Double Val)
/* Is Val an integer that a 64-bit long long holds exactly, as converting it to
** one and back would show?
*/
{
    return !Val.Lost && IsZero (&Val, 0, FP_D_FRAC) &&
           (Val.W[FP_D_LIMBS - 1] & 0x8000) == 0;
}



static unsigned NextDigit (Double* F)
/* F, a fraction, times 10: return the digit that leaves it */
{
    unsigned D;
    MulSmall (F, 0, 10);
    D = F->W[FP_D_FRAC];
    F->W[FP_D_FRAC] = 0;
    return D;
}



void FP_D_ToStr (char* Buf, size_t Size, Double Val)
/* Val as printf's %f writes it: its integer part, a point and six digits,
** rounded to nearest (a tie to even). Size is at least FP_D_STRSIZE.
*/
{
    Double F = Val;     /* The fraction, its digits taken out one by one */
    Double I = Val;     /* The integer part */
    char Frac[7];
    char Int[21];
    unsigned N, Next;
    int K;

    /* The fraction's six digits, then the seventh and the rest, which round them */
    memset (&F.W[FP_D_FRAC], 0, (FP_D_LIMBS - FP_D_FRAC) * sizeof (F.W[0]));
    memset (&I.W[0], 0, FP_D_FRAC * sizeof (I.W[0]));
    for (K = 0; K < 6; ++K) {
        Frac[K] = (char) ('0' + NextDigit (&F));
    }
    Frac[6] = '\0';
    Next = NextDigit (&F);
    if (Next > 5 ||
        (Next == 5 && (!IsZero (&F, 0, FP_D_FRAC) || Val.Lost || (Frac[5] - '0') % 2 != 0))) {
        /* Round up: a carry out of the fraction goes to the integer part */
        for (K = 5; K >= 0 && Frac[K] == '9'; --K) {
            Frac[K] = '0';
        }
        if (K >= 0) {
            ++Frac[K];
        } else {
            unsigned L = FP_D_FRAC;
            while (L < FP_D_LIMBS && ++I.W[L] == 0) {
                ++L;
            }
        }
    }

    /* The integer part's digits, from the last */
    N = sizeof (Int);
    Int[--N] = '\0';
    do {
        Int[--N] = (char) ('0' + DivSmall (&I, FP_D_FRAC, 10));
    } while (N > 0 && !IsZero (&I, FP_D_FRAC, FP_D_LIMBS));

    if (Size > 0) {
        Buf[0] = '\0';
        if (Val.Neg) {
            strncat (Buf, "-", Size - 1);
        }
        strncat (Buf, Int + N, Size - 1 - strlen (Buf));
        strncat (Buf, ".", Size - 1 - strlen (Buf));
        strncat (Buf, Frac, Size - 1 - strlen (Buf));
    }
}
