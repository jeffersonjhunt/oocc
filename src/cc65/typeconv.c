/*****************************************************************************/
/*                                                                           */
/*                                typeconv.c                                 */
/*                                                                           */
/*                          Handle type conversions                          */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 2002-2008 Ullrich von Bassewitz                                       */
/*               Roemerstrasse 52                                            */
/*               D-70794 Filderstadt                                         */
/* EMail:        uz@cc65.org                                                 */
/*                                                                           */
/*                                                                           */
/* Altered for oocc by Jefferson J Hunt @ OOE, 2026.                         */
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



/* common */
#include "shift.h"

/* cc65 */
#include "codegen.h"
#include "datatype.h"
#include "declare.h"
#include "error.h"
#include "global.h"
#include "expr.h"
#include "funcdesc.h"
#include "initdata.h"
#include "loadexpr.h"
#include "port32.h"
#include "typecmp.h"
#include "objcclass.h"
#include "typeconv.h"



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



static int FuncDataPtrMix (const ExprDesc* Expr, const Type* NewType)
/* oocc: natively a function's address is 24 bits and a data pointer 16 (bank
** 0), so neither converts to the other, explicitly or not; a null pointer
** constant does (the owner's answer to C1(d)'s question 1). A long holds
** either. Report the error and return true for such a conversion; warn of a
** function pointer narrowed to an integer that can't hold it.
*/
{
    const Type* OldType = Expr->Type;
    int OldFunc, NewFunc;
    if (ED_IsNullPtrConstant (Expr)) {
        return 0;
    }
    OldFunc = IsTypeFunc (OldType) || IsTypeFuncPtr (OldType);
    NewFunc = IsTypeFuncPtr (NewType);
    if ((OldFunc && IsClassPtr (NewType) && !NewFunc) ||
        (NewFunc && IsClassPtr (OldType) && !OldFunc)) {
        Error ("Natively, a function pointer and a data pointer can't be converted to each other");
        return 1;
    }
    /* oocc C1(e2), the owner's answer 2 there: to an integer narrower than 24
    ** bits it is legal C, but the bank is lost, so a call through the value
    ** converted back goes astray: a warning, not an error
    */
    if (IsBoolTarget (NewType)) {
        /* oocc#176: made 0 or 1, the whole pointer tested: nothing is lost */
    } else if (OldFunc && IsClassInt (NewType) && SizeOf (NewType) < 3) {
        Warning ("Natively, a function pointer is 24 bits: converting it to '%s' loses its bank",
                 GetFullTypeName (NewType));
    } else if (DataModelLarge && IsClassPtr (OldType) && IsClassInt (NewType) && SizeOf (NewType) < 3) {
        /* oocc: so is a data pointer in the large data model
        ** (spec/abi-65816.md 9.5)
        */
        Warning ("In the large data model, a data pointer is 24 bits: converting it to '%s' loses its bank",
                 GetFullTypeName (NewType));
    } else if (IsFarPtr (OldType) && IsClassInt (NewType) && SizeOf (NewType) < 3) {
        /* oocc 1.5: and a far one in MEDIUM (9.10) */
        Warning ("A far pointer is 24 bits: converting it to '%s' loses its bank",
                 GetFullTypeName (NewType));
    }
    return 0;
}



static int FarToNear (const Type* OldType, const Type* NewType)
/* oocc 1.5: true if a far data pointer (or the address of a __far array) is
** made a near one, in MEDIUM (spec/abi-65816.md 9.10)
*/
{
    return IsFarPtr (OldType) && IsClassPtr (NewType) && !IsTypeFuncPtr (NewType) &&
           !IsFarPtr (NewType);
}



static int FarNearChange (const Type* OldType, const Type* NewType)
/* oocc 1.5: true if a data pointer is made far from near or near from far,
** in MEDIUM: its size changes (spec/abi-65816.md 9.10)
*/
{
    return IsClassPtr (OldType) && !IsTypeFuncPtr (OldType) && !IsTypeFunc (OldType) &&
           IsClassPtr (NewType) && !IsTypeFuncPtr (NewType) &&
           IsFarPtr (OldType) != IsFarPtr (NewType);
}



static int FarNearMix (const ExprDesc* Expr, const Type* NewType, int Explicit)
/* oocc 1.5: a far pointer made a near one, in MEDIUM, is an error unless it
** is cast, and the cast warns that the bank is lost (spec/abi-65816.md 9.10).
** Return true after the error.
*/
{
    if (!FarToNear (Expr->Type, NewType)) {
        return 0;
    }
    if (!Explicit) {
        TypeCompatibilityDiagnostic (NewType, Expr->Type, 1,
            "A far pointer can't be made a near one without a cast: converting to '%s' from '%s'");
        return 1;
    }
    TypeCompatibilityDiagnostic (NewType, Expr->Type, 0,
        "Casting to near '%s' from far '%s' loses the bank");
    return 0;
}



static int IntToFarPtr (const Type* OldType, const Type* NewType)
/* oocc: true for an integer made a data pointer in the large data model,
** which spec/abi-65816.md 9.5 defines: from 16 bits or less, the value's low
** 16 bits in bank 0 (as the small model has it); from 32, its low 24 bits
** (byte 3 cleared). A function pointer can't be made from an integer here.
*/
{
    return (DataModelLarge || IsFarPtr (NewType)) && IsClassInt (OldType) && IsClassPtr (NewType) &&
           !IsTypeFuncPtr (NewType) && !IsTypeBitField (OldType);
}



static void FarPtrFromInt (unsigned OldBits, const Type* OldType)
/* oocc: the integer in the primary (of OldType and OldBits) made a data
** pointer in the large data model, by IntToFarPtr's rule
*/
{
    if (OldBits <= 16) {
        g_typecast (CF_LONG | CF_UNSIGNED, CG_TypeOf (OldType) | CF_UNSIGNED);
    } else {
        if (OldBits > 32) {
            /* oocc#123: a long long's low 24 bits, byte 3 cleared (9.5) */
            g_typecast (CF_LONG | CF_UNSIGNED, CG_TypeOf (OldType) | CF_UNSIGNED);
        }
        g_and (CF_LONG | CF_UNSIGNED | CF_CONST, 0x00FFFFFFUL);
    }
}



static int ToBool (ExprDesc* Expr)
/* oocc#176: Expr converted to _Bool (C99 6.3.1.2): 0 if it compares equal
** to 0, else 1. A constant is folded, an object's or a function's address
** is 1; a value already 0 or 1 (a _Bool's, a comparison's, "!", "&&", "||")
** costs nothing; any other is tested in the primary. Return false, leaving
** Expr, for a value that isn't a scalar of integer or pointer type, or is a
** float's at run time (there is no floating point arithmetic).
*/
{
    const Type* OldType = Expr->Type;

    if (ED_IsConstAbs (Expr)) {
        if (IsClassFloat (OldType)) {
            unsigned I;
            long NonZero = Expr->V.FVal.Lost != 0;
            for (I = 0; I < FP_D_LIMBS; ++I) {
                NonZero |= Expr->V.FVal.W[I] != 0;
            }
            Expr->IVal = NonZero;
        } else {
            Expr->IVal = (Expr->IVal != 0);
        }
        Expr->Flags &= ~(E_MASK_LOC | E_ADDRESS_OF);
        Expr->Flags |= E_LOC_NONE;
        return 1;
    }
    if (ED_IsEntityAddr (Expr)) {
        /* An object's or a function's address is never null; code already
        ** made for it (its side effects) stays
        */
        Expr->Flags &= ~(E_MASK_LOC | E_MASK_RTYPE | E_ADDRESS_OF | E_DATA_BANK | E_OBJ_BANK | E_INT_OFFS);
        Expr->Flags |= E_LOC_NONE | E_RTYPE_RVAL;
        Expr->Sym  = 0;
        Expr->Name = 0;
        Expr->IVal = 1;
        return 1;
    }
    if (!IsClassInt (OldType) && !IsClassPtr (OldType)) {
        return 0;
    }
    if (IsTypeBool (OldType) && !IsTypeBitField (OldType)) {
        /* A _Bool's value is 0 or 1 already: loaded as it is */
        return 1;
    }
    if (IsBoolTarget (OldType) || ED_IsZeroOne (Expr)) {
        /* A _Bool bit-field's, loaded (its one bit), or a value in the
        ** primary that is 0 or 1
        */
        LoadExpr (CF_NONE, Expr);
        ED_FinalizeRValLoad (Expr);
        ED_MarkZeroOne (Expr);
        return 1;
    }
    LoadExpr (CF_NONE, Expr);
    g_tobool (CG_TypeOf (OldType));
    ED_FinalizeRValLoad (Expr);
    ED_MarkZeroOne (Expr);
    return 1;
}



static void DoConversion (ExprDesc* Expr, const Type* NewType, int Explicit)
/* Emit code to convert the given expression to a new type. */
{
    const Type* OldType;
    unsigned    OldBits;
    unsigned    NewBits;


    /* Remember the old type */
    OldType = Expr->Type;

    /* If we're converting to void, we're done. Note: This does also cover a
    ** conversion void -> void.
    */
    if (IsTypeVoid (NewType)) {
        ED_MarkExprAsRVal (Expr);     /* Never an lvalue */
        goto ExitPoint;
    }

    /* Don't allow casts from void to something else. */
    if (IsTypeVoid (OldType)) {
        Error ("Cannot convert from 'void' to something else");
        goto ExitPoint;
    }

    /* oocc#176: to _Bool, or a bit-field declared _Bool, the value != 0 */
    if (IsBoolTarget (NewType) && ToBool (Expr)) {
        if (IsTypeBitField (NewType)) {
            /* As below: the field's value, stored by the caller */
            NewType = GetUnderlyingType (NewType);
        }
        goto ExitPoint;
    }

    /* Get the sizes of the types. Since we've excluded void types, checking
    ** for known sizes makes sense here.
    */
    if (IsTypeBitField (OldType)) {
        OldBits = OldType->A.B.Width;
    } else {
        OldBits = CheckedSizeOf (OldType) * CHAR_BITS;
    }

    /* If the new type is a bit-field, we use its underlying type instead */
    if (IsTypeBitField (NewType)) {
        NewType = GetUnderlyingType (NewType);
    }
    NewBits = CheckedSizeOf (NewType) * CHAR_BITS;

    /* lvalue? */
    if (IntToFarPtr (OldType, NewType) && !ED_IsConstAbs (Expr) &&
        !(OldBits > 16 && ED_IsQuasiConstAddr (Expr))) {

        /* oocc: an integer made a data pointer in the large data model,
        ** converted even from a long (its byte 3 is cleared), but for an
        ** object's address made a long, which is 24 bits already and may be
        ** a static initialiser's ((char *) (long) buf)
        */
        LoadExpr (CF_NONE, Expr);
        FarPtrFromInt (OldBits, OldType);
        ED_FinalizeRValLoad (Expr);

    } else if (ED_IsLVal (Expr)) {

        /* We have an lvalue. If the new size is smaller than the old one,
        ** we don't need to do anything. The compiler will generate code
        ** to load only the portion of the value that is actually needed.
        ** This works only on a little endian architecture, but that's
        ** what we support.
        ** If both sizes are equal, do also leave the value alone.
        ** If the new size is larger, we must convert the value.
        ** oocc#151: but a volatile object is read whole, then narrowed: C
        ** counts the read as an access to all of it, and a device register
        ** may latch or clear when its high part is read.
        */
        if (NewBits > OldBits ||
            (NewBits < OldBits && IsQualVolatile (OldType) && !IsTypeBitField (OldType))) {
            /* Load the value into the primary */
            LoadExpr (CF_NONE, Expr);

            /* Emit typecast code */
            g_typecast (CG_TypeOf (NewType), CG_TypeOf (OldType));

            /* Value is now in primary and an rvalue */
            ED_FinalizeRValLoad (Expr);
        }

    } else if (ED_IsConstAbs (Expr)) {

        /* A cast of a constant numeric value to another type. Be sure
        ** to handle sign extension correctly.
        */

        /* If this is a floating point constant, convert to integer,
        ** and warn if precision is discarded.
        */
        if (IsClassFloat (OldType) && IsClassInt (NewType)) {
            IValT IVal = FP_D_ToIVal (Expr->V.FVal);
            if (!FP_D_IsIVal (Expr->V.FVal) && !Explicit) {
                /* (oocc: the constant printed as %f prints it, common/fp.h) */
                char Buf[FP_D_STRSIZE];
                FP_D_ToStr (Buf, sizeof (Buf), Expr->V.FVal);
                Warning ("Floating point constant (%s) converted to integer loses precision (%s)", Buf,
                         IValStr (IVal));
            }
            Expr->IVal = IVal;
        }

        /* Check if the new datatype will have a smaller range. If it
        ** has a larger range, things are OK, since the value is
        ** internally already represented by a long. oocc#123: but for a
        ** wider unsigned integer type: a negative value is held
        ** sign-extended through 64 bits, and an unsigned type's must be
        ** zero-extended from its own width, so it is cut to the new width
        ** too ((unsigned long) -1 is 0xFFFFFFFF, which (unsigned long
        ** long) then keeps). With 32-bit holders upstream's cut to 32 bits
        ** did this for unsigned long, the widest type then.
        */
        if (NewBits < 64 &&
            (NewBits <= OldBits || (IsClassInt (NewType) && IsSignUnsigned (NewType)))) {
            /* (oocc#123: to 64 bits nothing is cut. The cut and the sign
            ** extension are done in UIValT, 64 bits on every host, design
            ** revision 3's R2-3: NewBits is under 64, so neither shift is
            ** of the whole width)
            */
            IValT OldVal = Expr->IVal;
            UIValT V = (UIValT) Expr->IVal & (UIVAL_MAX >> (64 - NewBits));

            /* If the new type is signed, sign extend the value */
            if (IsSignSigned (NewType) && (V & ((UIValT) 1 << (NewBits - 1))) != 0) {
                V |= UIVAL_MAX << NewBits;
            }
            Expr->IVal = (IValT) V;

            /* (a conversion to a wider type isn't an overflow) */
            if (NewBits <= OldBits && (OldVal != Expr->IVal) && IS_Get (&WarnConstOverflow) && !Explicit) {
                Warning ("Implicit conversion of constant overflows %d-bit destination", NewBits);
            }
        }

        /* oocc: an integer constant made a data pointer in the large data
        ** model: 16 bits zero-extended, or 32 cut to 24
        */
        if (IntToFarPtr (OldType, NewType)) {
            Expr->IVal &= (OldBits <= 16)? 0xFFFFLL : 0xFFFFFFLL;
        }

        /* Do the integer constant <-> absolute address conversion if necessary */
        if (IsClassPtr (NewType)) {
            Expr->Flags &= ~E_MASK_LOC;
            Expr->Flags |= E_LOC_ABS | E_ADDRESS_OF;
        } else if (IsClassInt (NewType)) {
            Expr->Flags &= ~(E_MASK_LOC | E_ADDRESS_OF);
            Expr->Flags |= E_LOC_NONE;
        }

    } else if (IsFarPtr (NewType) && FarNearChange (OldType, NewType) &&
               ED_IsAddrExpr (Expr) &&
               (ED_GetLoc (Expr) == E_LOC_GLOBAL || ED_GetLoc (Expr) == E_LOC_STATIC ||
                ED_GetLoc (Expr) == E_LOC_LITERAL)) {

        /* oocc 1.5: a static object's address made far, in MEDIUM: the
        ** same, its bank the object's, 0 (spec/abi-65816.md 9.10), loaded
        ** as 24 bits where it is used, and a constant still for an
        ** initialiser
        */

    } else {

        /* The value is not a constant. If the sizes of the types are
        ** not equal, add conversion code. Be sure to convert chars
        ** correctly.
        */
        if (OldBits != NewBits) {

            /* Load the value into the primary */
            LoadExpr (CF_NONE, Expr);

            /* Emit typecast code. */
            g_typecast (CG_TypeOf (NewType), CG_TypeOf (OldType));

            /* Value is now an rvalue in the primary */
            ED_FinalizeRValLoad (Expr);
        }
    }

ExitPoint:
    /* The expression has always the new type */
    ReplaceType (Expr, NewType);
}



void TypeConversion (ExprDesc* Expr, const Type* NewType)
/* Do an automatic conversion of the given expression to the new type. Output
** warnings or errors where this automatic conversion is suspicious or
** impossible.
*/
{
#if 0
    /* Debugging */
    printf ("Expr:\n=======================================\n");
    PrintExprDesc (stdout, Expr);
    printf ("Type:\n=======================================\n");
    PrintType (stdout, NewType);
    printf ("\n");
    PrintRawType (stdout, NewType);
#endif
    /* First, do some type checking */
    typecmp_t Result    = TYPECMP_INITIALIZER;
    int HasError        = 0;
    const char* Msg     = 0;
    const Type* OldType = Expr->Type;

    if (FuncDataPtrMix (Expr, NewType)) {
        ReplaceType (Expr, NewType);
        return;
    }

    /* oocc 1.5: a far pointer made a near one needs a cast */
    if (FarNearMix (Expr, PtrConversion (NewType), 0)) {
        ReplaceType (Expr, NewType);
        return;
    }


    /* If one of the sides is of type void, it is an error */
    if (IsTypeVoid (NewType) || IsTypeVoid (OldType)) {
        HasError = 1;
    }

    /* If both types are the same, no conversion is needed */
    Result = TypeCmp (NewType, OldType);
    if (Result.C < TC_IDENTICAL && (IsTypeArray (OldType) || IsTypeFunc (OldType))) {
        /* If Expr is an array or a function, convert it to a pointer */
        Expr->Type = PtrConversion (Expr->Type);
        /* Recompare */
        Result = TypeCmp (NewType, Expr->Type);
    }

    /* Check for conversion problems */
    if (IsClassInt (NewType)) {

        /* Handle conversions to int type */
        if (IsClassPtr (Expr->Type)) {
            /* (oocc#176: C converts a pointer to _Bool without a cast) */
            if (!IsBoolTarget (NewType)) {
                Warning ("Converting pointer to integer without a cast");
            }
        } else if (!IsClassInt (Expr->Type) && !IsClassFloat (Expr->Type)) {
            HasError = 1;
        }
    } else if (IsClassFloat (NewType)) {
        if (!IsClassFloat (Expr->Type) && !IsClassInt (Expr->Type)) {
            HasError = 1;
        }
    } else if (IsClassPtr (NewType)) {

        /* Handle conversions to pointer type */
        if (IsClassPtr (Expr->Type)) {

            /* Implicit pointer-to-pointer conversion is valid, if:
            **   - both point to the same types, or
            **   - the rhs pointer is a void pointer, or
            **   - the lhs pointer is a void pointer.
            ** Note: We additionally allow converting function pointers to and from
            **       void pointers, just with warnings.
            */
            if (ObjCPtrConvertible (NewType, Expr->Type)) {
                /* oocc#186: an Objective-C object pointer: id and Class to
                ** and from any, a class's to its superclass's
                */
            } else if (Result.C == TC_PTR_SIGN_DIFF) {
                /* Specific warning for pointer signedness difference */
                if (IS_Get (&WarnPointerSign)) {
                    TypeCompatibilityDiagnostic (NewType, Expr->Type,
                        0, "Pointer conversion to '%s' from '%s' changes pointer signedness");
                }
            } else if ((Result.C <= TC_PTR_INCOMPATIBLE ||
                 (Result.F & TCF_INCOMPATIBLE_QUAL) != 0)) {
                /* Incompatible pointee types or qualifiers */
                if (IS_Get (&WarnPointerTypes)) {
                    TypeCompatibilityDiagnostic (NewType, Expr->Type,
                        0, "Incompatible pointer conversion to '%s' from '%s'");
                }
            }

            if ((Result.F & TCF_PTR_QUAL_DIFF) != 0 && !ObjCPtrConvertible (NewType, Expr->Type)) {
                /* Discarding qualifiers is a bad thing and we always warn */
                TypeCompatibilityDiagnostic (NewType, Expr->Type,
                    0, "Pointer conversion to '%s' from '%s' discards qualifiers");
            }

        } else if (IsClassInt (Expr->Type)) {
            /* Int to pointer conversion is valid only for constant zero */
            if (!ED_IsConstAbsInt (Expr) || Expr->IVal != 0) {
                Warning ("Converting integer to pointer without a cast");
            }
        } else {
            HasError = 1;
        }

    } else if (Result.C < TC_IDENTICAL) {
         /* Invalid automatic conversion */
         HasError = 1;
    }

    /* Set default diagnostic message */
    if (Msg == 0) {
        Msg = "Converting to '%s' from '%s'";
    }

    if (HasError) {
        TypeCompatibilityDiagnostic (NewType, OldType, 1, Msg);
    } else {
        /* Both types must be complete */
        if (!IsIncompleteESUType (NewType) && !IsIncompleteESUType (Expr->Type)) {
            /* oocc#120: what a port from a 32-bit machine may get wrong */
            unsigned OldMark = P32Get (Expr);
            P32Implicit (Expr, NewType);

            /* Do the actual conversion */
            DoConversion (Expr, NewType, 0);
            P32Converted (Expr, OldMark);
        } else {
            /* We should have already generated error elsewhere so that we
            ** could just silently fail here to avoid excess errors, but to
            ** be safe, we must ensure that we do have errors.
            */
            if (IsIncompleteESUType (NewType)) {
                Error ("Conversion to incomplete type '%s'", GetFullTypeName (NewType));
            } else {
                Error ("Conversion from incomplete type '%s'", GetFullTypeName (Expr->Type));
            }
        }
    }
}



void TypeCast (ExprDesc* Expr)
/* Handle an explicit cast. */
{
    Type        NewType[MAXTYPELEN];
    const Type* OldType;
    unsigned    OldMark;
    int         WasConst;
    IValT       OldVal;

    /* Read the type enclosed in parentheses */
    ParseType (NewType);

    /* oocc#122: '{' after it begins a compound literal, not a cast: the
    ** object, an lvalue, with its postfix operators
    */
    if (CurTok.Tok == TOK_LCURLY) {
        ParseCompoundLiteral (NewType, Expr);
        PostfixOps (Expr);
        return;
    }

    /* Read the expression we have to cast */
    hie10 (Expr);

    /* oocc#120: what it was, for port32's marks */
    OldType  = Expr->Type;
    OldMark  = P32Get (Expr);
    WasConst = ED_IsConstAbs (Expr);
    OldVal   = Expr->IVal;

    /* Only allow casts to arithmetic, pointer or void types */
    if (IsCastType (NewType)) {
        if (!IsIncompleteESUType (NewType)) {
            /* Convert functions and arrays to "pointer to" object */
            Expr->Type = PtrConversion (Expr->Type);

            if (FuncDataPtrMix (Expr, NewType)) {
                ReplaceType (Expr, NewType);
            } else if (FarNearChange (Expr->Type, NewType)) {
                /* oocc 1.5: near to far or far to near, in MEDIUM: the
                ** size changes (spec/abi-65816.md 9.10)
                */
                FarNearMix (Expr, NewType, 1);
                DoConversion (Expr, NewType, 1);
            } else if (TypeCmp (NewType, Expr->Type).C >= TC_PTR_INCOMPATIBLE) {
                /* If the new type has the same underlying presentation, just
                ** use it to replace the old one.
                */
                ReplaceType (Expr, NewType);
            } else if (IsCastType (Expr->Type)) {
                /* Convert the value. The result has always the new type */
                DoConversion (Expr, NewType, 1);
            } else {
                TypeCompatibilityDiagnostic (NewType, Expr->Type, 1,
                    "Cast to incompatible type '%s' from '%s'");
            }
        } else {
            Error ("Cast to incomplete type '%s'",
                   GetFullTypeName (NewType));
        }
    } else {
        Error ("Arithmetic or pointer type expected but %s is used",
               GetBasicTypeName (NewType));
    }

    /* If the new type is void, the cast expression can have no effects */
    if (IsTypeVoid (NewType)) {
        Expr->Flags |= E_EVAL_MAYBE_UNUSED;
    }

    /* oocc#120: a cast makes a new value; a 32-bit one made a 16-bit int is
    ** marked, for port32 to warn if it is widened again
    */
    P32Cast (Expr, OldType, OldMark, WasConst, OldVal);

    /* The result is always an rvalue */
    ED_MarkExprAsRVal (Expr);
}



static void ComposeFuncParamList (const FuncDesc* F1, const FuncDesc* F2)
/* Compose two function symbol tables regarding function parameters into F1 */
{
    /* Get the symbol tables */
    const SymTable* Tab1 = F1->SymTab;
    const SymTable* Tab2 = F2->SymTab;

    /* Compose the parameter lists */
    SymEntry* Sym1 = Tab1->SymHead;
    SymEntry* Sym2 = Tab2->SymHead;

    /* Sanity check */
    CHECK ((F1->Flags & FD_EMPTY) == 0 && (F2->Flags & FD_EMPTY) == 0);

    /* Compose the fields */
    while (Sym1 && (Sym1->Flags & SC_PARAM) && Sym2 && (Sym2->Flags & SC_PARAM)) {

        /* Get the symbol types */
        const Type* Type1 = Sym1->Type;
        const Type* Type2 = Sym2->Type;

        /* If either of both functions is old style, apply the default
        ** promotions to the parameter type.
        */
        if (F1->Flags & FD_OLDSTYLE) {
            if (IsClassInt (Type1)) {
                Type1 = IntPromotion (Type1);
            }
        }
        if (F2->Flags & FD_OLDSTYLE) {
            if (IsClassInt (Type2)) {
                Type2 = IntPromotion (Type2);
            }
        }

        /* When we compose two function parameter lists with any FD_OLDSTYLE
        ** flags set, we are either refining the declaration of the function
        ** with its definition seen, or determining the result type of a
        ** ternary operation. In either case, we can just replace the types
        ** with the promoted ones since the original types of the parameters
        ** only matters inside the function definition.
        */
        if (Type1 != Sym1->Type) {
            Sym1->Type = TypeDup (Type1);
        }

        /* Compose this field */
        TypeComposition (Sym1->Type, Type2);

        /* Get the pointers to the next fields */
        Sym1 = Sym1->NextSym;
        Sym2 = Sym2->NextSym;
    }
}



void TypeComposition (Type* lhs, const Type* rhs)
/* Recursively compose two types into lhs. The two types must have compatible
** type or this fails with a critical check.
*/
{
    /* Compose two types */
    while (lhs->C != T_END) {

        /* Check if the end of the type string is reached */
        if (rhs->C == T_END) {
            break;
        }

        /* Check for sanity */
        CHECK (GetUnderlyingTypeCode (lhs) == GetUnderlyingTypeCode (rhs));

        /* Check for special type elements */
        if (IsTypeFunc (lhs)) {
            /* Compose the function descriptors */
            FuncDesc* F1 = GetFuncDesc (lhs);
            FuncDesc* F2 = GetFuncDesc (rhs);

            /* If F1 has an empty parameter list (which does also mean, it is
            ** not a function definition, because the flag is reset in this
            ** case), its declaration is replaced by the other declaration. If
            ** neither of the parameter lists is empty, we have to compose them
            ** as well as other attributes.
            */
            if ((F1->Flags & FD_EMPTY) == FD_EMPTY) {
                if ((F2->Flags & FD_EMPTY) == 0) {
                    /* Copy the parameters and flags */
                    TypeCopy (lhs, rhs);
                    F1->Flags = F2->Flags;
                }
            } else if ((F2->Flags & FD_EMPTY) == 0) {
                /* Compose the parameter lists */
                ComposeFuncParamList (F1, F2);
                /* Prefer non-old-style */
                if ((F2->Flags & FD_OLDSTYLE) == 0) {
                    F1->Flags &= ~FD_OLDSTYLE;
                }
            }
        } else if (IsTypeArray (lhs)) {
            /* Check member count */
            long LeftCount  = GetElementCount (lhs);
            long RightCount = GetElementCount (rhs);

            /* Set composite type if it is requested */
            if (LeftCount != UNSPECIFIED) {
                SetElementCount (lhs, LeftCount);
            } else if (RightCount != UNSPECIFIED) {
                SetElementCount (lhs, RightCount);
            }
        }

        /* Next type string element */
        ++lhs;
        ++rhs;
    }
}
