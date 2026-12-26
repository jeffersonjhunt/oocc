/*****************************************************************************/
/*                                                                           */
/*                                 port32.c                                  */
/*                                                                           */
/*      oocc: warnings for code ported from 32-bit machines (oocc#120)       */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



/* Code written for a machine whose int is 32 bits is correct C under oocc,
** whose int is 16, and means something else: a long stored in an int loses
** its high bits, a product of two ints wraps before it is widened to a long.
** The warnings here, the group "port32" (-W +port32, off by default: code
** written for the 65816 means its 16-bit ints), find the four kinds:
**
**   - a 32-bit integer converted implicitly to a narrower one (an assignment,
**     an argument, a return value, an initialiser), where bits may be lost;
**   - * << + - done in a 16-bit int or unsigned, an operand not a constant,
**     whose result is then converted to a 32-bit type;
**   - a cast of a 32-bit value to a 16-bit int or unsigned, whose result (or
**     arithmetic on it) is then converted to a 32-bit type;
**   - a compound assignment into a narrower integer of a 32-bit value;
**
** and a fifth, from DOOM's requirement C5 (oocc#175): a value of a wider type
** stored into an enum that is one byte (an assignment, a compound one, an
** argument, a return value, an initialiser). An enum is a byte here where its
** values fit, an int on a 32-bit machine, so the store keeps only the low
** byte. --int-enums makes every enum an int, and so this one silent.
**
** The same for long long (oocc#211): the second and third warn when the value
** is converted to a long long as to a long, and arithmetic done in a 32-bit
** long is marked as a 16-bit int's is, and warned of when converted to a long
** long; a long long converted implicitly, or compound-assigned, into any
** narrower integer (a long, an int, a short or a char) warns as the first and
** fourth, but not into a _Bool, which keeps no bits. The 32-bit long's kind
** is a general check, not a port difference: a long is 32 bits on a 32-bit
** machine too, and its arithmetic wraps there as here (the review, R211-5).
** A cast of the marked result, or a ?: around it, hides the second kind, at
** 16 and 32 bits alike (R211-3).
**
** The second and third are found by marks on the ExprDesc (port32.h): the
** operator that makes the value sets them, every other operation clears them,
** and a conversion to 32 bits reads them.
**
** The first and fourth leave out a value that fits, by the bits it needs, as
** clang's -Wconversion does (its value range): a constant's, those of a
** narrower type widened, and what &, %, / and >> by a constant leave of their
** operands (x & 0xFF needs 8, a long's >> 23 needs 9); + - * | ^ need as many
** as the wider operand, and anything else all its type's.
*/



/* cc65 */
#include "error.h"
#include "port32.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* The operators of P32_ARITH, by the index in ExprDesc.Port32Op */
static const char* const OpNames[] = { "?", "*", "<<", "+", "-" };

/* P32Get's value: the marks, the operator, and the bits the value needs */
#define MARKS(M)        ((M) & 0xFFU)
#define OPOF(M)         (((M) >> 8) & 0xFFU)
#define WIDTH(M)        (((M) >> 16) & 0xFFU)
#define NONNEG(M)       (((M) >> 24) & 1U)
#define HASWIDTH(M)     (((M) >> 25) & 1U)  /* an integer's: WIDTH may be 0, a 0's */



/*****************************************************************************/
/*                             Helper functions                              */
/*****************************************************************************/



static unsigned IntBytes (const Type* T)
/* The size of an integer type, 0 for any other */
{
    if (T == 0 || !IsClassInt (T)) {
        return 0;
    }
    if (IsTypeBitField (T)) {
        T = GetUnderlyingType (T);
    }
    return SizeOf (T);
}



static unsigned TypeBits (const Type* T)
/* The bits of an integer type's values, a bit-field's width; 0 for any other */
{
    if (T == 0 || !IsClassInt (T)) {
        return 0;
    }
    if (IsTypeBitField (T)) {
        return T->A.B.Width;
    }
    return SizeOf (T) * 8;
}



static int IsByteEnum (const Type* T)
/* oocc#175: T is an enum one byte wide (not with --int-enums) */
{
    return T != 0 && IsTypeEnum (T) && SizeOf (T) == 1;
}



static IValT CutTo (IValT Val, const Type* T, unsigned Bytes)
/* Val as an integer of type T, Bytes wide (at most 4), holds it (oocc#123:
** in UIValT, so that a sign extends through 64 bits on every host)
*/
{
    UIValT V = (UIValT) Val & (0xFFFFFFFFULL >> (32 - Bytes * 8));
    if (IsSignSigned (T) && (V & ((UIValT) 1 << (Bytes * 8 - 1))) != 0) {
        V |= ~(0xFFFFFFFFULL >> (32 - Bytes * 8));
    }
    return (IValT) V;
}



static int IsHighULL (const ExprDesc* Expr)
/* oocc#211 (R211-4): Expr is a constant unsigned long long of 2^63 or more,
** which IValT holds as a negative number
*/
{
    return ED_IsConstAbs (Expr) && IntBytes (Expr->Type) == 8 &&
           IsSignUnsigned (Expr->Type) && Expr->IVal < 0;
}



static unsigned ValueBits (IValT Val)
/* The bits a constant needs: a negative one's with its sign (oocc#211: counted
** up to 64, for a long long's; oocc#123: in IValT, so that 1 << 31 is no
** overflow on any host)
*/
{
    unsigned Bits = 0;
    if (Val < 0) {
        /* -1 needs 1, -128 needs 8 */
        while (Bits < 63 && Val < -((IValT) 1 << Bits)) {
            ++Bits;
        }
        return Bits + 1;
    }
    while (Bits < 64 && (UIValT) Val >= ((UIValT) 1 << Bits)) {
        ++Bits;
    }
    return Bits;
}



static void SetRange (ExprDesc* Expr, unsigned Width, int NonNeg)
/* Expr's value needs Width bits, and is never negative if NonNeg */
{
    unsigned Bits = TypeBits (Expr->Type);
    if (Bits == 0) {
        return;
    }
    Expr->Port32     |= P32_RANGE;
    Expr->Port32     &= ~P32_NONNEG;
    if (NonNeg) {
        Expr->Port32 |= P32_NONNEG;
    }
    Expr->Port32Width = (unsigned char) (Width < Bits? Width : Bits);
}



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



unsigned P32Get (const ExprDesc* Expr)
/* The expression's marks, with its operator, for the functions below */
{
    unsigned Marks = (Expr->Port32 & (P32_ARITH | P32_NARROWED | P32_FROM64)) | ((unsigned) Expr->Port32Op << 8);
    unsigned Width;
    unsigned NonNeg;

    if (!IsClassInt (Expr->Type)) {
        return Marks;
    }
    if (IsHighULL (Expr)) {
        /* oocc#211: an unsigned 2^63 or more needs all 64 */
        Width  = 64;
        NonNeg = 1;
    } else if (ED_IsConstAbs (Expr)) {
        Width  = ValueBits (Expr->IVal);
        NonNeg = Expr->IVal >= 0;
    } else if (ED_IsZeroOne (Expr)) {
        /* oocc#175: a comparison, !, && or || (oocc#176's mark): 0 or 1 */
        Width  = 1;
        NonNeg = 1;
    } else if ((Expr->Port32 & P32_RANGE) != 0) {
        Width  = Expr->Port32Width;
        NonNeg = (Expr->Port32 & P32_NONNEG) != 0;
    } else {
        Width  = TypeBits (Expr->Type);
        NonNeg = IsSignUnsigned (Expr->Type);
    }
    return Marks | (Width << 16) | (NonNeg << 24) | (1U << 25);
}



void P32Widen (const Type* T, unsigned Mark, const Type* NewType)
/* A value of type T with the marks Mark is converted to NewType: warn
** (port32) if the value is marked and NewType is 32 bits or more and wider
** than T (oocc#211: a long long, from 32 bits as from 16)
*/
{
    unsigned Bytes    = IntBytes (T);
    unsigned NewBytes = IntBytes (NewType);

    if ((MARKS (Mark) & (P32_ARITH | P32_NARROWED)) == 0 || !IS_Get (&WarnPort32) ||
        Bytes == 0 || Bytes > 4 || NewBytes < 4 || NewBytes <= Bytes) {
        return;
    }
    if ((MARKS (Mark) & P32_NARROWED) != 0) {
        Warning ("A %u-bit value cast to 16-bit '%s', then widened to '%s': its high bits are lost",
                 (MARKS (Mark) & P32_FROM64) != 0? 64 : 32, GetFullTypeName (T), GetFullTypeName (NewType));
    } else {
        unsigned Op = OPOF (Mark);
        Warning ("'%s' done in %u-bit '%s', then widened to '%s'",
                 OpNames[Op < sizeof (OpNames) / sizeof (OpNames[0])? Op : 0],
                 Bytes * 8, GetFullTypeName (T), GetFullTypeName (NewType));
    }
}



void P32Pair (const Type* LT, unsigned LMark, const Type* RT, unsigned RMark)
/* The operands of a binary operator are converted to their common type: warn
** as P32Widen for each
*/
{
    if (IntBytes (LT) != 0 && IntBytes (RT) != 0 &&
        (MARKS (LMark | RMark) & (P32_ARITH | P32_NARROWED)) != 0) {
        const Type* Common = ArithmeticConvert (LT, RT);
        P32Widen (LT, LMark, Common);
        P32Widen (RT, RMark, Common);
    }
}



void P32Result (ExprDesc* Expr, token_t Tok, const Type* LT, unsigned LMark, const ExprDesc* Right)
/* Set the marks of Expr, the result of the binary operator Tok on a left
** operand of type LT with the marks LMark, and Right
*/
{
    unsigned char Op = 0;
    unsigned      RMark = P32Get (Right);
    unsigned      LW = WIDTH (LMark), RW = WIDTH (RMark);
    int           LN = NONNEG (LMark), RN = NONNEG (RMark);
    int           RConst = ED_IsConstAbs (Right) && (Right->IVal > 0 || IsHighULL (Right));
    UIValT        RVal = (UIValT) Right->IVal;
    unsigned      Log2;

    Expr->Port32      = 0;
    Expr->Port32Op    = 0;
    Expr->Port32Width = 0;

    /* Integer operations only (a pointer's aren't these) */
    if (IntBytes (LT) == 0 || IntBytes (Right->Type) == 0 || IntBytes (Expr->Type) == 0) {
        return;
    }

    switch (Tok) {
        case TOK_STAR:  Op = 1; break;
        case TOK_SHL:   Op = 2; break;
        case TOK_PLUS:  Op = 3; break;
        case TOK_MINUS: Op = 4; break;
        default:        break;
    }

    /* Arithmetic done in 16 bits */
    if (Op != 0 && IntBytes (Expr->Type) == 4) {
        /* oocc#211: or in 32, suspect when widened to a long long (a narrowed
        ** operand was warned of where it was widened to the long)
        */
        if (!ED_IsConstAbs (Expr)) {
            Expr->Port32   = P32_ARITH;
            Expr->Port32Op = Op;
        }
    } else if (Op != 0 && IntBytes (Expr->Type) == 2) {
        if (((LMark | RMark) & P32_NARROWED) != 0) {
            /* Arithmetic on a narrowed value is as narrowed: (unsigned) x * 9 */
            Expr->Port32 = (unsigned char) (P32_NARROWED | ((LMark | RMark) & P32_FROM64));
        } else if (!ED_IsConstAbs (Expr)) {
            /* A constant result is const-overflow's, which sees the value */
            Expr->Port32   = P32_ARITH;
            Expr->Port32Op = Op;
        }
    }

    /* The bits the result needs */
    switch (Tok) {
        case TOK_AND:
            /* A non-negative operand bounds it */
            if (LN && RN) {
                SetRange (Expr, LW < RW? LW : RW, 1);
            } else if (LN || RN) {
                SetRange (Expr, LN? LW : RW, 1);
            } else {
                SetRange (Expr, LW > RW? LW : RW, 0);
            }
            break;
        case TOK_MOD:
            /* As clang's: the narrower operand's */
            SetRange (Expr, LW < RW? LW : RW, LN || RN);
            break;
        case TOK_SHR:
            if (RConst) {
                SetRange (Expr, RVal >= LW? !LN : LW - (unsigned) RVal, LN);
            } else {
                SetRange (Expr, LW, LN);
            }
            break;
        case TOK_DIV:
            if (RConst) {
                for (Log2 = 0; Log2 < 63 && (RVal >> (Log2 + 1)) != 0; ++Log2) {
                }
                SetRange (Expr, Log2 >= LW? !LN : LW - Log2, LN);
            } else {
                SetRange (Expr, LW, LN && RN);
            }
            break;
        case TOK_STAR:
        case TOK_PLUS:
        case TOK_MINUS:
        case TOK_OR:
        case TOK_XOR:
            /* As clang's: the wider operand's */
            SetRange (Expr, LW > RW? LW : RW, LN && RN);
            break;
        default:
            /* << and the rest: all the type's */
            break;
    }
}



void P32Implicit (const ExprDesc* Expr, const Type* NewType)
/* An implicit conversion of Expr to NewType (an assignment, an argument, a
** return value, an initialiser): warn (port32) if a 32-bit integer is made a
** narrower int, unsigned or enum and bits may be lost, or if a marked value
** is widened
*/
{
    unsigned Mark;
    unsigned OldBytes;
    unsigned NewBytes;

    if (!IS_Get (&WarnPort32)) {
        return;
    }

    Mark = P32Get (Expr);
    P32Widen (Expr->Type, Mark, NewType);

    OldBytes = IntBytes (Expr->Type);
    NewBytes = IntBytes (NewType);
    if (OldBytes == 2 && IsByteEnum (NewType)) {
        /* oocc#175: a 16-bit value into a one-byte enum (a 32-bit one is
        ** below, as into any narrower enum)
        */
        if (ED_IsConstAbs (Expr)) {
            IValT NewVal = CutTo (Expr->IVal, NewType, 1);
            if (NewVal != Expr->IVal && !IS_Get (&WarnConstOverflow)) {
                Warning ("Converting %s to 8-bit '%s' changes it to %s",
                         IValStr (Expr->IVal), GetFullTypeName (NewType), IValStr (NewVal));
            }
        } else if (WIDTH (Mark) > 8) {
            Warning ("Converting 16-bit '%s' to 8-bit '%s' may lose bits",
                     GetFullTypeName (Expr->Type), GetFullTypeName (NewType));
        }
        return;
    }
    if ((OldBytes != 4 && OldBytes != 8) || NewBytes == 0 || NewBytes >= OldBytes) {
        /* Not narrowing, or a sign change alone */
        return;
    }
    if (IsTypeBool (NewType)) {
        /* oocc#211 (R211-1): a _Bool keeps whether the value is 0, no bits */
        return;
    }
    if (OldBytes == 4 && !IsRankInt (NewType) && !IsTypeEnum (NewType)) {
        /* A char or a short is as narrow on a 32-bit machine (oocc#211: a
        ** long long into any narrower integer may lose bits)
        */
        return;
    }
    if (ED_IsConstAbs (Expr)) {
        IValT NewVal = CutTo (Expr->IVal, NewType, NewBytes);
        if (IsHighULL (Expr)) {
            /* oocc#211 (R211-4): 2^63 or more fits nothing narrower */
            if (!IS_Get (&WarnConstOverflow)) {
                Warning ("Converting %s to %u-bit '%s' changes it to %s",
                         UIValStr ((UIValT) Expr->IVal), NewBytes * 8, GetFullTypeName (NewType), IValStr (NewVal));
            }
        } else if (NewVal != Expr->IVal && !IS_Get (&WarnConstOverflow)) {
            /* (const-overflow, when on, says so itself) */
            Warning ("Converting %s to %u-bit '%s' changes it to %s",
                     IValStr (Expr->IVal), NewBytes * 8, GetFullTypeName (NewType), IValStr (NewVal));
        }
    } else if (WIDTH (Mark) > TypeBits (NewType)) {
        /* (else the value fits) */
        Warning ("Converting %u-bit '%s' to %u-bit '%s' may lose bits",
                 OldBytes * 8, GetFullTypeName (Expr->Type), NewBytes * 8, GetFullTypeName (NewType));
    }
}



void P32Converted (ExprDesc* Expr, unsigned OldMark)
/* Expr has just been converted, implicitly, from a value with the marks
** OldMark: it is a new value, whose bits are no more than its old ones
*/
{
    Expr->Port32      = 0;
    Expr->Port32Op    = 0;
    Expr->Port32Width = 0;
    if (WIDTH (OldMark) != 0 || NONNEG (OldMark)) {
        SetRange (Expr, WIDTH (OldMark), NONNEG (OldMark));
    }
}



void P32Cast (ExprDesc* Expr, const Type* OldType, unsigned OldMark, int WasConst, IValT OldVal)
/* Expr has just been cast from OldType (its marks OldMark, its value OldVal if
** WasConst): mark it if a 32-bit value was made a 16-bit int, else clear its
** marks
*/
{
    P32Converted (Expr, IntBytes (OldType) != 0? OldMark : 0);

    /* A cast to a char is a byte taken on purpose; to an int, the value is
    ** usually meant to fit, and only its widening again is suspect
    */
    if ((IntBytes (OldType) == 4 || IntBytes (OldType) == 8) && IntBytes (Expr->Type) == 2) {
        /* (oocc#211, R211-2: or a 64-bit one, which a 32-bit int keeps 32 of) */
        if (!WasConst || (ED_IsConstAbs (Expr) && Expr->IVal != OldVal)) {
            Expr->Port32 |= P32_NARROWED;
            if (IntBytes (OldType) == 8) {
                Expr->Port32 |= P32_FROM64;
            }
        }
    }
}



void P32Choose (ExprDesc* Expr, unsigned Mark2, unsigned Mark3)
/* oocc#175: Expr is a ?: whose arms, as parsed, had the marks Mark2 and
** Mark3: it needs the bits the wider needs (its arms were checked where they
** were converted)
*/
{
    Expr->Port32      = 0;
    Expr->Port32Op    = 0;
    Expr->Port32Width = 0;
    if (HASWIDTH (Mark2) && HASWIDTH (Mark3)) {
        SetRange (Expr, WIDTH (Mark2) > WIDTH (Mark3)? WIDTH (Mark2) : WIDTH (Mark3),
                  NONNEG (Mark2) && NONNEG (Mark3));
    }
}



void P32OpAssign (const ExprDesc* Expr, const ExprDesc* Expr2, const char* Op)
/* A compound assignment Expr Op Expr2: warn (port32) if a 32-bit value goes
** into a narrower integer, or if Expr2, marked, is widened for a 32-bit Expr
*/
{
    unsigned    LBytes = IntBytes (Expr->Type);
    unsigned    RBytes = IntBytes (Expr2->Type);
    unsigned    RMark;
    const Type* Common;

    if (!IS_Get (&WarnPort32) || LBytes == 0 || RBytes == 0 ||
        Op[0] == '<' || Op[0] == '>') {
        /* A shift's count doesn't take part in its type */
        return;
    }
    if (IsTypeBool (Expr->Type)) {
        /* oocc#211 (R211-1): a _Bool keeps whether the result is 0, no bits */
        return;
    }

    RMark  = P32Get (Expr2);
    Common = ArithmeticConvert (Expr->Type, Expr2->Type);
    P32Widen (Expr2->Type, RMark, Common);

    if (LBytes == 1 && IsByteEnum (Expr->Type) && IntBytes (Common) == 2 && WIDTH (RMark) > 8) {
        /* oocc#175: a 16-bit value into a one-byte enum */
        Warning ("'%s' of a 16-bit '%s' into 8-bit '%s' may lose bits",
                 Op, GetFullTypeName (Expr2->Type), GetFullTypeName (Expr->Type));
    } else if (IntBytes (Common) >= 4 && LBytes < IntBytes (Common) && WIDTH (RMark) > TypeBits (Expr->Type)) {
        /* (oocc#211: a long long's into a long, as a long's into an int) */
        Warning ("'%s' of a %u-bit '%s' into %u-bit '%s' may lose bits",
                 Op, IntBytes (Common) * 8, GetFullTypeName (Expr2->Type), LBytes * 8, GetFullTypeName (Expr->Type));
    }
}
