/* expr.c
**
** 1998-06-21, Ullrich von Bassewitz
** 2020-11-20, Greg King
** 2026, altered for oocc by Jefferson J Hunt @ OOE
*/



#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

/* common */
#include "check.h"
#include "debugflag.h"
#include "xmalloc.h"

/* cc65 */
#include "asmcode.h"
#include "codeent.h"
#include "codeseg.h"
#include "asmlabel.h"
#include "asmstmt.h"
#include "assignment.h"
#include "codegen.h"
#include "codeopt.h"
#include "segments.h"
#include "declare.h"
#include "error.h"
#include "fmtcheck.h"
#include "funcdesc.h"
#include "function.h"
#include "global.h"
#include "initdata.h"
#include "litpool.h"
#include "loadexpr.h"
#include "macrotab.h"
#include "objc.h"
#include "objcclass.h"
#include "port32.h"
#include "preproc.h"
#include "scanner.h"
#include "seqpoint.h"
#include "shiftexpr.h"
#include "stackptr.h"
#include "standard.h"
#include "symtab.h"
#include "typecmp.h"
#include "typeconv.h"
#include "expr.h"
#include "unroll.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* Descriptors for the operations */
static GenDesc GenPASGN  = { TOK_PLUS_ASSIGN,   GEN_NOPUSH,     g_add };
static GenDesc GenSASGN  = { TOK_MINUS_ASSIGN,  GEN_NOPUSH,     g_sub };
static GenDesc GenMASGN  = { TOK_MUL_ASSIGN,    GEN_NOPUSH,     g_mul };
static GenDesc GenDASGN  = { TOK_DIV_ASSIGN,    GEN_NOPUSH,     g_div };
static GenDesc GenMOASGN = { TOK_MOD_ASSIGN,    GEN_NOPUSH,     g_mod };
static GenDesc GenSLASGN = { TOK_SHL_ASSIGN,    GEN_NOPUSH,     g_asl };
static GenDesc GenSRASGN = { TOK_SHR_ASSIGN,    GEN_NOPUSH,     g_asr };
static GenDesc GenAASGN  = { TOK_AND_ASSIGN,    GEN_NOPUSH,     g_and };
static GenDesc GenXOASGN = { TOK_XOR_ASSIGN,    GEN_NOPUSH,     g_xor };
static GenDesc GenOASGN  = { TOK_OR_ASSIGN,     GEN_NOPUSH,     g_or  };



/*****************************************************************************/
/*                           Forward declarations                            */
/*****************************************************************************/



static void parseadd (ExprDesc* Expr, int DoArrayRef);
static void PostInc (ExprDesc* Expr);
static void PostDec (ExprDesc* Expr);



/* oocc, the r0 pointer stage (plans/r0-pointer.md, step 2): the last pointer
** plus a constant that parseadd added natively, so that the * operator, if it
** comes straight after, can take the add back and read at the offset instead:
** *(p + k) as p[k]
*/
static struct {
    const CodeSeg*   Code;      /* the function it was made in */
    CodeMark         Start;     /* before the add */
    unsigned         End;       /* the position after it */
    const CodeEntry* Last;      /* the add's last entry */
    IValT            Offs;      /* the constant, scaled */
} LastPtrAdd;



static int TakePtrAdd (IValT* Offs)
/* True if the code ends with LastPtrAdd's add, made last, which is then
** removed and its constant given in *Offs
*/
{
    CodeMark Now;
    GetCodePos (&Now);
    if (LastPtrAdd.Code != CS->Code || LastPtrAdd.Last == 0 || Now.Pos != LastPtrAdd.End ||
        Now.SP != LastPtrAdd.Start.SP || Now.Pos == 0 ||
        CS_GetEntry (CS->Code, Now.Pos - 1) != LastPtrAdd.Last) {
        return 0;
    }
    RemoveCode (&LastPtrAdd.Start);
    *Offs = LastPtrAdd.Offs;
    LastPtrAdd.Last = 0;
    return 1;
}



/*****************************************************************************/
/*                             Helper functions                              */
/*****************************************************************************/



CGFlags CG_FarRoFlag (const ExprDesc* Expr)
/* oocc#265: CF_FARRO if, with --far-rodata, Expr is a global, static or
** literal by name that may be read-only data, which is then in a segment of
** its own outside the data bank (spec/abi-65816.md 9.3): a literal; an object
** whose elements are const, which is where the compiler puts its data
** (locals.c, compile.c) and what an extern const may be; and a static with no
** symbol (a compound literal's). Long addressing reaches any bank, so taking
** one that is in the data bank for far is never wrong, only longer.
*/
{
    if (!FarRodata) {
        return 0;
    }
    switch (ED_GetLoc (Expr)) {
        case E_LOC_LITERAL:
            return CF_FARRO;
        case E_LOC_GLOBAL:
        case E_LOC_STATIC:
            if (Expr->Sym == 0 || IsQualConst (GetBaseElementType (Expr->Sym->Type))) {
                return CF_FARRO;
            }
            return 0;
        default:
            return 0;
    }
}



CGFlags CG_AddrModeFlags (const ExprDesc* Expr)
/* Return the addressing mode flags for the given expression */
{
    if (CG_FarRoFlag (Expr) != 0) {
        /* oocc#265: by name, and maybe read-only data outside the data bank */
        return (ED_GetLoc (Expr) == E_LOC_LITERAL? CF_LITERAL :
                ED_GetLoc (Expr) == E_LOC_GLOBAL?  CF_EXTERNAL : CF_STATIC) | CF_FARRO;
    }
    switch (ED_GetLoc (Expr)) {
        case E_LOC_NONE:        return CF_IMM;
        /* oocc 1.5: a __far object's address, a number or in the primary,
        ** is far in MEDIUM (CF_FAR, spec/abi-65816.md 9.10)
        */
        case E_LOC_ABS:         return CF_ABSOLUTE | CG_FarFlag (Expr->Type);
        case E_LOC_GLOBAL:      return CF_EXTERNAL;
        case E_LOC_STATIC:      return CF_STATIC;
        case E_LOC_STACK:       return CF_STACK;
        case E_LOC_PRIMARY:     return CF_PRIMARY;
        case E_LOC_EXPR:        return ED_IsDataBankExpr (Expr)? (CF_EXPR | CF_DATABANK) :
                                                                 (CF_EXPR | CG_FarFlag (Expr->Type));
        case E_LOC_LITERAL:     return CF_LITERAL;
        case E_LOC_CODE:        return CF_CODE;
        default:
            Internal ("CG_AddrModeFlags: Invalid location flags value: 0x%04lX", (unsigned long) Expr->Flags);
            /* NOTREACHED */
            return 0;
    }
}



CGFlags CG_StackFlags (const ExprDesc* Expr)
/* oocc (J1): CF_STACKARG or CF_STACKLOCAL for the address of a stack object,
** as its symbol is an argument or a local; neither without a symbol
*/
{
    if (Expr->Sym == 0) {
        return 0;
    }
    return (Expr->Sym->Flags & SC_PARAM) == SC_PARAM? CF_STACKARG : CF_STACKLOCAL;
}



CGFlags CG_FarFlag (const Type* T)
/* oocc 1.5: CF_FAR if an object of type T is __far, in MEDIUM, so reached by
** its far address (spec/abi-65816.md 9.10); else 0
*/
{
    return IsFarObj (T)? CF_FAR : 0;
}



CGFlags CG_PtrType (const Type* T)
/* oocc 1.5: the codegen type of the pointer T (or of an array's address):
** CF_PTR, or CF_LONG | CF_FAR for a far one in MEDIUM
*/
{
    return IsFarPtr (T)? (CF_LONG | CF_FAR) : CF_PTR;
}



CGFlags CG_AddrType (const Type* T)
/* oocc 1.5: the codegen type of the address of an object of type T: CF_PTR,
** or CF_LONG for a __far one in MEDIUM
*/
{
    return IsFarObj (T)? CF_LONG : CF_PTR;
}



CGFlags FarCopyPrep (CGFlags DstFar, CGFlags SrcFar)
/* oocc 1.5: before g_copy, the source's address in the primary and the
** destination's on the stack: if either is far (CF_FAR, a __far object in
** MEDIUM), both are made far. Return CF_FAR if they were, else 0: the flag
** for g_copy, and the source's address is then pushed as a long.
*/
{
    if ((DstFar | SrcFar) == 0) {
        return 0;
    }
    if (DstFar == 0) {
        /* A near address is bank 0 (spec/abi-65816.md 9.10) */
        g_toslong (CF_INT | CF_UNSIGNED);
    }
    if (SrcFar == 0) {
        g_typecast (CF_LONG | CF_UNSIGNED, CF_INT | CF_UNSIGNED);
    }
    return CF_FAR;
}



int LongPtr (const Type* T)
/* oocc 1.5: true if the pointer T (or an array's address) is 24 bits: every
** data pointer in the large data model, and a far one in MEDIUM
*/
{
    return DataModelLarge || IsFarPtr (T);
}



static CGFlags CG_TypeOfBySize (unsigned Size)
/* Get the code generator replacement type of the object by its size */
{
    CGFlags CG_Type;
    /* If the size is less than or equal to that of a a long, we will copy
    ** the struct using the primary register, otherwise we use memcpy.
    */
    switch (Size) {
        case 1:     CG_Type = CF_CHAR;  break;
        case 2:     CG_Type = CF_INT;   break;
        case 3:     /* FALLTHROUGH */
        case 4:     CG_Type = CF_LONG;  break;
        default:    CG_Type = CF_NONE;  break;
    }

    return CG_Type;
}



CGFlags CG_TypeOf (const Type* T)
/* Get the code generator base type of the object */
{
    unsigned CG_Type;

    switch (GetUnderlyingTypeCode (T)) {

        case T_SCHAR:
            return CF_CHAR;

        case T_UCHAR:
            return CF_CHAR | CF_UNSIGNED;

        case T_SHORT:
        case T_INT:
            return CF_INT;

        case T_PTR:
            /* oocc: natively a function pointer is 24 bits in 4 bytes, and in
            ** the large data model a data pointer too
            */
            if (IsTypeFunc (T + 1) || DataModelLarge || IsFarPtr (T)) {
                return CF_LONG | CF_UNSIGNED;
            }
            return CF_INT | CF_UNSIGNED;

        case T_ARRAY:
            /* An array's address: oocc: 24 bits in the large data model,
            ** and a __far one's in MEDIUM (1.5)
            */
            if (DataModelLarge || IsFarObj (T)) {
                return CF_LONG | CF_UNSIGNED;
            }
            return CF_INT | CF_UNSIGNED;

        case T_USHORT:
        case T_UINT:
            return CF_INT | CF_UNSIGNED;

        case T_LONG:
            return CF_LONG;

        case T_ULONG:
            return CF_LONG | CF_UNSIGNED;

        case T_LONGLONG:
            /* oocc#123: 8 bytes, the primary rq (spec/abi-65816.md 5) */
            return CF_LLONG;

        case T_ULONGLONG:
            return CF_LLONG | CF_UNSIGNED;

        case T_FLOAT:
        case T_DOUBLE:
            /* These two are identical in the backend */
            return CF_FLOAT;

        case T_FUNC:
            /* Treat this as a function pointer */
            return CF_LONG | CF_UNSIGNED;

        case T_STRUCT:
        case T_UNION:
            CG_Type = CG_TypeOfBySize (SizeOf (T));
            if (CG_Type != CF_NONE) {
                return CG_Type;
            }
            /* Address of ... (oocc: 24 bits in the large data model, and a
            ** __far one's in MEDIUM)
            */
            return (DataModelLarge || IsFarObj (T))? (CF_LONG | CF_UNSIGNED) : (CF_INT | CF_UNSIGNED);

        case T_VOID:
        case T_ENUM:
            /* Incomplete enum type */
            Error ("Incomplete type '%s'", GetFullTypeName (T));
            return CF_INT;

        default:
            Error ("Illegal type %04lX", T->C);
            return CF_INT;
    }
}



CGFlags CG_CallFlags (const Type* T)
/* Get the code generator flags for calling the function */
{
    if (GetUnderlyingTypeCode (T) == T_FUNC) {
        return (T->A.F->Flags & FD_VARIADIC) ? 0 : CF_FIXARGC;
    } else {
        Error ("Illegal function type %04lX", T->C);
        return 0;
    }
}



void ExprWithCheck (void (*Func) (ExprDesc*), ExprDesc* Expr)
/* Call an expression function with checks. */
{
    /* Remember the stack pointer */
    int OldSP = StackPtr;

    /* Call the expression function */
    (*Func) (Expr);

    /* Do some checks to see if code generation is still consistent */
    if (StackPtr != OldSP) {
        if (Debug) {
            Error ("Code generation messed up: "
                   "StackPtr is %d, should be %d",
                   StackPtr, OldSP);
        } else {
            Internal ("Code generation messed up: "
                      "StackPtr is %d, should be %d",
                      StackPtr, OldSP);
        }
    }
}



void MarkedExprWithCheck (void (*Func) (ExprDesc*), ExprDesc* Expr)
/* Call an expression function with checks and record start and end of the
** generated code.
*/
{
    CodeMark Start, End;
    GetCodePos (&Start);
    ExprWithCheck (Func, Expr);
    GetCodePos (&End);
    ED_SetCodeRange (Expr, &Start, &End);
}



static unsigned typeadjust (ExprDesc* lhs, const ExprDesc* rhs, int NoPush)
/* Adjust the two values for a binary operation. lhs is expected on stack or
** to be constant, rhs is expected to be in the primary register or constant.
** The function will put the type of the result into lhs and return the
** code generator flags for the operation.
** If NoPush is given, it is assumed that the operation does not expect the lhs
** to be on stack, and that lhs is in a register instead.
** Beware: The function does only accept int types.
*/
{
    CGFlags ltype, rtype;
    CGFlags flags;

    /* Get the type strings */
    const Type* lhst = lhs->Type;
    const Type* rhst = rhs->Type;

    /* Generate type adjustment code if needed */
    ltype = CG_TypeOf (lhst);
    if (ED_IsConstAbsInt (lhs) && ltype == CF_INT && lhs->IVal >= 0 && lhs->IVal < 256) {
        /* If the lhs is a int constant that fits in an unsigned char, use unsigned char.
        ** g_typeadjust will either promote this to int or unsigned int as appropriate
        ** based on the other operand.  See comment in hie_internal.
        */
        ltype = CF_CHAR | CF_UNSIGNED;
    }
    if (ED_IsLocNone (lhs)) {
        ltype |= CF_CONST;
    }
    if (NoPush) {
        /* Value is in primary register*/
        ltype |= CF_PRIMARY;
    }
    rtype = CG_TypeOf (rhst);
    if (ED_IsConstAbsInt (rhs) && rtype == CF_INT && rhs->IVal >= 0 && rhs->IVal < 256) {
        rtype = CF_CHAR | CF_UNSIGNED;
    }
    if (ED_IsLocNone (rhs)) {
        rtype |= CF_CONST;
    }
    flags = g_typeadjust (ltype, rtype);

    /* Set the type of the result */
    lhs->Type = ArithmeticConvert (lhst, rhst);

    /* Return the code generator flags */
    return flags;
}



void LimitExprValue (ExprDesc* Expr, int WarnOverflow)
/* Limit the constant value of the expression to the range of its type */
{
    switch (GetUnderlyingTypeCode (Expr->Type)) {
        case T_INT:
        case T_SHORT:
            if (WarnOverflow && ((Expr->IVal < -0x8000L) || (Expr->IVal > 0x7FFF))) {
                Warning ("Signed integer constant overflow");
            }
            Expr->IVal = (int16_t)Expr->IVal;
            break;

        case T_UINT:
        case T_USHORT:
        case T_PTR:
        case T_ARRAY:
            Expr->IVal = (uint16_t)Expr->IVal;
            break;

        case T_LONG:
            Expr->IVal = (int32_t)Expr->IVal;
            break;

        case T_ULONG:
            Expr->IVal = (uint32_t)Expr->IVal;
            break;

        case T_LONGLONG:
        case T_ULONGLONG:
            /* oocc#123: 64 bits, IValT's (ival.h) */
            break;

        case T_SCHAR:
            if (WarnOverflow && ((Expr->IVal < -0x80) || (Expr->IVal > 0x7F))) {
                Warning ("Signed character constant overflow");
            }
            Expr->IVal = (int8_t)Expr->IVal;
            break;

        case T_UCHAR:
            Expr->IVal = (uint8_t)Expr->IVal;
            break;

        default:
            Internal ("hie_internal: constant result type %s\n", GetFullTypeName (Expr->Type));
    }
}



static UIValT ValueAs (IValT Val, const Type* T)
/* oocc#123 (design revision 3, R2-2): a constant as the integer type T holds
** it, cut to T's width and sign- or zero-extended, as C converts an operand to
** its operation's common type before the operation
*/
{
    ExprDesc D;
    ED_Init (&D);
    D.Type = T;
    D.IVal = Val;
    LimitExprValue (&D, 0);
    return (UIValT) D.IVal;
}



static const GenDesc* FindGen (token_t Tok, const GenDesc* Table)
/* Find a token in a generator table */
{
    while (Table->Tok != TOK_INVALID) {
        if ((token_t)Table->Tok == Tok) {
            return Table;
        }
        ++Table;
    }
    return 0;
}



static int TypeSpecAhead (void)
/* Return true if some sort of type is waiting (helper for cast and sizeof()
** in hie10).
*/
{
    SymEntry* Entry;

    /* There's a type waiting if:
    **
    ** We have an opening paren, and
    **   a.  the next token is a type, or
    **   b.  the next token is a type qualifier, or
    **   c.  the next token is a typedef'd type
    */
    return CurTok.Tok == TOK_LPAREN && (
           TokIsType (&NextTok)                         ||
           TokIsTypeQual (&NextTok)                     ||
           NextTok.Tok == TOK_FAR                       ||  /* oocc 1.5 */
           (NextTok.Tok  == TOK_IDENT                   &&
           (Entry = FindSym (NextTok.Ident)) != 0       &&
           SymIsTypeDef (Entry)));
}



static unsigned ExprCheckedSizeOf (const Type* T)
/* Specially checked SizeOf() used in 'sizeof' expressions */
{
    unsigned Size = SizeOf (T);

    if (Size == 0) {
        SymEntry* TagSym = GetESUTagSym (T);
        if (TagSym == 0 || !SymIsDef (TagSym)) {
            Error ("Cannot apply 'sizeof' to incomplete type '%s'", GetFullTypeName (T));
        }
    }
    return Size;
}



void PushAddr (const ExprDesc* Expr)
/* If the expression contains an address that was somehow evaluated,
** push this address on the stack. This is a helper function for all
** sorts of implicit or explicit assignment functions where the lvalue
** must be saved if it's not constant, before evaluating the rhs.
*/
{
    /* Get the address on stack if needed */
    if (ED_IsLocExpr (Expr)) {
        /* Push the address (always a pointer; oocc 1.5: a far one for a
        ** __far object)
        */
        g_push (CG_AddrType (Expr->Type), 0);
    }
}



static void WarnConstCompareResult (const ExprDesc* Expr)
/* If the result of a comparison is constant, this is suspicious */
{
    if (!ED_NeedsConst (Expr) && IS_Get (&WarnConstComparison) != 0) {
        Warning ("Result of comparison is always %s", Expr->IVal != 0 ? "true" : "false");
    }
}



static void WarnRangeCompare (const ExprDesc* Expr, const Type* VarType,
                              const ExprDesc* Const, token_t Tok)
/* oocc#120: VarType's value Tok the constant Const, for the comparison Expr,
** with a constant out of a 16-bit VarType's range, which the comparison's
** type, 32 bits, holds: the result is always the same, and was meant for an
** int of 32 bits (if (i > 180224L)). A char's is in hie_compare.
*/
{
    const Type* Common;
    int         Above;
    int         Result;

    if (ED_NeedsConst (Expr) || IS_Get (&WarnConstComparison) == 0 ||
        !IsClassInt (VarType) || !IsClassInt (Const->Type) ||
        IsTypeBitField (VarType) || SizeOf (VarType) != 2) {
        return;
    }
    Common = ArithmeticConvert (VarType, Const->Type);
    if (SizeOf (Common) != 4 || (IsSignSigned (VarType) && !IsSignSigned (Common))) {
        /* Not widened, or a signed value made unsigned, whose range wraps */
        return;
    }

    /* Out of the range, above it or below */
    if (IsSignUnsigned (Common)) {
        unsigned long C = (unsigned long) Const->IVal & 0xFFFFFFFFUL;
        if (C <= 0xFFFFUL) {
            return;
        }
        Above = 1;
    } else if (IsSignSigned (VarType)) {
        if (Const->IVal >= -0x8000L && Const->IVal <= 0x7FFFL) {
            return;
        }
        Above = Const->IVal > 0;
    } else {
        if (Const->IVal >= 0 && Const->IVal <= 0xFFFFL) {
            return;
        }
        Above = Const->IVal > 0;
    }

    switch (Tok) {
        case TOK_EQ: Result = 0;        break;
        case TOK_NE: Result = 1;        break;
        case TOK_LT:
        case TOK_LE: Result = Above;    break;
        case TOK_GT:
        case TOK_GE: Result = !Above;   break;
        default:     return;
    }
    if (IsSignUnsigned (Common)) {
        Warning ("Result of comparison is always %s: %lu is out of the range of '%s'",
                 Result? "true" : "false", (unsigned long) Const->IVal & 0xFFFFFFFFUL,
                 GetFullTypeName (VarType));
    } else {
        Warning ("Result of comparison is always %s: %ld is out of the range of '%s'",
                 Result? "true" : "false", (long) Const->IVal, GetFullTypeName (VarType));  /* (32 bits) */
    }
}



/*****************************************************************************/
/*                                   code                                    */
/*****************************************************************************/



typedef enum {
    DOT_INC,
    DOT_DEC,
} DeferredOpType;


typedef struct {
    ExprDesc        Expr;
    DeferredOpType  OpType;
} DeferredOp;

Collection DeferredOps;



void InitDeferredOps (void)
/* Init the collection for storing deferred ops */
{
    InitCollection (&DeferredOps);
}



void DoneDeferredOps (void)
/* Deinit the collection for storing deferred ops */
{
    DoneCollection (&DeferredOps);
}



static void DeferInc (const ExprDesc* Expr)
/* Defer the post-inc and put it in a queue */
{
    if (ED_IsUneval (Expr)) {
        return;
    }
    DeferredOp* Op = xmalloc (sizeof (DeferredOp));
    memcpy (&Op->Expr, Expr, sizeof (ExprDesc));
    Op->OpType = DOT_INC;
    CollAppend (&DeferredOps, Op);
}



static void DeferDec (const ExprDesc* Expr)
/* Defer the post-dec and put it in a queue */
{
    if (ED_IsUneval (Expr)) {
        return;
    }
    DeferredOp* Op = xmalloc (sizeof (DeferredOp));
    memcpy (&Op->Expr, Expr, sizeof (ExprDesc));
    Op->OpType = DOT_DEC;
    CollAppend (&DeferredOps, Op);
}



static CGFlags PtrLowFlags (const ExprDesc* Expr)
/* oocc C4(e): CF_PTRLOW natively in the large data model if Expr is a data
** pointer stepped or added to on its low word (spec/abi-65816.md 9.5): not
** one at a numeric address (its long form, f:, has no LDX), whose templates
** take only a long
*/
{
    return (LongPtr (Expr->Type) && IsTypePtr (Expr->Type) && !ED_IsLocAbs (Expr))? CF_PTRLOW : 0;
}



static void DoIncDecBool (ExprDesc* Expr, int Inc, unsigned KeepResult)
/* oocc#176: ++ on a _Bool makes it 1, and -- flips it (C99 6.5.2.4 and
** 6.5.3.1: b + 1 and b - 1, made 0 or 1). For ++ the old value is read only
** if it is wanted, or the object is volatile.
*/
{
    CGFlags Flags = CG_TypeOf (Expr->Type);

    /* Push the address if needed */
    PushAddr (Expr);

    if (Inc && KeepResult != OA_NEED_OLD && !IsQualVolatile (Expr->Type)) {
        g_getimmed (CF_INT | CF_CONST, 1, 0);
    } else {
        LoadExpr (CF_NONE, Expr);
        if (KeepResult == OA_NEED_OLD) {
            g_save (Flags);
        }
        if (Inc) {
            g_getimmed (CF_INT | CF_CONST, 1, 0);
        } else {
            g_xor (CF_INT | CF_UNSIGNED | CF_CONST, 1);
        }
    }

    /* Store the result back */
    Store (Expr, 0);

    if (KeepResult == OA_NEED_OLD) {
        /* Restore the original value */
        g_restore (Flags);
    }
}



static void DoInc (ExprDesc* Expr, unsigned KeepResult)
/* Do increment */
{
    CGFlags Flags;
    long Val;

    /* oocc#176: a _Bool's is made 0 or 1 */
    if (IsTypeBool (Expr->Type)) {
        DoIncDecBool (Expr, 1, KeepResult);
        return;
    }

    /* Get the increment value in bytes */
    Val = IsTypePtr (Expr->Type) ? CheckedSizeOf (Expr->Type + 1) : 1;

    /* Special treatment is needed for bit-fields */
    if (IsTypeFragBitField (Expr->Type)) {
        DoIncDecBitField (Expr, Val, KeepResult);
        return;
    }

    /* Get the flags */
    Flags = CG_TypeOf (Expr->Type) | CG_AddrModeFlags (Expr) | CF_FORCECHAR | CF_CONST;
    if (KeepResult != OA_NEED_NEW) {
        /* No need to get the result */
        Flags |= CF_NOKEEP;
    }
    Flags |= PtrLowFlags (Expr);

    if (KeepResult == OA_NEED_OLD && IsClassInt (Expr->Type) && IsRankLongLong (Expr->Type)) {

        /* oocc#123: the old value loaded into rq, then the object stepped in
        ** place, rq kept (for a pointer's target, its address pushed)
        */
        PushAddr (Expr);
        LoadExpr (CF_NONE, Expr);
        Flags |= CF_NOKEEP;
        switch (ED_GetLoc (Expr)) {
            case E_LOC_ABS:
                g_addeqstatic (Flags, Expr->IVal, 0, Val);
                break;
            case E_LOC_GLOBAL:
            case E_LOC_STATIC:
            case E_LOC_LITERAL:
            case E_LOC_CODE:
                g_addeqstatic (Flags, Expr->Name, Expr->IVal, Val);
                break;
            case E_LOC_STACK:
                g_addeqlocal (Flags, Expr->IVal, Val);
                break;
            case E_LOC_EXPR:
                g_llstepind (Flags | (IsQualVolatile (Expr->Type)? CF_VOLATILE : CF_NONE),
                             Expr->IVal, Val, 0);
                break;
            default:
                g_todo ("this long long's old value");
                break;
        }

    } else if (KeepResult == OA_NEED_OLD) {

        Flags |= CF_FORCECHAR;

        /* Push the address if needed */
        PushAddr (Expr);

        /* Save the original value */
        LoadExpr (CF_NONE, Expr);
        g_save (Flags);

        /* Do the increment */
        g_inc (Flags | CF_CONST, Val);

        /* Store the result back */
        Store (Expr, 0);

        /* Restore the original value */
        g_restore (Flags);

    } else {

        /* Check the location of the data */
        switch (ED_GetLoc (Expr)) {

            case E_LOC_ABS:
                /* Absolute numeric addressed variable */
                g_addeqstatic (Flags, Expr->IVal, 0, Val);
                break;

            case E_LOC_GLOBAL:
            case E_LOC_STATIC:
            case E_LOC_LITERAL:
            case E_LOC_CODE:
                /* Global variabl, static variable, pooled literal or code
                ** label location.
                */
                g_addeqstatic (Flags, Expr->Name, Expr->IVal, Val);
                break;

            case E_LOC_STACK:
                /* Value on the stack */
                g_addeqlocal (Flags, Expr->IVal, Val);
                break;

            case E_LOC_PRIMARY:
                /* The primary register */
                g_inc (Flags, Val);
                break;

            case E_LOC_EXPR:
                /* An expression referenced in the primary register; a
                ** volatile object's read for its value is kept (oocc#164)
                */
                g_addeqind (Flags | (IsQualVolatile (Expr->Type)? CF_VOLATILE : CF_NONE),
                            Expr->IVal, Val);
                break;

            default:
                Internal ("Invalid location in DoInc(): 0x%04lX", (unsigned long) ED_GetLoc (Expr));
        }

    }
}



static void DoDec (ExprDesc* Expr, unsigned KeepResult)
/* Do decrement */
{
    CGFlags Flags;
    long Val;

    /* oocc#176: a _Bool's is made 0 or 1 */
    if (IsTypeBool (Expr->Type)) {
        DoIncDecBool (Expr, 0, KeepResult);
        return;
    }

    /* Get the decrement value in bytes */
    Val = IsTypePtr (Expr->Type) ? CheckedSizeOf (Expr->Type + 1) : 1;

    /* Special treatment is needed for bit-fields */
    if (IsTypeFragBitField (Expr->Type)) {
        DoIncDecBitField (Expr, -Val, KeepResult);
        return;
    }

    /* Get the flags */
    Flags = CG_TypeOf (Expr->Type) | CG_AddrModeFlags (Expr) | CF_FORCECHAR | CF_CONST;
    if (KeepResult != OA_NEED_NEW) {
        /* No need to get the result */
        Flags |= CF_NOKEEP;
    }
    Flags |= PtrLowFlags (Expr);

    if (KeepResult == OA_NEED_OLD && IsClassInt (Expr->Type) && IsRankLongLong (Expr->Type)) {

        /* oocc#123: the old value loaded into rq, then the object stepped in
        ** place, rq kept (for a pointer's target, its address pushed)
        */
        PushAddr (Expr);
        LoadExpr (CF_NONE, Expr);
        Flags |= CF_NOKEEP;
        switch (ED_GetLoc (Expr)) {
            case E_LOC_ABS:
                g_subeqstatic (Flags, Expr->IVal, 0, Val);
                break;
            case E_LOC_GLOBAL:
            case E_LOC_STATIC:
            case E_LOC_LITERAL:
            case E_LOC_CODE:
                g_subeqstatic (Flags, Expr->Name, Expr->IVal, Val);
                break;
            case E_LOC_STACK:
                g_subeqlocal (Flags, Expr->IVal, Val);
                break;
            case E_LOC_EXPR:
                g_llstepind (Flags | (IsQualVolatile (Expr->Type)? CF_VOLATILE : CF_NONE),
                             Expr->IVal, Val, 1);
                break;
            default:
                g_todo ("this long long's old value");
                break;
        }

    } else if (KeepResult == OA_NEED_OLD) {

        Flags |= CF_FORCECHAR;

        /* Push the address if needed */
        PushAddr (Expr);

        /* Save the original value */
        LoadExpr (CF_NONE, Expr);
        g_save (Flags);

        /* Do the decrement */
        g_dec (Flags | CF_CONST, Val);

        /* Store the result back */
        Store (Expr, 0);

        /* Restore the original value */
        g_restore (Flags);

    } else {

        /* Check the location of the data */
        switch (ED_GetLoc (Expr)) {

            case E_LOC_ABS:
                /* Absolute numeric addressed variable */
                g_subeqstatic (Flags, Expr->IVal, 0, Val);
                break;

            case E_LOC_GLOBAL:
            case E_LOC_STATIC:
            case E_LOC_LITERAL:
            case E_LOC_CODE:
                /* Global variabl, static variable, pooled literal or code
                ** label location.
                */
                g_subeqstatic (Flags, Expr->Name, Expr->IVal, Val);
                break;

            case E_LOC_STACK:
                /* Value on the stack */
                g_subeqlocal (Flags, Expr->IVal, Val);
                break;

            case E_LOC_PRIMARY:
                /* The primary register */
                g_dec (Flags, Val);
                break;

            case E_LOC_EXPR:
                /* An expression referenced in the primary register; a
                ** volatile object's read for its value is kept (oocc#164)
                */
                g_subeqind (Flags | (IsQualVolatile (Expr->Type)? CF_VOLATILE : CF_NONE),
                            Expr->IVal, Val);
                break;

            default:
                Internal ("Invalid location in DoDec(): 0x%04lX", (unsigned long) ED_GetLoc (Expr));
        }

    }
}



int GetDeferredOpCount (void)
/* Return how many deferred operations are still waiting in the queque */
{
    return (int)CollCount (&DeferredOps);
}



void CheckDeferredOpAllDone (void)
/* Check if all deferred operations are done at sequence points.
** Die off if check fails.
*/
{
    if (GetDeferredOpCount () > 0) {
        Internal ("Code generation messed up: missing operations past sequence points.");
    }
}



void DoDeferred (unsigned Flags, ExprDesc* Expr)
/* Do deferred operations such as post-inc/dec at sequence points */
{
    int         I;
    unsigned    Size = 0;
    int         Count = GetDeferredOpCount ();
    unsigned    StmtFlags = GetSQPFlags ();
    int         KeepTest;

    /* Nothing to be done */
    if (Count <= 0) {
        return;
    }

    /* oocc: natively, P is pushed counted in StackPtr, so that the locals'
    ** stack offsets stay right, and the primary is kept in the hold register
    ** r3 (no g_save is open at a sequence point).
    */
    KeepTest = (StmtFlags & SQP_KEEP_TEST) != 0 ||
               ((Flags & SQP_KEEP_TEST) != 0 && ED_NeedsTest (Expr));
    if ((Flags & SQP_MASK_EAX) != 0 && ED_NeedsPrimary (Expr)) {
        Size = SizeOf (Expr->Type);
        if (IsClassInt (Expr->Type) && IsRankLongLong (Expr->Type)) {
            /* oocc#123: a long long in rq, which the deferred ++ and --
            ** leave alone (done in place): nothing to save
            */
            Size = 0;
        }
    }
    if ((StmtFlags & SQP_MASK_EAX) == SQP_KEEP_EAX) {
        Size = 4;
    } else if ((StmtFlags & SQP_MASK_EAX) != 0 && Size < 2) {
        Size = 2;
    }
    if (KeepTest) {
        AddCodeLine ("php");
        --StackPtr;
    }
    if (Size > 4) {
        Error ("Unsupported deferred operand size: %u", Size);
    } else if (Size > 0) {
        g_save (Size > 2? CF_LONG : CF_INT);
    }
    for (I = 0; I < Count; ++I) {
        DeferredOp* Op = CollAtUnchecked (&DeferredOps, I);
        if (Op->OpType == DOT_INC) {
            DoInc (&Op->Expr, OA_NEED_NONE);
        } else {
            DoDec (&Op->Expr, OA_NEED_NONE);
        }
        xfree (&Op->Expr);
    }
    CollDeleteAll (&DeferredOps);
    if (Size > 0 && Size <= 4) {
        g_restore (Size > 2? CF_LONG : CF_INT);
    }
    if (KeepTest) {
        AddCodeLine ("plp");
        ++StackPtr;
    }
    Expr->Flags |= E_SIDE_EFFECTS;
}



void LoadStructAddr (ExprDesc* Expr)
/* oocc 1.5: the address of the struct or union Expr into the primary, as
** CopyStruct loads its source's (assignment.c): one already in the primary
** (a call's result, "*p", a "?:") with its constant offset added
*/
{
    if (!IsClassStruct (Expr->Type)) {
        /* oocc#244: after its error, a value that is no struct (an int a
        ** call returned, a + b) has no address: its value is loaded, as the
        ** compile has already failed (taking its address stopped the
        ** compiler, "Unknown address type")
        */
        LoadExpr (CF_NONE, Expr);
    } else if (!ED_IsLocExpr (Expr)) {
        ED_AddrExpr (Expr);
        LoadExpr (CF_NONE, Expr);
    } else if (Expr->IVal != 0) {
        g_inc (CG_AddrType (Expr->Type) | CF_CONST, Expr->IVal);
        Expr->IVal = 0;
    }
}



static unsigned FunctionArgListOpen (FuncDesc* Func, ExprDesc* ED, unsigned* PullSlot)
/* oocc: the arguments of a call to a variadic function, or one without a
** prototype (spec/abi-65816.md section 3), whose sizes are known only once
** they are parsed: the frame is made first with its size a placeholder
** (g_argframe_begin), each argument stored into it in turn, the first
** nearest S, and the size put in afterwards. Named parameters convert to their
** types; the others are promoted (char to int, arrays and functions to
** pointers). Without a prototype the first argument then goes into A (and X)
** as a prototyped call's does; a variadic function takes every argument on the
** stack. Returns, and pulls or not, as FunctionArgList does.
*/
{
    ExprDesc  Expr;
    SymEntry* Param = 0;
    unsigned  Count = 0;
    unsigned  FrameSize = 0;
    unsigned  FirstSlot = 0;
    int       FirstByRef = 0;
    int       Prototyped = F_CheckParamList (Func, 1) && (Func->Flags & FD_EMPTY) == 0;
    int       Variadic = (Func->Flags & FD_VARIADIC) != 0;
    FmtCheck  FC;               /* oocc#120: a printf or scanf format */

    FC_Init (&FC, ED);
    g_argframe_begin ();

    while (CurTok.Tok != TOK_RPAREN) {
        CGFlags Flags;
        unsigned Slot;
        int      Named = 0;

        ED_Init (&Expr);
        Expr.Flags |= ED->Flags & E_MASK_KEEP_SUBEXPR;

        ++Count;
        if (Prototyped && Count <= Func->ParamCount) {
            Param = (Count == 1)? Func->SymTab->SymHead : Param->NextSym;
            Named = 1;
        } else if (Prototyped && !Variadic) {
            Error ("Too many arguments in function call");
        }

        hie1 (&Expr);
        FC_Arg (&FC, Count, &Expr);
        if (Named) {
            TypeConversion (&Expr, Param->Type);
        } else {
            TypeConversion (&Expr, StdConversion (Expr.Type));
            /* oocc#216 (D5): an unnamed long long, or pointer to one, links
            ** printf's or scanf's 64-bit conversions, whatever the function
            */
            if (IsRankLongLong (Expr.Type)) {
                g_forceimport_ll (0);
            } else if (IsClassPtr (Expr.Type) && IsRankLongLong (Indirect (Expr.Type))) {
                g_forceimport_ll (1);
            }
        }
        if (IsPassByRefType (Expr.Type)) {
            /* 1.5: copied into the frame, never into A (and X) */
            Slot = ArgSlot (Expr.Type);
            LoadStructAddr (&Expr);
            g_argframe_copy (CG_FarFlag (Expr.Type), SizeOf (Expr.Type), FrameSize);
            if (Count == 1) {
                FirstByRef = 1;
            }
        } else {
            if (IsClassStruct (Expr.Type) ||
                (SizeOf (Expr.Type) > 4 && !IsRankLongLong (Expr.Type)) ||
                SizeOf (Expr.Type) == 3) {
                g_todo ("an argument of this type");
            }
            if (Count == 1 && IsRankLongLong (Expr.Type)) {
                /* oocc#123: a long long is never in A: on the stack, as a
                ** struct copied into the frame is
                */
                FirstByRef = 1;
            }
            Slot = ArgSlot (Expr.Type);
            LoadExpr (CF_NONE, &Expr);
            /* A char goes in a 2-byte slot, held extended as in A */
            Flags = CG_TypeOf (Expr.Type);
            if ((Flags & CF_TYPEMASK) == CF_CHAR) {
                Flags = (Flags & ~CF_TYPEMASK) | CF_INT;
            }
            g_argframe_put (Flags, FrameSize);
        }
        if (Count == 1) {
            FirstSlot = Slot;
        }
        FrameSize += Slot;

        ED_PropagateFrom (ED, &Expr);
        if (CurTok.Tok != TOK_COMMA) {
            break;
        }
        NextToken ();
        if (CurTok.Tok == TOK_RPAREN) {
            Error ("Argument expected after comma");
            break;
        }
        DoDeferred (SQP_KEEP_NONE, &Expr);
    }
    DoDeferred (SQP_KEEP_NONE, &Expr);
    FC_Done (&FC);

    if (Prototyped && Count < Func->ParamCount) {
        Error ("Too few arguments in function call");
    }

    /* The frame's size is known now; from here it is an ordinary frame */
    g_argframe_end (FrameSize);

    /* The first argument into A (and X), unless the function is variadic */
    if (PullSlot) {
        *PullSlot = 0;
    }
    if (!Variadic && Count > 0 && !FirstByRef && (Func->Flags & FD_HIDDEN_RET) == 0) {
        if (PullSlot) {
            *PullSlot = FirstSlot;
        } else {
            g_pullfirst (FirstSlot);
        }
        FrameSize -= FirstSlot;
    }
    return FrameSize;
}



static unsigned FunctionArgList (FuncDesc* Func, ExprDesc* ED, unsigned* PullSlot)
/* oocc: the native 65816 back end's arguments (spec/abi-65816.md section 3).
** With a prototype, the frame for every argument is made at once and each
** argument stored into its slot, left to right, the first nearest S; then the
** first is pulled into A (and X), unless the function is variadic. For a call
** through a pointer (PullSlot not null) the first isn't pulled here: its slot's
** size (0 if none) is put in *PullSlot, for the caller to pull once the pointer
** is in r0 (section 7). Returns the bytes left on the stack after the pull,
** which the caller pops after the call.
*/
{
    ExprDesc  Expr;
    SymEntry* Param = 0;
    unsigned  Count = 0;
    unsigned  FrameSize = 0;
    unsigned  FirstSlot = 0;
    int       FrameOffs;
    unsigned  N;
    int       InA;
    FmtCheck  FC;               /* oocc#216: a format attribute's, (printf, N, 0) */

    if (!F_CheckParamList (Func, 1) || (Func->Flags & (FD_EMPTY | FD_VARIADIC)) != 0) {
        return FunctionArgListOpen (Func, ED, PullSlot);
    }

    /* oocc#216 (review R216-2): a function of a va_list with the format
    ** attribute, given a literal format with an ll or j conversion, links the
    ** 64-bit conversions (fmtcheck.c, ImportLL)
    */
    FC_Init (&FC, ED);

    /* C3(b): one parameter, in A, and a call by name: no frame, the argument
    ** left in A (and X) where it is loaded (it was stored to the frame and
    ** pulled back). A call through a pointer keeps it, as the pointer is
    ** loaded after the argument.
    */
    InA = PullSlot == 0 && Func->ParamCount == 1 && FirstInRegister (Func);

    /* The frame: every argument's slot */
    for (N = 0, Param = Func->SymTab->SymHead; N < Func->ParamCount && Param;
         ++N, Param = Param->NextSym) {
        FrameSize += ArgSlot (Param->Type);
    }
    if (InA) {
        FrameSize = 0;
    }
    if (FrameSize > 0) {
        g_space ((int) FrameSize);
        StackPtr -= (int) FrameSize;
    }
    FrameOffs = StackPtr;

    while (CurTok.Tok != TOK_RPAREN) {
        CGFlags Flags;
        unsigned Slot;

        ED_Init (&Expr);
        Expr.Flags |= ED->Flags & E_MASK_KEEP_SUBEXPR;

        if (++Count == 1) {
            Param = Func->SymTab->SymHead;
        } else if (Param && Param->NextSym) {
            Param = Param->NextSym;
        }
        if (Count > Func->ParamCount) {
            Error ("Too many arguments in function call");
            Param = 0;
        }

        hie1 (&Expr);
        FC_Arg (&FC, Count, &Expr);
        if (Param && IsPassByRefType (Param->Type)) {
            /* 1.5: a struct or union copied into its slot */
            TypeConversion (&Expr, Param->Type);
            Slot = ArgSlot (Param->Type);
            LoadStructAddr (&Expr);
            g_copylocal (CG_FarFlag (Expr.Type), SizeOf (Param->Type), FrameOffs);
            if (Count == 1) {
                FirstSlot = Slot;
            }
            FrameOffs += (int) Slot;
        } else if (Param) {
            TypeConversion (&Expr, Param->Type);
            Slot = ArgSlot (Param->Type);
            LoadExpr (CF_NONE, &Expr);
            /* A char goes in a 2-byte slot, held extended as in A */
            Flags = CG_TypeOf (Expr.Type);
            if ((Flags & CF_TYPEMASK) == CF_CHAR) {
                Flags = (Flags & ~CF_TYPEMASK) | CF_INT;
            }
            if (!InA) {
                g_putlocal (Flags | CF_NOKEEP, FrameOffs, 0);
            }
            if (Count == 1) {
                FirstSlot = Slot;
            }
            FrameOffs += (int) Slot;
        }

        ED_PropagateFrom (ED, &Expr);
        if (CurTok.Tok != TOK_COMMA) {
            break;
        }
        NextToken ();
        if (CurTok.Tok == TOK_RPAREN) {
            Error ("Argument expected after comma");
            break;
        }
        DoDeferred (SQP_KEEP_NONE, &Expr);
    }
    /* An argument left in A is kept across what was deferred (f(i++)) */
    DoDeferred (InA? SQP_KEEP_EAX : SQP_KEEP_NONE, &Expr);

    if (Count < Func->ParamCount) {
        Error ("Too few arguments in function call");
    }
    FC_Done (&FC);

    /* The first argument into A (and X) */
    if (PullSlot) {
        *PullSlot = 0;
    }
    if (InA) {
        /* in A already: nothing to pull, nothing left on the stack */
    } else if (FirstInRegister (Func) && Count > 0) {
        if (PullSlot) {
            *PullSlot = FirstSlot;
        } else {
            g_pullfirst (FirstSlot);
        }
        FrameSize -= FirstSlot;
    }

    /* The rest stay on the stack (still counted in StackPtr): g_call pops
    ** them after the call and counts them back.
    */
    return FrameSize;
}



static void FunctionCall (ExprDesc* Expr)
/* Perform a function call. */
{
    FuncDesc*     Func;           /* Function descriptor */
    int           IsFuncPtr;      /* Flag */
    unsigned      ArgSize;        /* Number of arguments bytes */
    int           PtrOffs = 0;    /* Offset of function pointer on stack */
    int           PtrOnStack = 0; /* True if a pointer copy is on stack */
    unsigned      PullSlot = 0;   /* oocc: the first argument's slot, to pull */
    int           RetTmp = -1;    /* 1.5: the result's space, if by address */
    const Type*   ReturnType;

    /* Skip the left paren */
    NextToken ();

    /* Get a pointer to the function descriptor from the type string */
    Func = GetFuncDesc (Expr->Type);

    /* Handle function pointers transparently */
    IsFuncPtr = IsTypeFuncPtr (Expr->Type);
    if (IsFuncPtr) {
        /* Things may be difficult, depending on where the function pointer
        ** resides. If the function pointer is an expression of some sort
        ** (not a local or global variable), we have to evaluate this
        ** expression now and save the result for later. Since calls to
        ** function pointers may be nested, we must save it onto the stack.
        */
        /* oocc: natively the pointer never travels in A/X (it goes to r0 after
        ** the arguments), and a pointer variable (global, static or local) is
        ** loaded from where it lives after them, so only an expression is
        ** kept on the stack.
        */
        PtrOnStack = !ED_IsConstAddr (Expr) &&
                     !(ED_IsLVal (Expr) && ED_IsLocQuasiConst (Expr));
        if (PtrOnStack) {

            /* Not a global or local variable. Load the pointer into the
            ** primary and mark it as an expression.
            */
            LoadExpr (CF_NONE, Expr);
            ED_FinalizeRValLoad (Expr);

            /* Push the pointer onto the stack and remember the offset
            ** (natively 4 bytes: a function pointer is a long's size)
            */
            g_push (CG_TypeOf (Expr->Type), 0);
            PtrOffs = StackPtr;
        }

    } else {
        /* Check function attributes */
        if (Expr->Sym && SymHasAttr (Expr->Sym, atNoReturn)) {
            /* For now, handle as if a return statement was encountered */
            F_ReturnFound (CurrentFunc);
        }
    }

    /* 1.5: a struct or union result by a hidden address (spec/abi-65816.md
    ** sections 3 and 4): its space is a temporary of the caller's, which
    ** lives until the end of the full expression; its address goes in A (and
    ** X) and every argument on the stack
    */
    if (HiddenRet (Expr->Type)) {
        RetTmp = (int) g_tmpspace (SizeOf (GetFuncReturnType (Expr->Type)));
    }

    /* Parse the argument list and pass them to the called function */
    ArgSize = FunctionArgList (Func, Expr, IsFuncPtr? &PullSlot : 0);

    if (ArgSize > 0xFF && (Func->Flags & FD_VARIADIC) != 0) {
        Error ("Total size of all arguments passed to a variadic function cannot exceed 255 bytes");
    }

    /* We need the closing paren here */
    ConsumeRParen ();

    /* oocc: natively, through r0 and __callr0 (spec/abi-65816.md section 7):
    ** the pointer (from its stack copy or where it lives) into r0, then the
    ** first argument into A (and X), so evaluating it can't overwrite r0.
    */
    if (IsFuncPtr) {
        if (PtrOnStack) {
            g_getlocal (CG_TypeOf (Expr->Type), PtrOffs);
        } else {
            LoadExpr (CF_NONE, Expr);
        }
        g_callind (PullSlot, ArgSize, RetTmp);
        if (PtrOnStack) {
            g_drop (SIZEOF_FUNCPTR);
            pop (CG_TypeOf (Expr->Type));
        }
        ++Expr->Type;

    } else {
        /* Normal function */
        if (RetTmp >= 0) {
            g_tmpspaceaddr ((unsigned) RetTmp);
        }
        g_call (CG_CallFlags (Expr->Type), (const char*) Expr->Name, ArgSize);
    }

    /* The function result is an rvalue in the primary register */
    ED_FinalizeRValLoad (Expr);
    ReturnType = GetFuncReturnType (Expr->Type);

    /* oocc#123: a long long result came back in its space, by the hidden
    ** address: into rq from there
    */
    if (RetTmp >= 0 && IsClassInt (ReturnType) && IsRankLongLong (ReturnType)) {
        g_tmpgetllong ((unsigned) RetTmp);
    }

    /* Handle struct/union specially */
    if (IsClassStruct (ReturnType)) {
        /* If there is no replacement type, then it is just the address */
        if (ReturnType == GetStructReplacementType (ReturnType)) {
            /* Dereference it */
            ED_IndExpr (Expr);
            ED_MarkExprAsRVal (Expr);
        }
    }

    Expr->Type = ReturnType;

    /* We assume all function calls had side effects */
    Expr->Flags |= E_SIDE_EFFECTS;
}



static void BareUnused (ExprDesc* Expr, unsigned long First)
/* oocc#8 (plans/unused-warn.md's M1): Expr, its tokens from First up to
** CurTok, has a value that isn't used: if it is a plain store to a variable,
** in parentheses or last after commas (BareSym), the read that naming the
** variable counted is taken back, as for a plain store that is a whole
** statement (hie1), and as gcc's -Wunused-but-set-variable has it:
** "(x = g);", "(x = g), y;" and "b = (x = g, 3);" don't read x.
*/
{
    if (Expr->BareSym != 0 && Expr->BareFirst == First && Expr->BareNext == CurTokNum) {
        if (Expr->BareSym->Reads > 0) {
            --Expr->BareSym->Reads;
        }
        Expr->BareSym = 0;
    }
}



static void StructField (ExprDesc* Expr, const char* Name);



static void Primary (ExprDesc* E)
/* This is the lowest level of the expression parser. */
{
    SymEntry* Sym;
    ExprFlags Flags = E->Flags & E_MASK_KEEP_MAKE;

    /* oocc: no variable holds the result unless it is one named here */
    E->StoreSym = 0;

    /* oocc#117: a message, [receiver selector], and @selector (m) */
    if (ObjC && CurTok.Tok == TOK_LBRACK) {
        ObjCMessage (E);
        E->Flags |= Flags;
        return;
    }
    if (CurTok.Tok == TOK_AT_SELECTOR) {
        ObjCSelector (E);
        E->Flags |= Flags;
        return;
    }
    if (CurTok.Tok == TOK_AT_PROTOCOL && NextTok.Tok == TOK_LPAREN) {
        /* oocc#187: @protocol (P) */
        ObjCProtocolExpr (E);
        E->Flags |= Flags;
        return;
    }

    if (CurTok.Tok == TOK_AT && (NextTok.Tok == TOK_SCONST || NextTok.Tok == TOK_WCSCONST)) {
        /* oocc#189: @"..." */
        ObjCStringExpr (E);
        E->Flags |= Flags;
        return;
    }

    /* oocc#185: an Objective-C '@' construct, refused for now: the constant 0 */
    if (TokIsObjC (&CurTok)) {
        ObjCRefuse (OBJC_EXPR, E);
        E->Flags |= Flags;
        return;
    }

    switch (CurTok.Tok) {

        case TOK_LPAREN: {
            /* Process parenthesized subexpression by calling the whole parser
            ** recursively.
            */
            unsigned long Open = CurTokNum;
            NextToken ();
            hie0 (E);
            /* oocc#8: a plain store in parentheses is still one (BareUnused) */
            if (E->BareSym != 0 && E->BareFirst == Open + 1 && E->BareNext == CurTokNum &&
                CurTok.Tok == TOK_RPAREN) {
                E->BareFirst = Open;
                E->BareNext = CurTokNum + 1;
            }
            ConsumeRParen ();
            break;
        }

        case TOK_BOOL_AND:
            /* A computed goto label address */
            if (IS_Get (&Standard) >= STD_CC65) {
                SymEntry* Entry;
                NextToken ();
                Entry = AddLabelSym (CurTok.Ident, SC_REF | SC_GOTO_IND);
                /* output its label */
                E->Flags = E_RTYPE_RVAL | E_LOC_CODE | E_ADDRESS_OF;
                E->Name = Entry->V.L.Label;
                E->Type = type_void_p;
                NextToken ();
            } else {
                Error ("Computed gotos are a C extension, not supported with this --standard");
                ED_MakeConstAbsInt (E, 1);
            }
            break;

        case TOK_IDENT:
            /* oocc#186: in an Objective-C instance method, an instance
            ** variable by its bare name: self->name
            */
            if (ObjC && ObjCIvarAhead (CurTok.Ident)) {
                ident Name;
                strcpy (Name, CurTok.Ident);
                NextToken ();
                Sym = FindSym ("self");
                CHECK (Sym != 0);
                Sym->Flags |= SC_REF;
                ++Sym->Reads;
                E->Sym   = Sym;
                E->Type  = Sym->Type;
                E->Flags = E_LOC_STACK | E_RTYPE_LVAL | Flags;
                E->IVal  = Sym->V.Offs;
                StructField (E, Name);
                return;
            }

            /* Identifier. Get a pointer to the symbol table entry */
            Sym = E->Sym = FindSym (CurTok.Ident);

            /* Is the symbol known? */
            if (Sym) {

                /* Check for illegal symbol types */
                CHECK ((Sym->Flags & SC_TYPEMASK) != SC_LABEL);
                if ((Sym->Flags & SC_TYPEMASK) == SC_TYPEDEF) {
                    /* Cannot use type symbols */
                    Error ("Variable identifier expected");
                    /* Assume an int type to make E valid */
                    E->Flags = E_LOC_STACK | E_RTYPE_LVAL;
                    E->Type  = type_int;
                    /* Skip the erroneous token */
                    NextToken ();
                    break;
                }

                /* Skip the name token */
                NextToken ();

                /* Mark the symbol as referenced */
                Sym->Flags |= SC_REF;
                UnrollNamed (Sym);      /* oocc#127: -O2's halving */

                /* oocc 1.10: a function's name not followed by a call's
                ** "(" is used other than as a direct call's callee (its
                ** address taken, kept in an initializer): -O's inlining
                ** keeps its out-of-line copy (oocc#126)
                */
                if (IsTypeFunc (Sym->Type) && CurTok.Tok != TOK_LPAREN) {
                    Sym->Flags |= SC_ADDRUSE;
                }

                /* oocc: and count it read; a plain store to it takes that back
                ** (hie1, plans/unused-warn.md)
                */
                ++Sym->Reads;
                E->StoreSym = Sym;

                /* The expression type is the symbol type */
                E->Type = Sym->Type;

                /* Check for legal symbol types */
                if ((Sym->Flags & SC_CONST) == SC_CONST) {
                    /* Enum or some other numeric constant */
                    E->Flags = E_LOC_NONE | E_RTYPE_RVAL;
                    E->IVal  = Sym->V.ConstVal;
                } else if ((Sym->Flags & SC_STORAGEMASK) == SC_AUTO ||
                           (Sym->Flags & SC_STORAGEMASK) == SC_REGISTER) {
                    /* Local variable. oocc: natively a variadic function's
                    ** parameters are at fixed offsets, as any function's (spec
                    ** section 3). A register parameter is an auto: one is
                    ** seen here only in its prototype's scope, as a
                    ** definition's are autos before its body (function.c);
                    ** there are no register variables natively
                    ** (plans/clean-fork.md, unit 3).
                    */
                    E->Flags = E_LOC_STACK | E_RTYPE_LVAL;
                    E->IVal  = Sym->V.Offs;
                } else if ((Sym->Flags & SC_TYPEMASK) == SC_FUNC) {
                    /* Function */
                    E->Flags = E_LOC_GLOBAL | E_RTYPE_LVAL;
                    E->Name  = (uintptr_t) Sym->Name;
                } else if (SymIsGlobal (Sym)) {
                    /* Global variable */
                    E->Flags = E_LOC_GLOBAL | E_RTYPE_LVAL;
                    E->Name  = (uintptr_t) Sym->Name;
                } else if ((Sym->Flags & SC_STORAGEMASK) == SC_STATIC) {
                    /* Local static variable */
                    E->Flags = E_LOC_STATIC | E_RTYPE_LVAL;
                    E->Name  = Sym->V.L.Label;
                } else {
                    /* Other */
                    E->Flags = E_LOC_STATIC | E_RTYPE_LVAL;
                    E->Name  = Sym->V.Offs;
                }

                /* We've made all variables lvalues above. However, this is
                ** not always correct: An array is actually the address of its
                ** first element, which is an rvalue, and a function is an
                ** rvalue, too, because we cannot store anything in a function.
                ** So fix the flags depending on the type.
                */
                if (IsTypeArray (E->Type)) {
                    /* oocc: an array declared register may not become a
                    ** pointer to its first element (C11 6.3.2.1), as gcc
                    ** refuses it, unless it isn't evaluated (sizeof) or is
                    ** subscripted (which gcc allows, as an extension)
                    */
                    if (SymIsRegDecl (Sym) &&
                        (Flags & E_EVAL_UNEVAL) != E_EVAL_UNEVAL &&
                        CurTok.Tok != TOK_LBRACK) {
                        Error ("Cannot take the address of a register variable");
                    }
                    ED_AddrExpr (E);
                } else if (IsTypeFunc (E->Type)) {
                    /* In cc65 mode we cannot call or take the address of
                    ** main().
                    */
                    if (IS_Get (&Standard) == STD_CC65 &&
                        strcmp (Sym->Name, "main") == 0) {
                        /* Adjust the error message depending on a call or an
                        ** address operation.
                        */
                        if (CurTok.Tok == TOK_LPAREN) {
                            Error ("'main' must not be called recursively");
                        } else {
                            Error ("The address of 'main' cannot be taken");
                        }
                    }
                    ED_AddrExpr (E);
                }

            } else {

                /* We did not find the symbol. Remember the name, then skip it */
                ident Ident;
                strcpy (Ident, CurTok.Ident);
                NextToken ();

                /* IDENT is either an auto-declared function or an undefined variable. */
                if (CurTok.Tok == TOK_LPAREN) {
                    /* C99 doesn't allow calls to undeclared functions, so
                    ** generate an error and otherwise a warning. Declare a
                    ** function returning int. For that purpose, prepare a
                    ** function signature for a function having an empty param
                    ** list and returning int.
                    */
                    if (IS_Get (&Standard) >= STD_C99) {
                        Error ("Call to undeclared function '%s'", Ident);
                    } else {
                        Warning ("Call to undeclared function '%s'", Ident);
                    }
                    Sym = AddGlobalSym (Ident, GetImplicitFuncType(), SC_REF | SC_FUNC);
                    E->Type  = Sym->Type;
                    E->Flags = E_LOC_GLOBAL | E_RTYPE_RVAL;
                    E->Name  = (uintptr_t) Sym->Name;
                } else {
                    /* Undeclared Variable */
                    Error ("Undeclared identifier '%s'", Ident);
                    Sym = AddLocalSym (Ident, type_int, SC_AUTO | SC_REF, 0);
                    /* oocc: read, so that the error isn't followed by a warning */
                    ++Sym->Reads;
                    E->Flags = E_LOC_STACK | E_RTYPE_LVAL;
                    E->Type  = type_int;
                }

                E->Sym = Sym;
            }
            break;

        case TOK_SCONST:
        case TOK_WCSCONST:
            /* String literal */
            if ((Flags & E_EVAL_UNEVAL) != E_EVAL_UNEVAL) {
                E->V.LVal = UseLiteral (CurTok.SVal);
            } else {
                E->V.LVal = CurTok.SVal;
            }
            E->Type  = GetCharArrayType (GetLiteralSize (CurTok.SVal));
            E->Flags = E_LOC_LITERAL | E_RTYPE_RVAL | E_ADDRESS_OF;
            E->IVal  = 0;
            E->Name  = GetLiteralLabel (CurTok.SVal);
            NextToken ();
            break;

        case TOK_ICONST:
        case TOK_CCONST:
        case TOK_WCCONST:
            /* Character and integer constants */
            E->IVal  = CurTok.IVal;
            E->Flags = E_LOC_NONE | E_RTYPE_RVAL;
            E->Type  = CurTok.Type;
            NextToken ();
            break;

        case TOK_FCONST:
            /* Floating point constant */
            E->V.FVal = CurTok.FVal;
            E->Flags  = E_LOC_NONE | E_RTYPE_RVAL;
            E->Type   = CurTok.Type;
            NextToken ();
            break;

        case TOK_ASM:
            /* ASM statement */
            AsmStatement ();
            E->Flags = E_RTYPE_RVAL | E_EVAL_MAYBE_UNUSED | E_SIDE_EFFECTS;
            E->Type  = type_void;
            break;

        case TOK_A:
            /* Register pseudo variable */
            SetSQPFlags (SQP_KEEP_A);
            E->Type  = type_uchar;
            E->Flags = E_LOC_PRIMARY | E_RTYPE_LVAL;
            NextToken ();
            break;

        case TOK_AX:
            /* Register pseudo variable */
            SetSQPFlags (SQP_KEEP_AX);
            E->Type  = type_uint;
            E->Flags = E_LOC_PRIMARY | E_RTYPE_LVAL;
            NextToken ();
            break;

        case TOK_EAX:
            /* Register pseudo variable */
            SetSQPFlags (SQP_KEEP_EAX);
            E->Type  = type_ulong;
            E->Flags = E_LOC_PRIMARY | E_RTYPE_LVAL;
            NextToken ();
            break;

        default:
            /* Illegal primary. Be sure to skip the token to avoid endless
            ** error loops.
            */
            if (CurTok.Tok == TOK_LCURLY) {
                /* Statement block */
                NextToken ();
                Error ("Expression expected");
                E->Flags |= E_EVAL_MAYBE_UNUSED;
                hie0 (E);
                if (CurTok.Tok == TOK_RCURLY) {
                    NextToken ();
                }
                break;
            } else {
                /* Let's see if this is a C99-style declaration */
                DeclSpec Spec;
                ParseDeclSpec (&Spec, TS_DEFAULT_TYPE_NONE | TS_FUNCTION_SPEC, SC_AUTO);

                if ((Spec.Flags & DS_TYPE_MASK) != DS_NONE) {
                    Error ("Mixed declarations and code are not supported in cc65");
                    SmartErrorSkip (0);
                } else {
                    Error ("Expression expected");
                    E->Flags |= E_EVAL_MAYBE_UNUSED;
                    NextToken ();
                }
            }
            ED_MakeConstAbsInt (E, 1);
            break;
    }

    E->Flags |= Flags;
}



static void StructRef (ExprDesc* Expr)
/* Process struct/union field after . or ->. */
{
    ident Name;

    /* Skip the token and check for an identifier */
    NextToken ();
    if (CurTok.Tok != TOK_IDENT) {
        Error ("Identifier expected for %s member", GetBasicTypeName (Expr->Type));
        /* Make the expression an integer at address zero */
        ED_MakeConstAbs (Expr, 0, type_int);
        return;
    }

    /* Get the symbol table entry and check for a struct/union field */
    strcpy (Name, CurTok.Ident);
    NextToken ();
    StructField (Expr, Name);
}



static void StructField (ExprDesc* Expr, const char* Name)
/* The member Name of the struct or union Expr, or of the one it points to
** (oocc#186: StructRef's, after its name; an Objective-C instance variable
** by its bare name, self's)
*/
{
    Type* FinalType;
    TypeCode Q;

    const SymEntry Field = FindStructField (Expr->Type, Name);
    if (Field.Type == 0) {
        Error ("No field named '%s' found in '%s'", Name, GetFullTypeName (Expr->Type));
        /* Make the expression an integer at address zero */
        ED_MakeConstAbs (Expr, 0, type_int);
        return;
    }

    if (IsTypePtr (Expr->Type)) {

        /* pointer->field */
        if (!ED_IsQuasiConst (Expr) && !ED_IsLocPrimary (Expr)) {
            /* If we have a non-const struct/union pointer that is not in the
            ** primary yet, load its content now to get the base address.
            */
            LoadExpr (CF_NONE, Expr);
            ED_FinalizeRValLoad (Expr);
        }
        /* Dereference the address expression */
        ED_IndExpr (Expr);

    } else if (ED_IsRVal (Expr)       &&
               ED_IsLocPrimary (Expr) &&
               Expr->Type == GetStructReplacementType (Expr->Type)) {

        /* A struct/union is usually an lvalue. If not, it is a struct/union
        ** passed in the primary register, which is usually the result returned
        ** from a function. However, it is possible that this rvalue is the
        ** result of certain kind of operations on an lvalue such as assignment,
        ** and there are no reasons to disallow such use cases. So we just rely
        ** on the check upon function returns to catch the unsupported cases and
        ** dereference the rvalue address of the struct/union here all the time.
        */
        ED_IndExpr (Expr);
        /* oocc (N4): natively, its members are no lvalues, though loaded
        ** as ones: (c ? s : t).m = 1, its arms not loaded as the result is
        ** unused, is refused (upstream stores through what the primary
        ** holds, UPSTREAM-BUGS.md)
        */
        Expr->Flags |= E_NOT_LVAL;

    } else if (!ED_IsLocQuasiConst (Expr) && !ED_IsLocPrimaryOrExpr (Expr)) {
        /* Load the base address into the primary (and use it as a reference
        ** later) if it's not quasi-const or in the primary already.
        */
        LoadExpr (CF_NONE, Expr);
    }

    /* Clear the tested flag set during loading */
    ED_MarkAsUntested (Expr);

    /* The type is the field type plus any qualifiers from the struct/union */
    if (IsClassStruct (Expr->Type)) {
        Q = GetQualifier (Expr->Type);
    } else {
        Q = GetQualifier (Indirect (Expr->Type));
    }
    if (GetQualifier (Field.Type) == (GetQualifier (Field.Type) | Q)) {
        FinalType = Field.Type;
    } else {
        FinalType = TypeDup (Field.Type);
        FinalType->C |= Q;
        /* oocc 1.5: an array member of a __far struct has __far elements
        ** (spec/abi-65816.md 9.10)
        */
        if ((Q & T_QUAL_FARDATA) != 0) {
            Type* T = FinalType;
            while (IsTypeArray (T)) {
                ++T;
                T->C |= T_QUAL_FARDATA;
            }
        }
    }

    if ((IsTypeArray (Field.Type) ||
         (IsClassStruct (Field.Type) && GetStructReplacementType (Field.Type) == Field.Type)) &&
        ED_IsRVal (Expr) && ED_IsLocPrimary (Expr) && !IsTypePtr (Expr->Type) &&
        !ED_IsUneval (Expr)) {
        /* oocc (H2): natively, an array member of a struct carried in A (and
        ** X), or a member that is a struct of 3 bytes (carried by its address,
        ** IsStructByAddr), is reached through the struct's copy in a temporary
        ** on the stack: the primary is its address, and the member is at its
        ** offset there, as in any struct reached by its address (upstream
        ** takes the struct's value for the member's address, UPSTREAM-BUGS.md).
        ** Unevaluated (sizeof's operand, a dead arm) no code is kept, and no
        ** temporary is made.
        */
        g_tmpaddr (CG_TypeOf (GetStructReplacementType (Expr->Type)));
        ED_IndExpr (Expr);
        Expr->Flags |= E_NOT_LVAL;
    }

    if (ED_IsRVal (Expr) && ED_IsLocPrimary (Expr) && !IsTypePtr (Expr->Type)) {

        CGFlags Flags = 0;
        unsigned BitOffs;

        /* Get the size of the type */
        unsigned StructSize = SizeOf (Expr->Type);
        unsigned FieldSize  = SizeOf (Field.Type);

        /* Safety check (oocc, H3: natively, a bit-field's by its bits, not
        ** its declared type's size: a long one may start past byte 0 of a
        ** 4-byte struct; upstream stops, UPSTREAM-BUGS.md)
        */
        if (SymIsBitField (&Field)) {
            CHECK (Field.V.Offs * CHAR_BITS + Field.Type->A.B.Offs + Field.Type->A.B.Width <=
                   StructSize * CHAR_BITS);
        } else {
            CHECK (Field.V.Offs + FieldSize <= StructSize);
        }

        /* The type of the operation depends on the type of the struct/union */
        switch (StructSize) {
            case 1:
                Flags = CF_CHAR | CF_UNSIGNED | CF_CONST;
                break;
            case 2:
                Flags = CF_INT  | CF_UNSIGNED | CF_CONST;
                break;
            case 3:
                /* FALLTHROUGH */
            case 4:
                Flags = CF_LONG | CF_UNSIGNED | CF_CONST;
                break;
            default:
                Internal ("Invalid '%s' size: %u", GetFullTypeName (Expr->Type), StructSize);
                break;
        }

        /* Generate a shift to get the field in the proper position in the
        ** primary. For bit fields, mask the value.
        */
        BitOffs = Field.V.Offs * CHAR_BITS;
        if (SymIsBitField (&Field)) {
            /* oocc (N4, plans/struct-rvalue.md): natively, the field is
            ** extracted as a load from memory extracts it (shifted down,
            ** masked at its promoted type's width, its sign extended), and
            ** the value is then that promoted type, so no load extracts it
            ** a second time. Upstream shifts and masks here at the int's
            ** width, unsigned, and keeps the bit-field's type, so that a
            ** load shifts it again (UPSTREAM-BUGS.md).
            */
            const Type* PType = IntPromotion (FinalType);
            if (ED_IsUneval (Expr)) {
                /* oocc (H5): unevaluated, sizeof's operand perhaps, the
                ** bit-field keeps its type, so that sizeof refuses it as
                ** it does a named struct's; no code is kept
                */
                Expr->Type = FinalType;
                return;
            }
            g_extractbitfield (Flags, CG_TypeOf (PType) | CF_UNSIGNED, IsSignSigned (FinalType),
                               BitOffs + FinalType->A.B.Offs, FinalType->A.B.Width);
            Expr->Type = PType;
            return;
        } else {
            g_asr (Flags, BitOffs);
            /* oocc (N4): natively, the bytes above the member are cleared or
            ** filled with its sign, as its type says, unless the shift left
            ** zeros there already (an unsigned member at the top of a struct
            ** of 2 or 4 bytes; a 1-byte struct's high byte may be its sign,
            ** as a "?:" loads it as a signed char). Upstream leaves its
            ** neighbours there: a char member of a 2-byte struct is read as
            ** 16 bits (UPSTREAM-BUGS.md).
            */
            if (IsClassInt (FinalType) &&
                (IsSignSigned (FinalType) || StructSize == 1 ||
                 Field.V.Offs + FieldSize < StructSize)) {
                g_typecast (CG_TypeOf (FinalType), Flags & ~CF_CONST);
            }
        }

        /* Use the new type */
        Expr->Type = FinalType;

    } else {

        /* Set the struct/union field offset */
        Expr->IVal += Field.V.Offs;

        /* Use the new type */
        Expr->Type = FinalType;

        /* The usual rules for variables with respect to the reference types
        ** apply to struct/union fields as well: If a field is an array, it is
        ** virtually an rvalue address, otherwise it's an lvalue reference. (A
        ** function would also be an rvalue address, but a struct/union cannot
        ** contain functions).
        */
        if (IsTypeArray (Expr->Type)) {
            /* oocc (H6): natively, an array member of a struct that is no
            ** lvalue keeps that mark, so that & refuses it
            */
            int NotLVal = !ED_IsModifiable (Expr);
            ED_AddrExpr (Expr);
            if (NotLVal) {
                Expr->Flags |= E_NOT_LVAL;
            }
        }

    }
}



static void hie11 (ExprDesc *Expr)
/* Handle compound types (structs and arrays) */
{
    /* Evaluate the lhs */
    Primary (Expr);

    /* Its postfix operators */
    PostfixOps (Expr);
}



void PostfixOps (ExprDesc* Expr)
/* oocc#122: the postfix operators after a primary expression, or after a
** compound literal (TypeCast): [], (), ., ->, ++ and --
*/
{
    /* Name value used in invalid function calls */
    static const char IllegalFunc[] = "illegal_function_call";

    /* Check for a rhs */
    while (CurTok.Tok == TOK_INC    || CurTok.Tok == TOK_DEC    ||
           CurTok.Tok == TOK_LBRACK || CurTok.Tok == TOK_LPAREN ||
           CurTok.Tok == TOK_DOT    || CurTok.Tok == TOK_PTR_REF) {

        /* oocc: the variable that holds the result, kept only for a member
        ** of it or an element of it, an array (plans/unused-warn.md)
        */
        SymEntry* StoreSym = Expr->StoreSym;
        int KeepStore = 0;

        switch (CurTok.Tok) {

            case TOK_LBRACK:
                /* Array reference */
                KeepStore = IsTypeArray (Expr->Type);
                parseadd (Expr, 1);
                break;

            case TOK_LPAREN:
                /* Function call */
                if (!IsTypeFuncLike (Expr->Type)) {
                    /* Not a function or function pointer */
                    Error ("Illegal function call");
                    /* Force the type to be a implicitly defined function, one
                    ** returning an int and taking any number of arguments.
                    ** Since we don't have a name, invent one.
                    */
                    ED_MakeConstAbs (Expr, 0, GetImplicitFuncType ());
                    Expr->Name = (uintptr_t) IllegalFunc;
                }
                /* Call the function */
                FunctionCall (Expr);
                break;

            case TOK_DOT:
                if (!IsClassStruct (Expr->Type)) {
                    Error ("Struct or union expected");
                }
                KeepStore = 1;
                StructRef (Expr);
                break;

            case TOK_PTR_REF:
                /* If we have an array, convert it to pointer to first element */
                if (IsTypeArray (Expr->Type)) {
                    Expr->Type = ArrayToPtr (Expr->Type);
                }
                if (!IsClassPtr (Expr->Type) || !IsClassStruct (Indirect (Expr->Type))) {
                    Error ("Struct pointer or union pointer expected");
                }
                StructRef (Expr);
                break;

            case TOK_INC:
                PostInc (Expr);
                break;

            case TOK_DEC:
                PostDec (Expr);
                break;

            default:
                Internal ("Invalid token in hie11: %d", CurTok.Tok);

        }
        Expr->StoreSym = KeepStore? StoreSym : 0;

        /* oocc: an array member or element of an object declared register
        ** may not become a pointer either (Primary), but may be subscripted
        */
        if (KeepStore && StoreSym != 0 && SymIsRegDecl (StoreSym) &&
            IsTypeArray (Expr->Type) && CurTok.Tok != TOK_LBRACK &&
            !ED_IsUneval (Expr)) {
            Error ("Cannot take the address of a register variable");
        }
    }
}



void Store (ExprDesc* Expr, const Type* StoreType)
/* Store the primary register into the location denoted by Expr. If StoreType
** is given, use this type when storing instead of Expr->Type. If StoreType
** is NULL, use Expr->Type instead.
*/
{
    CGFlags Flags;

    /* If StoreType was not given, use Expr->Type instead */
    if (StoreType == 0) {
        StoreType = Expr->Type;
    }

    /* Prepare the code generator flags */
    Flags = CG_TypeOf (StoreType) | CG_AddrModeFlags (Expr);

    /* Do the store depending on the location */
    switch (ED_GetLoc (Expr)) {

        case E_LOC_ABS:
            /* Absolute numeric addressed variable */
            g_putstatic (Flags, Expr->IVal, 0);
            break;

        case E_LOC_GLOBAL:
        case E_LOC_STATIC:
        case E_LOC_LITERAL:
        case E_LOC_CODE:
            /* Global variabl, static variable, pooled literal or code label
            ** location.
            */
            g_putstatic (Flags, Expr->Name, Expr->IVal);
            break;

        case E_LOC_STACK:
            /* Value on the stack */
            g_putlocal (Flags, Expr->IVal, 0);
            break;

        case E_LOC_PRIMARY:
            /* The primary register (value is already there) */
            break;

        case E_LOC_EXPR:
            /* An expression referenced in the primary register */
            g_putind (Flags, Expr->IVal);
            break;

        case E_LOC_NONE:
            /* We may get here as a result of previous compiler errors */
            break;

        default:
            Internal ("Invalid location in Store(): 0x%04lX", (unsigned long) ED_GetLoc (Expr));
    }

    /* Assume that each one of the stores will invalidate CC */
    ED_MarkAsUntested (Expr);
}



static void PreInc (ExprDesc* Expr)
/* Handle the preincrement operators */
{
    /* Skip the operator token */
    NextToken ();

    /* Evaluate the expression and check that it is an lvalue */
    hie10 (Expr);
    if (!ED_IsModifiable (Expr)) {
        Error ("Invalid lvalue");
        return;
    }

    /* We cannot modify const values */
    if (IsQualConst (Expr->Type)) {
        Error ("Increment of read-only variable");
    }

    /* Do the increment */
    DoInc (Expr, OA_NEED_NEW);

    /* Result is an expression, no reference */
    ED_FinalizeRValLoad (Expr);

    /* Expression has had side effects */
    Expr->Flags |= E_SIDE_EFFECTS;
}



static void PreDec (ExprDesc* Expr)
/* Handle the predecrement operators */
{
    /* Skip the operator token */
    NextToken ();

    /* Evaluate the expression and check that it is an lvalue */
    hie10 (Expr);
    if (!ED_IsModifiable (Expr)) {
        Error ("Invalid lvalue");
        return;
    }

    /* We cannot modify const values */
    if (IsQualConst (Expr->Type)) {
        Error ("Decrement of read-only variable");
    }

    /* Do the decrement */
    DoDec (Expr, OA_NEED_NEW);

    /* Result is an expression, no reference */
    ED_FinalizeRValLoad (Expr);

    /* Expression has had side effects */
    Expr->Flags |= E_SIDE_EFFECTS;
}



static void PostInc (ExprDesc* Expr)
/* Handle the postincrement operator */
{
    NextToken ();

    /* The expression to increment must be an lvalue */
    if (!ED_IsModifiable (Expr)) {
        Error ("Invalid lvalue");
        return;
    }

    /* We cannot modify const values */
    if (IsQualConst (Expr->Type)) {
        Error ("Increment of read-only variable");
    }

    /* The data type (reported if it has none) */
    CG_TypeOf (Expr->Type);

    /* We are allowed by the C standard to defer the inc operation until after
    ** the expression is used, so that we don't need to save and reload
    ** the original value.
    */

    if (ED_IsLocPrimaryOrExpr (Expr)) {

        /* Do the increment */
        DoInc (Expr, OA_NEED_OLD);

        /* Expression has had side effects */
        Expr->Flags |= E_SIDE_EFFECTS;

    } else {

        /* Defer the increment until after the value of this expression is used */
        DeferInc (Expr);

        /* The result is always an rvalue */
        ED_MarkExprAsRVal (Expr);

        /* Return the resulting expression otherwise unchanged */
        return;
    }

    /* The result is always an expression, no reference */
    ED_FinalizeRValLoad (Expr);
}



static void PostDec (ExprDesc* Expr)
/* Handle the postdecrement operator */
{
    NextToken ();

    /* The expression to decrement must be an lvalue */
    if (!ED_IsModifiable (Expr)) {
        Error ("Invalid lvalue");
        return;
    }

    /* We cannot modify const values */
    if (IsQualConst (Expr->Type)) {
        Error ("Decrement of read-only variable");
    }

    /* The data type (reported if it has none) */
    CG_TypeOf (Expr->Type);

    if (ED_IsLocPrimaryOrExpr (Expr)) {

        /* Do the decrement */
        DoDec (Expr, OA_NEED_OLD);

        /* Expression has had side effects */
        Expr->Flags |= E_SIDE_EFFECTS;

    } else {

        /* Defer the decrement until after the value of this expression is used */
        DeferDec (Expr);

        /* The result is always an rvalue */
        ED_MarkExprAsRVal (Expr);

        /* Return the resulting expression otherwise unchanged */
        return;
    }

    /* The result is always an expression, no reference */
    ED_FinalizeRValLoad (Expr);
}



static void UnaryOp (ExprDesc* Expr)
/* Handle unary -/+ and ~ */
{
    /* Remember the operator token and skip it */
    token_t Tok = CurTok.Tok;
    NextToken ();

    /* Get the expression */
    hie10 (Expr);

    /* Check for a constant numeric expression */
    if (ED_IsConstAbs (Expr)) {

        if (IsClassFloat (Expr->Type)) {
            switch (Tok) {
                case TOK_MINUS: Expr->V.FVal = FP_D_Neg (Expr->V.FVal);                             break;
                case TOK_PLUS:                                                                      break;
                case TOK_COMP:  Error ("Unary ~ operator not valid for floating point constant");   break;
                default:        Internal ("Unexpected token: %d", Tok);
            }
        } else {
            if (!IsClassInt (Expr->Type)) {
                Error ("Constant argument must have integer or float type");
                ED_MakeConstAbsInt (Expr, 1);
            }

            /* Value is numeric */
            switch (Tok) {
                case TOK_MINUS: Expr->IVal = (IValT) (0 - (UIValT) Expr->IVal); break;  /* oocc#123: wraps */
                case TOK_PLUS:                              break;
                case TOK_COMP:  Expr->IVal = ~Expr->IVal;   break;
                default:        Internal ("Unexpected token: %d", Tok);
            }

            /* Adjust the type of the expression */
            Expr->Type = IntPromotion (Expr->Type);

            /* Limit the calculated value to the range of its type */
            LimitExprValue (Expr, 1);
        }

    } else {
        CGFlags Flags;

        /* If not constant, we can only handle integer types */
        if (!IsClassInt (Expr->Type)) {
            Error ("Non-constant argument must have integer type");
            ED_MakeConstAbsInt (Expr, 1);
        }

        /* Value is not constant */
        LoadExpr (CF_NONE, Expr);

        /* Adjust the type of the expression */
        Expr->Type = IntPromotion (Expr->Type);
        TypeConversion (Expr, Expr->Type);

        /* Get code generation flags */
        Flags = CG_TypeOf (Expr->Type);

        /* Handle the operation */
        switch (Tok) {
            case TOK_MINUS: g_neg (Flags);  break;
            case TOK_PLUS:                  break;
            case TOK_COMP:  g_com (Flags);  break;
            default:        Internal ("Unexpected token: %d", Tok);
        }

        /* The result is an rvalue in the primary */
        ED_FinalizeRValLoad (Expr);
    }
}



void hie10 (ExprDesc* Expr)
/* Handle ++, --, !, unary - etc. */
{
    unsigned long Size;

    switch (CurTok.Tok) {

        case TOK_INC:
            PreInc (Expr);
            break;

        case TOK_DEC:
            PreDec (Expr);
            break;

        case TOK_PLUS:
        case TOK_MINUS:
        case TOK_COMP:
            UnaryOp (Expr);
            break;

        case TOK_BOOL_NOT:
            NextToken ();
            BoolExpr (hie10, Expr);
            if (ED_IsConstAbs (Expr)) {
                /* Constant numeric expression */
                Expr->IVal = !Expr->IVal;
            } else if (ED_IsEntityAddr (Expr)) {
                /* Address != NULL, so !Address == 0 */
                ED_MakeConstBool (Expr, 0);
            } else {
                /* Not constant, load into the primary */
                LoadExpr (CF_NONE, Expr);
                g_bneg (CG_TypeOf (Expr->Type));
                ED_FinalizeRValLoad (Expr);
                ED_TestDone (Expr);             /* bneg will set cc */
                ED_MarkZeroOne (Expr);          /* oocc#176 */
            }
            /* The result type is always boolean */
            Expr->Type = type_bool;
            break;

        case TOK_STAR:
            NextToken ();
            ExprWithCheck (hie10, Expr);
            /* oocc: what the pointer points to is in no variable named here */
            Expr->StoreSym = 0;

            /* If the expression is already a pointer to function, the
            ** additional dereferencing operator must be ignored. A function
            ** itself is represented as "pointer to function", so any number
            ** of dereference operators is legal, since the result will
            ** always be converted to "pointer to function".
            */
            if (IsTypeFuncLike (Expr->Type)) {
                /* Expression not storable */
                ED_MarkExprAsRVal (Expr);
            } else {
                IValT Offs;
                if (IsClassPtr (Expr->Type) && !IsTypeArray (Indirect (Expr->Type)) &&
                    ED_IsLocPrimary (Expr) && ED_IsRVal (Expr) && Expr->IVal == 0 &&
                    TakePtrAdd (&Offs)) {
                    /* oocc (step 2): *(p + k), the pointer in the primary
                    ** and k its offset, as p[k] (parseadd)
                    */
                    Expr->IVal = Offs;
                } else if (!ED_IsQuasiConstAddr (Expr)) {
                    /* Not a constant address, load the pointer into the primary
                    ** and make it a calculated value.
                    */
                    LoadExpr (CF_NONE, Expr);
                    ED_FinalizeRValLoad (Expr);
                }

                if (IsClassPtr (Expr->Type)) {
                    Expr->Type = Indirect (Expr->Type);
                } else {
                    Error ("Illegal indirection");
                }
                /* If the expression points to an array, then don't convert the
                ** address -- it already is the location of the first element.
                */
                if (!IsTypeArray (Expr->Type)) {
                    /* The * operator yields an lvalue reference */
                    ED_IndExpr (Expr);
                }
            }
            break;

        case TOK_AND:
            NextToken ();
            ExprWithCheck (hie10, Expr);
            /* The & operator may be applied to any lvalue, and it may be
            ** applied to functions and arrays, even if they're not lvalues.
            */
            if (IsTypeArray (Expr->Type) && (Expr->Flags & E_NOT_LVAL) != 0) {
                /* oocc (H6): natively, nor an array member of a struct that
                ** is no lvalue, or a comma's result (upstream takes it,
                ** UPSTREAM-BUGS.md)
                */
                Error ("Illegal address");
            } else if (!IsTypeFunc (Expr->Type) && !IsTypeArray (Expr->Type)) {
                /* oocc: nor of an object declared register, or a part of one
                ** (C11 6.5.3.2); an array declared register is refused where
                ** it becomes a pointer (Primary)
                */
                if (ED_IsLVal (Expr) && Expr->StoreSym != 0 &&
                    SymIsRegDecl (Expr->StoreSym) &&
                    !IsTypeArray (Expr->StoreSym->Type)) {
                    Error ("Cannot take the address of a register variable");
                }
                if (!ED_IsModifiable (Expr)) {
                    /* oocc (N4): natively, nor a struct rvalue's member */
                    Error ("Illegal address");
                    /* Continue anyway, just to avoid further warnings */
                }

                if (IsTypeBitField (Expr->Type)) {
                    Error ("Cannot take address of bit-field");
                    /* Continue anyway, just to avoid further warnings */
                    Expr->Type = GetUnderlyingType (Expr->Type);
                }
                /* The & operator yields an rvalue address (oocc, N4: natively,
                ** after the error above, a value in the primary is left as it
                ** is, typed as an address: upstream marks it as the address of
                ** the primary, which no load knows, and stops, "Internal
                ** compiler error: Unknown address type", on &f() or &(c ? x :
                ** y) as on &f().m)
                */
                if (!(ED_IsRVal (Expr) && ED_IsLocPrimary (Expr) && !ED_IsAddrExpr (Expr))) {
                    ED_AddrExpr (Expr);
                }
                /* oocc#127: a counted loop on it isn't unrolled */
                UnrollAddrTaken (Expr->Sym);
                UnrollAddrTaken (Expr->StoreSym);
            }
            Expr->Type = AddressOf (Expr->Type);
            break;

        case TOK_SIZEOF:
            NextToken ();
            if (TypeSpecAhead ()) {
                Type T[MAXTYPELEN];
                ParseType (T);
                if (CurTok.Tok == TOK_LCURLY) {
                    /* oocc#122: sizeof a compound literal, unevaluated:
                    ** its size, an array's from its list
                    */
                    CodeMark Mark;
                    ExprDesc Uneval;
                    GetCodePos (&Mark);
                    ED_Init (&Uneval);
                    ED_MarkForUneval (&Uneval);
                    g_unevaluated (1);
                    ParseCompoundLiteral (T, &Uneval);
                    PostfixOps (&Uneval);
                    g_unevaluated (0);
                    Size = ExprCheckedSizeOf (Uneval.Type);
                    RemoveCode (&Mark);
                } else {
                    Size = ExprCheckedSizeOf (T);
                }
            } else {
                /* Remember the output queue pointer */
                CodeMark Mark;
                GetCodePos (&Mark);

                /* The expression shall be unevaluated */
                ExprDesc Uneval;
                ED_Init (&Uneval);
                ED_MarkForUneval (&Uneval);
                g_unevaluated (1);
                hie10 (&Uneval);
                g_unevaluated (0);
                if (IsTypeBitField (Uneval.Type)) {
                    Error ("Cannot apply 'sizeof' to bit-field");
                    Size = 0;
                } else {
                    /* Calculate the size */
                    Size = ExprCheckedSizeOf (Uneval.Type);
                }
                /* Remove any generated code */
                RemoveCode (&Mark);
            }
            ED_MakeConstAbs (Expr, Size, type_size_t);
            ED_MarkAsUntested (Expr);
            break;

        default:
            if (TypeSpecAhead ()) {

                /* A typecast */
                TypeCast (Expr);

            } else {

                /* An expression */
                hie11 (Expr);

            }
            /* (port32's marks: TypeCast sets its own, and hie11's are the
            ** value's own, through parentheses)
            */
            return;
    }

    /* oocc#120: a unary operator makes a new value, unmarked */
    Expr->Port32 = 0;
}



static void hie_internal (const GenDesc* Ops,   /* List of generators */
                          ExprDesc* Expr,
                          void (*hienext) (ExprDesc*),
                          int* UsedGen)
/* Helper function */
{
    CodeMark Mark1;
    CodeMark Mark2;
    const GenDesc* Gen;
    token_t Tok;                        /* The operator token */
    CGFlags ltype, type;
    int lconst;                         /* Left operand is a constant */
    int rconst;                         /* Right operand is a constant */


    ExprWithCheck (hienext, Expr);

    *UsedGen = 0;
    while ((Gen = FindGen (CurTok.Tok, Ops)) != 0) {

        ExprDesc Expr2;
        const Type* LType;              /* oocc#120: the lhs's type and marks */
        unsigned LMark;
        ED_Init (&Expr2);
        Expr2.Flags |= Expr->Flags & E_MASK_KEEP_SUBEXPR;

        /* Tell the caller that we handled it's ops */
        *UsedGen = 1;

        /* All operators that call this function expect an int on the lhs */
        if (!IsClassInt (Expr->Type)) {
            Error ("Integer expression expected");
            /* To avoid further errors, make Expr a valid int expression */
            ED_MakeConstAbsInt (Expr, 1);
        }

        /* Remember the operator token, then skip it */
        Tok = CurTok.Tok;
        NextToken ();
        LType = Expr->Type;
        LMark = P32Get (Expr);

        /* Get the lhs on stack */
        GetCodePos (&Mark1);
        ltype = CG_TypeOf (Expr->Type);
        lconst = ED_IsConstAbs (Expr);
        if (lconst) {
            /* Constant value */
            GetCodePos (&Mark2);
            /* If the operator is commutative, don't push the left side, if
            ** it's a constant, since we will exchange both operands.
            */
            if ((Gen->Flags & GEN_COMM) == 0) {
                g_push (ltype | CF_CONST, Expr->IVal);
            }
        } else {
            /* Value not constant */
            LoadExpr (CF_NONE, Expr);
            GetCodePos (&Mark2);
            g_push (ltype, 0);
        }

        /* Get the right hand side */
        MarkedExprWithCheck (hienext, &Expr2);

        /* Check for a constant expression */
        rconst = (ED_IsConstAbs (&Expr2) && ED_CodeRangeIsEmpty (&Expr2));
        if (!rconst) {
            /* Not constant, load into the primary */
            LoadExpr (CF_NONE, &Expr2);
        }

        /* Check the type of the rhs */
        if (!IsClassInt (Expr2.Type)) {
            Error ("Integer expression expected");
        }

        /* oocc#120: the operands converted to their common type */
        P32Pair (LType, LMark, Expr2.Type, P32Get (&Expr2));

        /* Check for const operands */
        if (lconst && rconst) {

            /* Evaluate the result for operands */
            UIValT Val1 = (UIValT) Expr->IVal;
            UIValT Val2 = (UIValT) Expr2.IVal;

            /* Both operands are constant, remove the generated code */
            RemoveCode (&Mark1);

            /* oocc#123 (R2-2): each operand converted to the common type
            ** first, so that / and % take a signed operand of an unsigned
            ** operation as that type holds it (-1 / 2u is 0x7FFF)
            */
            if (IsClassInt (Expr->Type) && IsClassInt (Expr2.Type)) {
                const Type* Common = ArithmeticConvert (Expr->Type, Expr2.Type);
                Val1 = ValueAs ((IValT) Val1, Common);
                Val2 = ValueAs ((IValT) Val2, Common);
            }

            /* Get the type of the result */
            Expr->Type = ArithmeticConvert (Expr->Type, Expr2.Type);

            /* Handle the op differently for signed and unsigned types */
            switch (Tok) {
                case TOK_OR:
                    Expr->IVal = (Val1 | Val2);
                    break;
                case TOK_XOR:
                    Expr->IVal = (Val1 ^ Val2);
                    break;
                case TOK_AND:
                    Expr->IVal = (Val1 & Val2);
                    break;
                case TOK_STAR:
                    Expr->IVal = (Val1 * Val2);
                    break;
                case TOK_DIV:
                    if (Val2 == 0) {
                        if (!ED_IsUneval (Expr)) {
                            Warning ("Division by zero");
                        }
                        /* oocc#123: all ones of the type's width, as the
                        ** helpers give (LimitExprValue makes it the width)
                        */
                        Expr->IVal = -1;
                    } else {
                        /* Handle signed and unsigned operands differently */
                        if (IsSignSigned (Expr->Type) && (IValT) Val2 == -1) {
                            /* oocc#123: x / -1 is -x, wrapping: LLONG_MIN / -1
                            ** is LLONG_MIN, as the helpers give (the host's
                            ** own division would trap)
                            */
                            if ((IValT) Val1 == IVAL_MIN && !ED_IsUneval (Expr)) {
                                Warning ("Integer overflow in constant division");
                            }
                            Expr->IVal = (IValT) (0 - Val1);
                        } else if (IsSignSigned (Expr->Type)) {
                            Expr->IVal = ((IValT) Val1 / (IValT) Val2);
                        } else {
                            Expr->IVal = (Val1 / Val2);
                        }
                    }
                    break;
                case TOK_MOD:
                    if (Val2 == 0) {
                        if (!ED_IsUneval (Expr)) {
                            Warning ("Modulo operation with zero");
                        }
                        Expr->IVal = 0;
                    } else {
                        /* Handle signed and unsigned operands differently */
                        if (IsSignSigned (Expr->Type) && (IValT) Val2 == -1) {
                            /* oocc#123: x % -1 is 0 (the host's LLONG_MIN % -1
                            ** would trap)
                            */
                            Expr->IVal = 0;
                        } else if (IsSignSigned (Expr->Type)) {
                            Expr->IVal = ((IValT) Val1 % (IValT) Val2);
                        } else {
                            Expr->IVal = (Val1 % Val2);
                        }
                    }
                    break;
                default:
                    Internal ("hie_internal: got token 0x%X\n", Tok);
            }

            /* Limit the calculated value to the range of its type */
            LimitExprValue (Expr, 1);

        } else if (lconst && (Gen->Flags & GEN_COMM) && !rconst) {
            /* If the LHS constant is an int that fits into an unsigned char, change the
            ** codegen type to unsigned char.  If the RHS is also an unsigned char, then
            ** g_typeadjust will return unsigned int (instead of int, which would be
            ** returned without this modification).  This allows more efficient operations,
            ** but does not affect correctness for the same reasons explained in g_typeadjust.
            */
            if (ltype == CF_INT && Expr->IVal >= 0 && Expr->IVal < 256) {
                ltype = CF_CHAR | CF_UNSIGNED;
            }

            /* The left side is constant, the right side is not, and the
            ** operator allows swapping the operands. We haven't pushed the
            ** left side onto the stack in this case, and will reverse the
            ** operation because this allows for better code.
            */
            CGFlags rtype = ltype | CF_CONST;
            ltype = CG_TypeOf (Expr2.Type); /* Expr2 is now left */
            type = CF_CONST;
            if ((Gen->Flags & GEN_NOPUSH) == 0) {
                g_push (ltype, 0);
            } else {
                ltype |= CF_PRIMARY;        /* Value is in register */
            }

            /* Determine the type of the operation result. */
            type |= g_typeadjust (ltype, rtype);
            Expr->Type = ArithmeticConvert (Expr->Type, Expr2.Type);

            /* Generate code */
            Gen->Func (type, Expr->IVal);

            /* We have an rvalue in the primary now */
            ED_FinalizeRValLoad (Expr);

        } else {

            /* If the right hand side is constant, and the generator function
            ** expects the lhs in the primary, remove the push of the primary
            ** now.
            */
            CGFlags rtype = CG_TypeOf (Expr2.Type);
            type = 0;
            if (rconst) {
                /* As above, but for the RHS. */
                if (rtype == CF_INT && Expr2.IVal >= 0 && Expr2.IVal < 256) {
                    rtype = CF_CHAR | CF_UNSIGNED;
                }
                /* Second value is constant - check for div */
                type |= CF_CONST;
                rtype |= CF_CONST;
                if (Expr2.IVal == 0 && !ED_IsUneval (Expr)) {
                    if (Tok == TOK_DIV) {
                        Warning ("Division by zero");
                    } else if (Tok == TOK_MOD) {
                        Warning ("Modulo operation with zero");
                    }
                }
                if ((Gen->Flags & GEN_NOPUSH) != 0) {
                    RemoveCode (&Mark2);
                    ltype |= CF_PRIMARY;    /* Value is in register */
                }
            }

            /* Determine the type of the operation result. */
            type |= g_typeadjust (ltype, rtype);
            Expr->Type = ArithmeticConvert (Expr->Type, Expr2.Type);

            /* Generate code */
            Gen->Func (type, Expr2.IVal);

            /* We have an rvalue in the primary now */
            ED_FinalizeRValLoad (Expr);
        }

        /* oocc#120: the result's marks */
        P32Result (Expr, Tok, LType, LMark, &Expr2);

        /* Propagate viral flags */
        ED_PropagateFrom (Expr, &Expr2);
    }
}



static void hie_compare (const GenDesc* Ops,    /* List of generators */
                         ExprDesc* Expr,
                         void (*hienext) (ExprDesc*))
/* Helper function for the compare operators */
{
    CodeMark Mark1;
    CodeMark Mark2;
    const GenDesc* Gen;
    token_t Tok;                        /* The operator token */
    CGFlags ltype;
    int rconst;                         /* Operand is a constant */


    ExprWithCheck (hienext, Expr);

    while ((Gen = FindGen (CurTok.Tok, Ops)) != 0) {

        ExprDesc Expr2;
        ED_Init (&Expr2);
        Expr2.Flags |= Expr->Flags & E_MASK_KEEP_SUBEXPR;

        /* Remember the generator function */
        void (*GenFunc) (CGFlags, UIValT) = Gen->Func;

        /* Remember the operator token, then skip it */
        Tok = CurTok.Tok;
        NextToken ();

        /* If lhs is a function, convert it to the address of the function */
        if (IsTypeFunc (Expr->Type)) {
            Expr->Type = AddressOf (Expr->Type);
        }

        /* Get the lhs on stack */
        GetCodePos (&Mark1);
        ltype = CG_TypeOf (Expr->Type);
        if (ED_IsConstAbs (Expr)) {
            /* Numeric constant value */
            GetCodePos (&Mark2);
            g_push (ltype | CF_CONST, Expr->IVal);
        } else {
            /* Value not numeric constant */
            LoadExpr (CF_NONE, Expr);
            GetCodePos (&Mark2);
            g_push (ltype, 0);
        }

        /* Get the right hand side */
        MarkedExprWithCheck (hienext, &Expr2);

        /* If rhs is a function, convert it to the address of the function */
        if (IsTypeFunc (Expr2.Type)) {
            Expr2.Type = AddressOf (Expr2.Type);
        }

        /* oocc#120: the operands converted to their common type */
        P32Pair (Expr->Type, P32Get (Expr), Expr2.Type, P32Get (&Expr2));

        /* Check for a numeric constant expression */
        rconst = (ED_IsConstAbs (&Expr2) && ED_CodeRangeIsEmpty (&Expr2));
        if (!rconst) {
            /* Not numeric constant, load into the primary */
            LoadExpr (CF_NONE, &Expr2);
        }

        /* Check if operands have allowed types for this operation */
        if (!IsRelationType (Expr->Type) || !IsRelationType (Expr2.Type)) {
            /* Output only one message even if both sides are wrong */
            TypeCompatibilityDiagnostic (Expr->Type, Expr2.Type, 1,
                "Comparing types '%s' with '%s' is invalid");
            /* Avoid further errors */
            ED_MakeConstAbsInt (Expr, 0);
            ED_MakeConstAbsInt (&Expr2, 0);
        }

        /* Some operations aren't allowed on function pointers */
        if ((Gen->Flags & GEN_NOFUNC) != 0) {
            if ((IsTypeFuncPtr (Expr->Type) || IsTypeFuncPtr (Expr2.Type))) {
                /* Output only one message even if both sides are wrong */
                Error ("Cannot use function pointers in this relation operation");
                /* Avoid further errors */
                ED_MakeConstAbsInt (Expr, 0);
                ED_MakeConstAbsInt (&Expr2, 0);
            }
        }

        /* Make sure, the types are compatible */
        if (IsClassInt (Expr->Type)) {
            if (!IsClassInt (Expr2.Type) && !ED_IsNullPtr (Expr)) {
                if (IsClassPtr (Expr2.Type)) {
                    TypeCompatibilityDiagnostic (Expr->Type, PtrConversion (Expr2.Type), 0,
                        "Comparing integer '%s' with pointer '%s'");
                } else {
                    TypeCompatibilityDiagnostic (Expr->Type, Expr2.Type, 1,
                        "Comparing types '%s' with '%s' is invalid");
                }
            }
        } else if (IsClassPtr (Expr->Type)) {
            if (IsClassPtr (Expr2.Type) &&
                IsTypeFuncPtr (PtrConversion (Expr->Type)) != IsTypeFuncPtr (PtrConversion (Expr2.Type)) &&
                !ED_IsNullPtr (Expr) && !ED_IsNullPtr (&Expr2)) {
                /* oocc: answer 1, as in typeconv.c's FuncDataPtrMix */
                Error ("Natively, a function pointer and a data pointer can't be compared");
            } else if (IsClassPtr (Expr2.Type)) {
                /* Pointers are allowed in comparison */
                if (TypeCmp (Expr->Type, Expr2.Type).C < TC_VOID_PTR &&
                    !ObjCPtrConvertible (PtrConversion (Expr->Type), PtrConversion (Expr2.Type)) &&
                    !ObjCPtrConvertible (PtrConversion (Expr2.Type), PtrConversion (Expr->Type))) {
                    /* Warn about distinct pointer types (oocc#186: but
                    ** Objective-C's, related, compare as they are)
                    */
                    TypeCompatibilityDiagnostic (PtrConversion (Expr->Type), PtrConversion (Expr2.Type), 0,
                        "Distinct pointer types comparing '%s' with '%s'");
                }
            } else if (!ED_IsNullPtr (&Expr2)) {
                if (IsClassInt (Expr2.Type)) {
                    TypeCompatibilityDiagnostic (PtrConversion (Expr->Type), Expr2.Type, 0,
                        "Comparing pointer type '%s' with integer type '%s'");
                } else {
                    TypeCompatibilityDiagnostic (Expr->Type, Expr2.Type, 1,
                        "Comparing types '%s' with '%s' is invalid");
                }
            }
        }

        /* Check for numeric constant operands */
        if ((ED_IsEntityAddr (Expr) && ED_IsNullPtr (&Expr2)) ||
            (ED_IsNullPtr (Expr) && ED_IsEntityAddr (&Expr2))) {

            /* Object addresses are inequal to null pointer */
            Expr->IVal = (Tok != TOK_EQ);
            if (ED_IsNullPtr (&Expr2)) {
                if (Tok == TOK_LT || Tok == TOK_LE) {
                    Expr->IVal = 0;
                }
            } else {
                if (Tok == TOK_GT || Tok == TOK_GE) {
                    Expr->IVal = 0;
                }
            }

            /* Get rid of unwanted flags */
            ED_MakeConstBool (Expr, Expr->IVal);

            /* The result is constant, this is suspicious when not in
            ** preprocessor mode.
            */
            WarnConstCompareResult (Expr);

            if (ED_CodeRangeIsEmpty (&Expr2)) {
                /* Both operands are static, remove the load code */
                RemoveCode (&Mark1);
            } else {
                /* Drop pushed lhs */
                g_drop (sizeofarg (ltype));
                pop (ltype);
            }

        } else if (ED_IsEntityAddr (Expr)   &&
                   ED_IsEntityAddr (&Expr2) &&
                   Expr->Sym == Expr2.Sym) {

            /* Evaluate the result for static addresses */
            UIValT Val1 = (UIValT) Expr->IVal;
            UIValT Val2 = (UIValT) Expr2.IVal;
            switch (Tok) {
                case TOK_EQ: Expr->IVal = (Val1 == Val2);   break;
                case TOK_NE: Expr->IVal = (Val1 != Val2);   break;
                case TOK_LT: Expr->IVal = (Val1 < Val2);    break;
                case TOK_LE: Expr->IVal = (Val1 <= Val2);   break;
                case TOK_GE: Expr->IVal = (Val1 >= Val2);   break;
                case TOK_GT: Expr->IVal = (Val1 > Val2);    break;
                default:     Internal ("hie_compare: got token 0x%X\n", Tok);
            }

            /* Get rid of unwanted flags */
            ED_MakeConstBool (Expr, Expr->IVal);

            /* If the result is constant, this is suspicious when not in
            ** preprocessor mode.
            */
            WarnConstCompareResult (Expr);

            if (ED_CodeRangeIsEmpty (&Expr2)) {
                /* Both operands are static, remove the load code */
                RemoveCode (&Mark1);
            } else {
                /* Drop pushed lhs */
                g_drop (sizeofarg (ltype));
                pop (ltype);
            }

        } else if (ED_IsConstAbs (Expr) && rconst) {

            /* Both operands are numeric constant, remove the generated code */
            RemoveCode (&Mark1);

            /* oocc#123 (R2-2): integer operands are compared in their
            ** common type, as the code generated for them is (CmpSigned
            ** below): each converted to it first, the compare signed if it
            ** is (-1 == 0xFFFFu and -1L < 1u are true)
            */
            int IntOps = IsClassInt (Expr->Type) && IsClassInt (Expr2.Type);
            const Type* Common = IntOps? ArithmeticConvert (Expr->Type, Expr2.Type) : 0;
            if (IntOps) {
                Expr->IVal = (IValT) ValueAs (Expr->IVal, Common);
                Expr2.IVal = (IValT) ValueAs (Expr2.IVal, Common);
            }

            /* Determine if this is a signed or unsigned compare */
            if (IntOps && IsSignSigned (Common)) {

                /* Evaluate the result for signed operands */
                IValT Val1 = Expr->IVal;
                IValT Val2 = Expr2.IVal;
                switch (Tok) {
                    case TOK_EQ: Expr->IVal = (Val1 == Val2);   break;
                    case TOK_NE: Expr->IVal = (Val1 != Val2);   break;
                    case TOK_LT: Expr->IVal = (Val1 < Val2);    break;
                    case TOK_LE: Expr->IVal = (Val1 <= Val2);   break;
                    case TOK_GE: Expr->IVal = (Val1 >= Val2);   break;
                    case TOK_GT: Expr->IVal = (Val1 > Val2);    break;
                    default:     Internal ("hie_compare: got token 0x%X\n", Tok);
                }

            } else {

                /* Evaluate the result for unsigned operands */
                UIValT Val1 = (UIValT) Expr->IVal;
                UIValT Val2 = (UIValT) Expr2.IVal;
                switch (Tok) {
                    case TOK_EQ: Expr->IVal = (Val1 == Val2);   break;
                    case TOK_NE: Expr->IVal = (Val1 != Val2);   break;
                    case TOK_LT: Expr->IVal = (Val1 < Val2);    break;
                    case TOK_LE: Expr->IVal = (Val1 <= Val2);   break;
                    case TOK_GE: Expr->IVal = (Val1 >= Val2);   break;
                    case TOK_GT: Expr->IVal = (Val1 > Val2);    break;
                    default:     Internal ("hie_compare: got token 0x%X\n", Tok);
                }
            }

            /* Get rid of unwanted flags */
            ED_MakeConstBool (Expr, Expr->IVal);

            /* If the result is constant, this is suspicious when not in
            ** preprocessor mode.
            */
            WarnConstCompareResult (Expr);

        } else {

            /* Determine the signedness of the operands */
            int LeftSigned  = IsSignSigned (Expr->Type);

            /* oocc#120: a 16-bit value compared with a constant it can't
            ** hold, which a 32-bit int could (code is made as before)
            */
            if (rconst && !ED_IsConstAbs (Expr)) {
                WarnRangeCompare (Expr, Expr->Type, &Expr2, Tok);
            } else if (!rconst && ED_IsConstAbs (Expr)) {
                WarnRangeCompare (Expr, Expr2.Type, Expr,
                                  Tok == TOK_LT? TOK_GT : Tok == TOK_GT? TOK_LT :
                                  Tok == TOK_LE? TOK_GE : Tok == TOK_GE? TOK_LE : Tok);
            }
            int RightSigned = IsSignSigned (Expr2.Type);
            int CmpSigned   = IsClassInt (Expr->Type) && IsClassInt (Expr2.Type) &&
                              IsSignSigned (ArithmeticConvert (Expr->Type, Expr2.Type));

            /* If the right hand side is constant, and the generator function
            ** expects the lhs in the primary, remove the push of the primary
            ** now.
            */
            CGFlags flags = 0;
            if (rconst) {
                flags |= CF_CONST;
                if ((Gen->Flags & GEN_NOPUSH) != 0) {
                    RemoveCode (&Mark2);
                    ltype |= CF_PRIMARY;    /* Value is in register */
                }
            }

            /* Determine the type of the operation. */
            if (IsRankChar (Expr->Type) && rconst && (!LeftSigned || RightSigned)) {

                /* Left side is unsigned char, right side is constant.
                ** Determine the minimum and maximum values
                */
                int LeftMin, LeftMax;
                if (LeftSigned) {
                    LeftMin = -128;
                    LeftMax = 127;
                } else {
                    LeftMin = 0;
                    LeftMax = 255;
                }

                /* Comparing a char against a constant may have a constant
                ** result. Please note: It is not possible to remove the code
                ** for the compare alltogether, because it may have side
                ** effects.
                */
                switch (Tok) {

                    case TOK_EQ:
                        if (Expr2.IVal < LeftMin || Expr2.IVal > LeftMax) {
                            ED_MakeConstBool (Expr, 0);
                            WarnConstCompareResult (Expr);
                            goto Done;
                        }
                        break;

                    case TOK_NE:
                        if (Expr2.IVal < LeftMin || Expr2.IVal > LeftMax) {
                            ED_MakeConstBool (Expr, 1);
                            WarnConstCompareResult (Expr);
                            goto Done;
                        }
                        break;

                    case TOK_LT:
                        if (Expr2.IVal <= LeftMin || Expr2.IVal > LeftMax) {
                            ED_MakeConstBool (Expr, Expr2.IVal > LeftMax);
                            WarnConstCompareResult (Expr);
                            goto Done;
                        }
                        break;

                    case TOK_LE:
                        if (Expr2.IVal < LeftMin || Expr2.IVal >= LeftMax) {
                            ED_MakeConstBool (Expr, Expr2.IVal >= LeftMax);
                            WarnConstCompareResult (Expr);
                            goto Done;
                        }
                        break;

                    case TOK_GE:
                        if (Expr2.IVal <= LeftMin || Expr2.IVal > LeftMax) {
                            ED_MakeConstBool (Expr, Expr2.IVal <= LeftMin);
                            WarnConstCompareResult (Expr);
                            goto Done;
                        }
                        break;

                    case TOK_GT:
                        if (Expr2.IVal < LeftMin || Expr2.IVal >= LeftMax) {
                            ED_MakeConstBool (Expr, Expr2.IVal < LeftMin);
                            WarnConstCompareResult (Expr);
                            goto Done;
                        }
                        break;

                    default:
                        Internal ("hie_compare: got token 0x%X\n", Tok);
                }

                /* If the result is not already constant (as evaluated in the
                ** switch above), we can execute the operation as a char op,
                ** since the right side constant is in a valid range.
                */
                flags |= (CF_CHAR | CF_FORCECHAR);
                if (!LeftSigned || !RightSigned) {
                    CmpSigned = 0;
                    flags |= CF_UNSIGNED;
                }

            } else if (IsRankChar (Expr->Type) && IsRankChar (Expr2.Type) &&
                GetSignedness (Expr->Type) == GetSignedness (Expr2.Type)) {

                /* Both are chars with the same signedness. We can encode the
                ** operation as a char operation.
                */
                flags |= CF_CHAR;
                if (rconst) {
                    flags |= CF_FORCECHAR;
                }
                if (!LeftSigned || !RightSigned) {
                    CmpSigned = 0;
                    flags |= CF_UNSIGNED;
                }

            } else {
                CGFlags rtype = CG_TypeOf (Expr2.Type) | (flags & CF_CONST);
                flags |= g_typeadjust (ltype, rtype);
            }

            /* If the comparison is made as unsigned types and the right is a
            ** constant, we may be able to change the compares to something more
            ** effective.
            */
            if (!CmpSigned && rconst) {

                switch (Tok) {

                    case TOK_LT:
                        if (Expr2.IVal == 1) {
                            /* An unsigned compare to one means that the value
                            ** must be zero.
                            */
                            GenFunc = g_eq;
                            Expr2.IVal = 0;
                        }
                        break;

                    case TOK_LE:
                        if (Expr2.IVal == 0) {
                            /* An unsigned compare to zero means that the value
                            ** must be zero.
                            */
                            GenFunc = g_eq;
                        }
                        break;

                    case TOK_GE:
                        if (Expr2.IVal == 1) {
                            /* An unsigned compare to one means that the value
                            ** must not be zero.
                            */
                            GenFunc = g_ne;
                            Expr2.IVal = 0;
                        }
                        break;

                    case TOK_GT:
                        if (Expr2.IVal == 0) {
                            /* An unsigned compare to zero means that the value
                            ** must not be zero.
                            */
                            GenFunc = g_ne;
                        }
                        break;

                    default:
                        break;

                }

            }

            /* Generate code */
            GenFunc (flags, Expr2.IVal);

            /* The result is an rvalue in the primary */
            ED_FinalizeRValLoad (Expr);

            /* Condition codes are set */
            ED_TestDone (Expr);

            /* oocc#176: and it is 0 or 1 */
            ED_MarkZeroOne (Expr);
        }

        /* Result type is always boolean */
Done:   Expr->Type = type_bool;
        Expr->Port32 = 0;

        /* Propagate viral flags */
        ED_PropagateFrom (Expr, &Expr2);
    }
}



static void hie9 (ExprDesc *Expr)
/* Process * and / operators. */
{
    static const GenDesc hie9_ops[] = {
        { TOK_STAR,     GEN_NOPUSH | GEN_COMM,  g_mul   },
        { TOK_DIV,      GEN_NOPUSH,             g_div   },
        { TOK_MOD,      GEN_NOPUSH,             g_mod   },
        { TOK_INVALID,  0,                      0       }
    };
    int UsedGen;

    hie_internal (hie9_ops, Expr, hie10, &UsedGen);
}



static int IsDataBankAddr (const ExprDesc* Expr)
/* oocc C4(e): true natively in the large data model if Expr is the address of
** a static object by name (a global, a static or a literal, with a constant
** offset), so in the data bank (spec/abi-65816.md 9.3)
*/
{
    if (!DataModelLarge || !ED_IsAddrExpr (Expr) || CG_FarRoFlag (Expr) != 0) {
        /* (oocc#265: read-only data under --far-rodata is outside it) */
        return 0;
    }
    switch (ED_GetLoc (Expr)) {
        case E_LOC_GLOBAL:
        case E_LOC_STATIC:
        case E_LOC_LITERAL:
            return 1;
        default:
            return 0;
    }
}



static void WrapAddrOffs (ExprDesc* Expr)
/* oocc, the upstream fixes (plans/upstream-three.md): natively, a constant
** index or step folded into the offset of an object's address is taken
** modulo 2^16, as a variable one is (an index into a static object is scaled
** and added in 16 bits, and a local is in bank 0: spec/abi-65816.md 9.4, 9.5),
** so that both reach the same element. Upstream folds it as it is, and an
** offset past 16 bits doesn't assemble (UPSTREAM-BUGS.md); a local's offset
** past $7FFF in its frame is refused. A static object's or a literal's
** becomes the one from 0 to $FFFF, or that less $10000 where that is past the
** object's end; a local's or a register variable's (an offset in the frame or
** the register bank) the one from -$8000 to $7FFF. And a static object's
** offset from $8000 to $FFFF that is past its end, which didn't wrap, is
** taken less $10000 too (review F2): as it is, it is past 16 bits once the
** object's address is added, and ld65 refuses it. Only offsets outside the
** object, undefined in C, change; the address is the same in 16 bits. And a
** static object's, a global's or a literal's address with an offset below 0
** or past its end (from $8000 where its size isn't known) is marked
** E_OBJ_BANK: its bank is the object's, as a variable index's is (review
** F1), and it is taken in 16 bits (.loword) where it is an immediate.
** In the large model, an address an integer's fold made (E_INT_OFFS, the
** second review's N1) is left as upstream has it: the 24-bit sum. In the
** small model it is wrapped as any other is: the pointer is 16 bits, so that
** is the integer's conversion to it.
*/
{
    unsigned long V;

    if (!ED_IsAddrExpr (Expr)) {
        return;
    }
    switch (ED_GetLoc (Expr)) {
        case E_LOC_GLOBAL:
        case E_LOC_STATIC:
        case E_LOC_LITERAL:
            if ((DataModelLarge || IsFarPtr (Expr->Type)) && (Expr->Flags & E_INT_OFFS) != 0) {
                /* An address an integer's fold made (the second review, N1):
                ** a pointer step on it is the 24-bit sum, ^(sym+offs), as
                ** upstream folds it, and as the step reaches at run time
                ** while the result stays in the address's bank
                */
                Expr->Flags &= ~E_OBJ_BANK;
                return;
            }
            if (Expr->IVal >= -0x8000L && Expr->IVal <= 0xFFFFL) {
                if (Expr->IVal >= 0x8000L && Expr->Sym != 0 && SizeOf (Expr->Sym->Type) != 0 &&
                    (unsigned long) Expr->IVal > SizeOf (Expr->Sym->Type)) {
                    Expr->IVal -= 0x10000L;
                }
            } else {
                V = (unsigned long) Expr->IVal & 0xFFFFUL;
                if (V >= 0x8000UL && (Expr->Sym == 0 || V > SizeOf (Expr->Sym->Type))) {
                    Expr->IVal = (long) V - 0x10000L;
                } else {
                    Expr->IVal = (long) V;
                }
            }
            if (Expr->IVal < 0 ||
                ((Expr->Sym == 0 || SizeOf (Expr->Sym->Type) == 0)?
                 Expr->IVal > 0x7FFFL : (unsigned long) Expr->IVal > SizeOf (Expr->Sym->Type))) {
                Expr->Flags |= E_OBJ_BANK;
            } else {
                Expr->Flags &= ~E_OBJ_BANK;
            }
            return;
        case E_LOC_STACK:
            if (Expr->IVal >= -0x8000L && Expr->IVal <= 0x7FFFL) {
                return;
            }
            break;
        default:
            return;
    }
    V = (unsigned long) Expr->IVal & 0xFFFFUL;
    Expr->IVal = (V >= 0x8000UL)? (long) V - 0x10000L : (long) V;
}



static void IntOffs (ExprDesc* Expr)
/* oocc (the upstream fixes): an integer's constant fold. Clears E_OBJ_BANK
** (review F1), and marks an object's address E_INT_OFFS (the second review,
** N1), for WrapAddrOffs
*/
{
    Expr->Flags &= ~E_OBJ_BANK;
    if (ED_IsAddrExpr (Expr)) {
        switch (ED_GetLoc (Expr)) {
            case E_LOC_GLOBAL:
            case E_LOC_STATIC:
            case E_LOC_LITERAL:
                Expr->Flags |= E_INT_OFFS;
                break;
            default:
                break;
        }
    }
}



static CGFlags ObjBank (const ExprDesc* Expr)
/* oocc (the upstream fixes, review F1): CF_OBJBANK for an address whose
** offset pointer arithmetic folded outside its object (E_OBJ_BANK)
*/
{
    return ((Expr->Flags & E_OBJ_BANK) != 0)? CF_OBJBANK : 0;
}



static void ScaleIndex (CGFlags Flags, const Type* IdxType, long Scale, const Type* PtrType)
/* Scale the index of a pointer's arithmetic, in the primary, by Scale, as
** g_scale (Flags, Scale) does. oocc: in the large data model the pointer is a
** long, so the index is made one first, by its own type (sign-extended if
** signed), and scaled as a long (plans/c4-large-data.md, C4(b) point 3); this
** is done even for a scale of 1. So in MEDIUM for a far pointer, PtrType
** (oocc 1.5).
*/
{
    if (IsClassInt (IdxType) && IsRankLongLong (IdxType)) {
        /* oocc#123: a long long index, by its low half (a pointer's
        ** arithmetic is in its own width)
        */
        g_reglong (CG_TypeOf (IdxType));
        IdxType = IsSignUnsigned (IdxType)? type_ulong : type_long;
        Flags = (Flags & ~(CF_TYPEMASK | CF_UNSIGNED)) | CF_INT;
    }
    if (LongPtr (PtrType)) {
        CGFlags F = CG_TypeOf (IdxType);
        g_reglong (F);
        g_scale (CF_LONG | (F & CF_UNSIGNED), Scale);
    } else {
        g_scale (Flags, Scale);
    }
}



static const Type* LLIndex (const Type* PtrType, ExprDesc* Idx)
/* oocc#123: a long long added to or subtracted from a pointer made a long
** (an unsigned one if it is unsigned) first: a pointer's arithmetic is in its
** own width, which the index's low half holds (an lvalue's is just read, a
** value in rq narrowed). Return the index's type.
*/
{
    if (IsClassPtr (PtrType) && IsClassInt (Idx->Type) && IsRankLongLong (Idx->Type)) {
        TypeConversion (Idx, IsSignUnsigned (Idx->Type)? type_ulong : type_long);
    }
    return Idx->Type;
}



static void parseadd (ExprDesc* Expr, int DoArrayRef)
/* Parse an expression with the binary plus or subscript operator. Expr contains
** the unprocessed left hand side of the expression and will contain the result
** of the expression on return. If DoArrayRef is zero, this evaluates the binary
** plus operation. Otherwise, this evaluates the subscript operation.
*/
{
    ExprDesc Expr2;
    CGFlags flags;             /* Operation flags */
    CodeMark Mark;              /* Remember code position */
    const Type* lhst;           /* Type of left hand side */
    const Type* rhst;           /* Type of right hand side */
    int lscale;
    int rscale;
    int AddDone;                /* No need to generate runtime code */
    int KeepOffs = 0;           /* oocc: a constant subscript kept as the offset, */
    IValT ConstOffs = 0;        /* this one */
    unsigned LMark = P32Get (Expr);     /* oocc#120: the lhs's marks */

    ED_Init (&Expr2);
    Expr2.Flags |= Expr->Flags & E_MASK_KEEP_SUBEXPR;

    /* Skip the PLUS or opening bracket token */
    NextToken ();

    /* Get the left hand side type, initialize operation flags */
    lhst = Expr->Type;
    flags = 0;
    lscale = rscale = 1;
    AddDone = 0;

    /* We can only do constant expressions for:
    ** - integer addition:
    **   - numeric + numeric
    **   - (integer)(base + offset) + numeric
    **   - numeric + (integer)(base + offset)
    ** - pointer offset:
    **   - (pointer)numeric + numeric * scale
    **   - (base + offset) + numeric * scale
    **   - (pointer)numeric + (integer)(base + offset) * 1
    **   - numeric * scale + (pointer)numeric
    **   - numeric * scale + (base + offset)
    **   - (integer)(base + offset) * 1 + (pointer)numeric
    */
    if (ED_IsQuasiConst (Expr)) {

        /* The left hand side is a constant of some sort. Good. Get rhs */
        ExprWithCheck (DoArrayRef ? hie0 : hie9, &Expr2);
        if (!DoArrayRef) {
            P32Pair (lhst, LMark, Expr2.Type, P32Get (&Expr2));
        }

        /* Right hand side is constant. Get the rhs type */
        rhst = Expr2.Type;
        rhst = LLIndex (lhst, &Expr2);
        if (ED_IsQuasiConst (&Expr2)) {

            /* Both expressions are constants. Check for pointer arithmetic */
            if (IsClassPtr (lhst) && IsClassInt (rhst)) {
                /* Left is pointer, right is int, must scale rhs */
                rscale = CheckedPSizeOf (lhst);
                /* Operate on pointers, result type is a pointer */
                flags = CG_PtrType (lhst);
            } else if (IsClassInt (lhst) && IsClassPtr (rhst)) {
                /* Left is int, right is pointer, must scale lhs */
                lscale = CheckedPSizeOf (rhst);
                /* Operate on pointers, result type is a pointer */
                flags = CG_PtrType (rhst);
            } else if (!DoArrayRef && IsClassInt (lhst) && IsClassInt (rhst)) {
                /* Integer addition */
                flags = CF_INT;
            } else {
                /* OOPS */
                AddDone = -1;
                /* Avoid further errors */
                ED_MakeConstAbsInt (Expr, 0);
            }

            if (!AddDone) {
                /* Do constant calculation if we can */
                if (ED_IsAbs (&Expr2) &&
                    (ED_IsAbs (Expr) || lscale == 1)) {
                    if (IsClassInt (lhst) && IsClassInt (rhst)) {
                        Expr->Type = ArithmeticConvert (Expr->Type, Expr2.Type);
                    }
                    Expr->IVal = (IValT) ((UIValT) Expr->IVal * lscale + (UIValT) Expr2.IVal * rscale);
                    if (flags == CF_PTR || (flags & CF_FAR) != 0) {
                        WrapAddrOffs (Expr);
                    } else {
                        IntOffs (Expr);
                    }
                    AddDone = 1;
                } else if (ED_IsAbs (Expr) &&
                    (ED_IsAbs (&Expr2) || rscale == 1)) {
                    if (IsClassInt (lhst) && IsClassInt (rhst)) {
                        Expr2.Type = ArithmeticConvert (Expr2.Type, Expr->Type);
                    }
                    Expr2.IVal = (IValT) ((UIValT) Expr->IVal * lscale + (UIValT) Expr2.IVal * rscale);
                    /* Adjust the flags */
                    Expr2.Flags |= Expr->Flags & ~E_MASK_KEEP_SUBEXPR;
                    /* Get the symbol and the name */
                    *Expr = Expr2;
                    if (flags == CF_PTR || (flags & CF_FAR) != 0) {
                        WrapAddrOffs (Expr);
                    } else {
                        IntOffs (Expr);
                    }
                    AddDone = 1;
                }
            }

            if (AddDone) {
                /* Adjust the result for addition */
                if (!DoArrayRef) {
                    if (IsClassPtr (lhst)) {
                        /* Result type is a pointer */
                        Expr->Type = lhst;
                    } else if (IsClassPtr (rhst)) {
                        /* Result type is a pointer */
                        Expr->Type = rhst;
                    } else {
                        /* Limit the calculated value to the range of its type */
                        LimitExprValue (Expr, 1);
                    }

                    /* The result is always an rvalue */
                    ED_MarkExprAsRVal (Expr);
                }
            } else {
                /* Decide the order */
                if (!ED_IsAbs (&Expr2) && rscale > 1) {
                    /* Rhs needs scaling but is not numeric. Load it. */
                    LoadExpr (CF_NONE, &Expr2);
                    /* Scale rhs */
                    ScaleIndex (CF_INT, rhst, rscale, lhst);
                    /* Generate the code for the add */
                    if (ED_IsAbs (Expr)) {
                        /* Numeric constant */
                        g_inc (flags | CF_CONST, Expr->IVal);
                    } else if (ED_IsLocStack (Expr)) {
                        /* Local stack address */
                        g_addaddr_local (flags | CG_StackFlags (Expr), Expr->IVal);
                    } else {
                        /* Static address */
                        g_addaddr_static (flags | CG_AddrModeFlags (Expr) | ObjBank (Expr), Expr->Name, Expr->IVal);
                    }
                } else {
                    /* Lhs is not numeric. Load it. */
                    LoadExpr (CF_NONE, Expr);
                    /* Scale lhs if necessary (oocc: in the large data model
                    ** an integer lhs is always made a long)
                    */
                    if (LongPtr (rhst) && IsClassInt (lhst)) {
                        ScaleIndex (CF_INT, lhst, lscale, rhst);
                    } else if (lscale != 1) {
                        g_scale (CF_INT, lscale);
                    }
                    /* Generate the code for the add */
                    if (ED_IsAbs (&Expr2)) {
                        /* Numeric constant */
                        g_inc (flags | CF_CONST, Expr2.IVal);
                    } else if (ED_IsLocStack (&Expr2)) {
                        /* Local stack address */
                        g_addaddr_local (flags | CG_StackFlags (&Expr2), Expr2.IVal);
                    } else {
                        /* Static address */
                        g_addaddr_static (flags | CG_AddrModeFlags (&Expr2) | ObjBank (&Expr2), Expr2.Name, Expr2.IVal);
                    }
                }

                /* Result is an rvalue in primary register */
                ED_FinalizeRValLoad (Expr);
            }

        } else {

            /* lhs is constant and rhs is not constant. Load rhs into the
            ** primary.
            */
            GetCodePos (&Mark);
            LoadExpr (CF_NONE, &Expr2);

            /* Beware: The check above (for lhs) lets not only pass numeric
            ** constants, but also constant addresses (labels), maybe even
            ** with an offset. We have to check for that here.
            */

            /* Setup flags */
            if (ED_IsAbs (Expr)) {
                /* A numerical constant */
                flags |= CF_CONST;
            } else {
                /* Constant address label */
                flags |= CG_AddrModeFlags (Expr);
            }

            /* Check for pointer arithmetic */
            if (IsClassPtr (lhst) && IsClassInt (rhst)) {
                /* Left is pointer, right is int, must scale rhs */
                rscale = CheckedPSizeOf (lhst);
                if (IsDataBankAddr (Expr)) {
                    /* oocc C4(e): a static object's address, in the data
                    ** bank: the index scaled in 16 bits, its low word all
                    ** that's added (an object is under 64 KB and never
                    ** crosses a bank: spec/abi-65816.md 9.3, 9.5)
                    */
                    g_scale (CF_INT, rscale);
                    flags |= CF_DATABANK;
                } else if (DataModelLarge && ED_IsLocStack (Expr) && ED_IsAddrExpr (Expr)) {
                    /* oocc C4(e): a local object's address, in bank 0: the
                    ** same, by g_addaddr_local's CF_PTRLOW form
                    */
                    g_scale (CF_INT, rscale);
                    flags |= CF_PTRLOW;
                } else {
                    ScaleIndex (CF_INT, rhst, rscale, lhst);
                }
                /* Operate on pointers, result type is a pointer */
                flags |= CG_PtrType (lhst);
            } else if (IsClassInt (lhst) && IsClassPtr (rhst)) {
                /* Left is int, right is pointer, must scale lhs. */
                lscale = CheckedPSizeOf (rhst);
                /* Operate on pointers, result type is a pointer */
                flags |= CG_PtrType (rhst);
                Expr->Type = Expr2.Type;
            } else if (!DoArrayRef && IsClassInt (lhst) && IsClassInt (rhst)) {
                /* Integer addition */
                flags |= typeadjust (Expr, &Expr2, 1);
            } else {
                /* OOPS */
                AddDone = -1;
            }

            /* Generate the code for the add */
            if (!AddDone) {
                if (ED_IsAbs (Expr) &&
                    Expr->IVal >= 0 &&
                    Expr->IVal * lscale < 256) {
                    /* Numeric constant */
                    g_inc (flags, Expr->IVal * lscale);
                    AddDone = 1;
                }
            }

            if (!AddDone) {
                /* oocc: natively, not when the constant is a long: the
                ** char is added in 16 bits, so the carry and the sign
                ** wouldn't reach the high word. Upstream's 6502 code has the
                ** same gap, left as it is (UPSTREAM-BUGS.md).
                */
                if (ED_IsLocQuasiConst (&Expr2)  &&
                    !IsTypeBitField (Expr2.Type) &&
                    rscale == 1                  &&
                    IsRankChar (Expr2.Type)      &&
                    !(DataModelLarge || SizeOf (Expr->Type) > SIZEOF_INT)) {
                    /* Change the order back */
                    RemoveCode (&Mark);
                    /* Load lhs */
                    LoadExpr (CF_NONE, Expr);
                    /* Use new flags */
                    flags = CG_TypeOf (Expr2.Type) | CG_AddrModeFlags (&Expr2);
                    /* Add the variable */
                    if (ED_IsLocStack (&Expr2)) {
                        g_addlocal (flags, Expr2.IVal);
                    } else {
                        g_addstatic (flags, Expr2.Name, Expr2.IVal);
                    }
                } else if (ED_IsAbs (Expr)) {
                    /* Numeric constant */
                    g_inc (flags, Expr->IVal * lscale);
                } else if (lscale == 1) {
                    if (ED_IsLocStack (Expr)) {
                        /* Constant address */
                        g_addaddr_local (flags | CG_StackFlags (Expr), Expr->IVal);
                    } else {
                        g_addaddr_static (flags | ObjBank (Expr), Expr->Name, Expr->IVal);
                    }
                } else {
                    /* Since we do already have rhs in the primary, if lhs is
                    ** not a numeric constant, and the scale factor is not one
                    ** (no scaling), we must take the long way over the stack.
                    */
                    g_push (CG_TypeOf (Expr2.Type), 0); /* rhs --> stack */
                    LoadExpr (CF_NONE, Expr);
                    ScaleIndex (CF_PTR, lhst, lscale, rhst);
                    g_add (CG_PtrType (rhst), 0);
                }
            }

            /* Result is an rvalue in primary register */
            ED_FinalizeRValLoad (Expr);
        }

    } else {

        /* Left hand side is not constant. Get the value onto the stack. */
        LoadExpr (CF_NONE, Expr);               /* --> primary register */
        GetCodePos (&Mark);
        flags = CG_TypeOf (Expr->Type);         /* default codegen type */
        g_push (flags, 0);                      /* --> stack */

        /* Evaluate the rhs */
        MarkedExprWithCheck (DoArrayRef ? hie0 : hie9, &Expr2);
        if (!DoArrayRef) {
            P32Pair (lhst, LMark, Expr2.Type, P32Get (&Expr2));
        }

        /* Get the rhs type */
        rhst = Expr2.Type;
        rhst = LLIndex (lhst, &Expr2);

        /* Check for a constant rhs expression */
        if (ED_IsConstAbs (&Expr2) && ED_CodeRangeIsEmpty (&Expr2)) {

            /* Rhs is a numeric constant. Remove pushed lhs from stack. */
            RemoveCode (&Mark);

            /* Check for pointer arithmetic */
            if (IsClassPtr (lhst) && IsClassInt (rhst)) {
                /* Left is pointer, right is int, must scale rhs */
                Expr2.IVal *= CheckedPSizeOf (lhst);
                /* Operate on pointers, result type is a pointer (oocc C4(e):
                ** in the large data model on its low word)
                */
                flags = CG_PtrType (lhst) | (LongPtr (lhst)? CF_PTRLOW : 0);
                /* oocc, the r0 pointer stage (plans/r0-pointer.md, step 2):
                ** natively, p[k] with k a constant not negative keeps k as
                ** the element's offset, as a struct member's is, so that it
                ** is read and written by Y (ldy #k; lda [r0],y, or the small
                ** model's lda a:$k,y), not added to the pointer. Y adds
                ** across all 24 bits; the element is within p's object,
                ** which never crosses a bank (spec/abi-65816.md 9.3), so it
                ** is the same byte. A negative k would carry into the next
                ** bank, so it is added as before; so is an element that is
                ** an array, whose address is the result.
                */
                if (DoArrayRef && Expr2.IVal >= 0 && Expr2.IVal <= 0x7FFF &&
                    !IsTypeArray (Indirect (lhst)) && StepOn ("ConstIndex")) {
                    KeepOffs = 1;
                    ConstOffs = Expr2.IVal;
                }
            } else if (IsClassInt (lhst) && IsClassPtr (rhst)) {
                /* Left is int, right is pointer, must scale lhs (ptr only) */
                ScaleIndex (CF_INT | CF_CONST, lhst, CheckedPSizeOf (rhst), rhst);
                /* Operate on pointers, result type is a pointer */
                flags = CG_PtrType (rhst);
                Expr->Type = Expr2.Type;
            } else if (!DoArrayRef && IsClassInt (lhst) && IsClassInt (rhst)) {
                /* Integer addition */
                flags = typeadjust (Expr, &Expr2, 1);
            } else {
                /* OOPS */
                AddDone = -1;
            }

            /* Generate code for the add (oocc: natively, a pointer's add
            ** kept in LastPtrAdd, for the * operator)
            */
            if (!KeepOffs) {
                CodeMark Start, End;
                GetCodePos (&Start);
                g_inc (flags | CF_CONST, Expr2.IVal);
                GetCodePos (&End);
                LastPtrAdd.Last = 0;
                if (!DoArrayRef && (flags & CF_PTR) != 0 && IsClassPtr (lhst) &&
                    Expr2.IVal > 0 && Expr2.IVal <= 0x7FFF && End.Pos > Start.Pos &&
                    StepOn ("ConstIndex")) {
                    LastPtrAdd.Code  = CS->Code;
                    LastPtrAdd.Start = Start;
                    LastPtrAdd.End   = End.Pos;
                    LastPtrAdd.Last  = CS_GetEntry (CS->Code, End.Pos - 1);
                    LastPtrAdd.Offs  = Expr2.IVal;
                }
            }

        } else {

            /* Lhs and rhs are not so "numeric constant". Check for pointer arithmetic. */
            if (IsClassPtr (lhst) && IsClassInt (rhst)) {
                /* Left is pointer, right is int, must scale rhs (oocc C4(e):
                ** in the large data model in 16 bits, and added to the
                ** pointer's low word: CF_PTRLOW)
                */
                rscale = CheckedPSizeOf (lhst);
                if (ED_IsAbs (&Expr2)) {
                    Expr2.IVal *= rscale;
                    /* Load rhs into the primary */
                    LoadExpr (CF_NONE, &Expr2);
                } else {
                    /* Load rhs into the primary */
                    LoadExpr (CF_NONE, &Expr2);
                    if (LongPtr (lhst)) {
                        g_scale (CF_INT, rscale);
                    } else {
                        ScaleIndex (CF_INT, rhst, rscale, lhst);
                    }
                }
                /* Operate on pointers, result type is a pointer */
                flags = CG_PtrType (lhst) | (LongPtr (lhst)? CF_PTRLOW : 0);
            } else if (IsClassInt (lhst) && IsClassPtr (rhst)) {
                /* Left is int, right is pointer, must scale lhs */
                lscale = CheckedPSizeOf (rhst);
                if (ED_CodeRangeIsEmpty (&Expr2)) {
                    RemoveCode (&Mark);             /* Remove pushed value from stack */
                    ScaleIndex (CF_INT, lhst, lscale, rhst);
                    g_push (CG_PtrType (rhst) & ~CF_FAR, 0);    /* --> stack */
                    LoadExpr (CF_NONE, &Expr2);     /* Load rhs into primary register */
                } else if (LongPtr (rhst)) {
                    /* oocc: the index on the stack made a long by its type,
                    ** then scaled as one
                    */
                    g_toslong (CG_TypeOf (lhst));
                    LoadExpr (CF_NONE, &Expr2);     /* Load rhs into primary register */
                    if (lscale != 1) {
                        g_swap (CF_LONG);           /* Swap TOS and primary */
                        g_scale (CF_LONG, lscale);
                    }
                } else {
                    g_tosint (CG_TypeOf (lhst));    /* Make sure TOS is int */
                    LoadExpr (CF_NONE, &Expr2);     /* Load rhs into primary register */
                    if (lscale != 1) {
                        g_swap (CF_INT);            /* Swap TOS and primary */
                        g_scale (CF_INT, CheckedPSizeOf (rhst));
                    }
                }
                /* Operate on pointers, result type is a pointer */
                flags = CG_PtrType (rhst);
                Expr->Type = Expr2.Type;
            } else if (!DoArrayRef && IsClassInt (lhst) && IsClassInt (rhst)) {
                /* Integer addition */
                /* Load rhs into the primary */
                LoadExpr (CF_NONE, &Expr2);
                /* Adjust rhs primary if needed  */
                flags = typeadjust (Expr, &Expr2, 0);
            } else {
                /* OOPS */
                AddDone = -1;
                /* We can't just goto End as that would leave the stack unbalanced */
            }

            /* Generate code for the add (the & is a hack here) */
            g_add (flags & ~CF_CONST, 0);

        }

        /* Result is an rvalue in primary register (oocc: plus the offset
        ** kept, if one was)
        */
        ED_FinalizeRValLoad (Expr);
        if (KeepOffs) {
            Expr->IVal = ConstOffs;
        }
    }

    /* Deal with array ref */
    if (DoArrayRef) {
        /* Check the types of array and subscript */
        if (IsClassPtr (lhst)) {
            if (!IsClassInt (rhst))  {
                Error ("Array subscript is not an integer");
                ED_MakeConstAbs (Expr, 0, GetCharArrayType (1));
            }
        } else if (IsClassInt (lhst)) {
            if (!IsClassPtr (rhst)) {
                Error ("Subscripted value is neither array nor pointer");
                ED_MakeConstAbs (Expr, 0, GetCharArrayType (1));
            }
        } else {
            Error ("Cannot subscript");
            ED_MakeConstAbs (Expr, 0, GetCharArrayType (1));
        }

        /* The final result is usually an lvalue expression of element type
        ** referenced in the primary, unless it is once again an array. We can just
        ** assume the usual case first, and change it later if necessary.
        */
        ED_IndExpr (Expr);
        Expr->Type = Indirect (Expr->Type);

        /* oocc C4(e): a static object's element, its address made by
        ** g_addaddr_static's data bank form above, is in the data bank
        */
        if (flags & CF_DATABANK) {
            Expr->Flags |= E_DATA_BANK;
        }

        /* An array element is actually a variable. So the rules for variables with
        ** respect to the reference type apply: If it's an array, it is virtually
        ** an rvalue address, otherwise it's an lvalue reference. (A function would
        ** also be an rvalue address, but an array cannot contain functions).
        */
        if (IsTypeArray (Expr->Type)) {
            ED_AddrExpr (Expr);
        }

        /* Consume the closing bracket */
        ConsumeRBrack ();
    } else {
        if (AddDone < 0) {
            Error ("Invalid operands for binary operator '+'");
        } else {
            /* Array and function types must be converted to pointer types */
            Expr->Type = StdConversion (Expr->Type);
        }
    }

    /* Condition code not set */
    ED_MarkAsUntested (Expr);

    /* oocc#120: the result's marks (an element's are none) */
    if (DoArrayRef) {
        Expr->Port32 = 0;
    } else {
        P32Result (Expr, TOK_PLUS, lhst, LMark, &Expr2);
    }

    /* Propagate viral flags */
    ED_PropagateFrom (Expr, &Expr2);
}



static void parsesub (ExprDesc* Expr)
/* Parse an expression with the binary minus operator. Expr contains the
** unprocessed left hand side of the expression and will contain the
** result of the expression on return.
*/
{
    ExprDesc Expr2;
    CGFlags flags;             /* Operation flags */
    const Type* lhst;           /* Type of left hand side */
    const Type* rhst;           /* Type of right hand side */
    CodeMark Mark1;             /* Save position of output queue */
    CodeMark Mark2;             /* Another position in the queue */
    int rscale;                 /* Scale factor for pointer arithmetics */
    int SubDone;                /* No need to generate runtime code */
    unsigned LMark = P32Get (Expr);     /* oocc#120: the lhs's marks */

    ED_Init (&Expr2);
    Expr2.Flags |= Expr->Flags & E_MASK_KEEP_SUBEXPR;

    /* lhs cannot be function or pointer to function */
    if (IsTypeFuncLike (Expr->Type)) {
        Error ("Invalid left operand for binary operator '-'");
        /* Make it pointer to char to avoid further errors */
        Expr->Type = type_uchar;
    }

    /* Skip the MINUS token */
    NextToken ();

    /* Get the left hand side type, initialize operation flags */
    lhst = Expr->Type;
    flags = CF_INT;             /* Default result type */
    rscale = 1;                 /* Scale by 1, that is, don't scale */
    SubDone = 0;                /* Generate runtime code by default */

    /* Remember the output queue position, then bring the value onto the stack */
    GetCodePos (&Mark1);
    LoadExpr (CF_NONE, Expr);       /* --> primary register */
    GetCodePos (&Mark2);
    g_push (CG_TypeOf (lhst), 0);   /* --> stack */

    /* Parse the right hand side */
    MarkedExprWithCheck (hie9, &Expr2);
    P32Pair (lhst, LMark, Expr2.Type, P32Get (&Expr2));

    /* rhs cannot be function or pointer to function */
    if (IsTypeFuncLike (Expr2.Type)) {
        Error ("Invalid right operand for binary operator '-'");
        /* Make it pointer to char to avoid further errors */
        Expr2.Type = type_uchar;
    }

    /* Get the rhs type */
    rhst = Expr2.Type;
    rhst = LLIndex (lhst, &Expr2);

    if (IsClassPtr (lhst)) {
        /* We'll have to scale the result */
        rscale = PSizeOf (lhst);
        /* We cannot scale by 0-size or unknown-size */
        if (rscale == 0 && (IsClassPtr (rhst) || IsClassInt (rhst))) {
            TypeCompatibilityDiagnostic (lhst, rhst,
                1, "Invalid pointer types in subtraction: '%s' and '%s'");
            /* Avoid further errors */
            rscale = 1;
        }
        /* Generate code for pointer subtraction */
        flags = CG_PtrType (lhst);
    }

    /* We can only do constant expressions for:
    ** - integer subtraction:
    **   - numeric - numeric
    **   - (integer)(base + offset) - numeric
    **   - (integer)(same_base + offset) - (integer)(same_base + offset)
    ** - pointer offset:
    **   - (pointer)numeric - numeric * scale
    **   - (base + offset) - numeric * scale
    **   - (same_base + offset) - (integer)(same_base + offset) * 1
    ** - pointer diff:
    **   - (numeric - numeric) / scale
    **   - ((same_base + offset) - (same_base + offset)) / scale
    **   - ((base + offset) - (pointer)numeric) / 1
    */
    if (IsClassPtr (lhst) && IsClassPtr (rhst)) {

        /* Pointer Diff. We've got the scale factor and flags above */
        typecmp_t Cmp = TypeCmp (lhst, rhst);
        if (Cmp.C < TC_STRICT_COMPATIBLE) {
            TypeCompatibilityDiagnostic (lhst, rhst,
                1, "Incompatible pointer types in subtraction: '%s' and '%s'");
        }

        /* Operate on pointers, result type is an integer */
        Expr->Type = type_int;

        /* Check for a constant rhs expression */
        if (ED_IsQuasiConst (&Expr2) && ED_CodeRangeIsEmpty (&Expr2)) {
            /* The right hand side is constant. Check left hand side. */
            if (ED_IsQuasiConst (Expr)) {
                /* We can't do all 'ptr1 - ptr2' constantly at the moment */
                if (ED_GetLoc (Expr) == ED_GetLoc (&Expr2) && Expr->Sym == Expr2.Sym) {
                    Expr->IVal = (Expr->IVal - Expr2.IVal) / rscale;
                    /* Get rid of unneeded flags etc. */
                    ED_MakeConstAbsInt (Expr, Expr->IVal);
                    /* No runtime code */
                    SubDone = 1;
                } else if (rscale == 1 && ED_IsConstAbs (&Expr2)) {
                    Expr->IVal = (Expr->IVal - Expr2.IVal) / rscale;
                    /* No runtime code */
                    SubDone = 1;
                }
            }
        }

        if (!SubDone && (LongPtr (lhst) || LongPtr (rhst))) {
            /* oocc: in the large data model a long difference, scaled as a
            ** long and then narrowed to ptrdiff_t (plans/c4-large-data.md,
            ** C4(b) point 3): the low words' difference scaled in 16 bits
            ** would be wrong for an object over 32 KB of elements wider than
            ** a byte. A pointer difference is an exact multiple of the size,
            ** so a power of two is an arithmetic shift.
            */
            int Shift = -1;
            if (rscale > 0 && (rscale & (rscale - 1)) == 0) {
                Shift = 0;
                while ((1L << Shift) < rscale) {
                    ++Shift;
                }
            }
            /* oocc 1.5: in MEDIUM, a near pointer and a far one: the near
            ** one made far first, bank 0 (spec/abi-65816.md 9.10)
            */
            int LNear = !LongPtr (lhst);
            int RNear = !LongPtr (rhst);
            if (ED_IsConstAbs (&Expr2) && ED_CodeRangeIsEmpty (&Expr2)) {
                RemoveCode (&Mark2);
                if (LNear) {
                    g_typecast (CF_LONG | CF_UNSIGNED, CF_INT | CF_UNSIGNED);
                }
                g_dec (CF_LONG | CF_CONST, Expr2.IVal);
            } else {
                if (LNear) {
                    g_toslong (CF_INT | CF_UNSIGNED);
                }
                LoadExpr (CF_NONE, &Expr2);
                if (RNear) {
                    g_typecast (CF_LONG | CF_UNSIGNED, CF_INT | CF_UNSIGNED);
                }
                g_sub (CF_LONG, 0);
            }
            if (Shift > 0) {
                g_asr (CF_LONG | CF_CONST, Shift);
            } else if (rscale != 1) {
                g_scale (CF_LONG, -rscale);
            }
            ED_FinalizeRValLoad (Expr);
        } else if (!SubDone) {
            /* We'll do runtime code */
            if (ED_IsConstAbs (&Expr2) && ED_CodeRangeIsEmpty (&Expr2)) {
                /* Remove pushed value from stack */
                RemoveCode (&Mark2);
                /* Do the subtraction */
                g_dec (CF_INT | CF_CONST, Expr2.IVal);
            } else {
                /* load into the primary */
                LoadExpr (CF_NONE, &Expr2);
                /* Generate code for the sub */
                g_sub (CF_INT, 0);
            }
            /* We must scale the result */
            if (rscale != 1) {
                g_scale (CF_INT, -rscale);
            }
            /* Result is an rvalue in the primary register */
            ED_FinalizeRValLoad (Expr);
        } else {
            /* Remove pushed value from stack */
            RemoveCode (&Mark1);
            /* The result is always an rvalue */
            ED_MarkExprAsRVal (Expr);
        }

    } else if (ED_IsQuasiConst (&Expr2) && ED_CodeRangeIsEmpty (&Expr2)) {

        /* Right hand side is constant. Check left hand side. */
        if (ED_IsQuasiConst (Expr)) {

            /* Both sides are constant. Check for pointer arithmetic */
            if (IsClassPtr (lhst) && IsClassInt (rhst)) {
                /* Pointer subtraction. We've got the scale factor and flags above */
            } else if (IsClassInt (lhst) && IsClassInt (rhst)) {
                /* Integer subtraction. We'll adjust the types later */
            } else {
                /* OOPS */
                Error ("Invalid operands for binary operator '-'");
            }

            /* We can't make all subtraction expressions constant */
            if (ED_IsConstAbs (&Expr2)) {
                Expr->IVal = (IValT) ((UIValT) Expr->IVal - (UIValT) Expr2.IVal * rscale);
                if (IsClassPtr (lhst)) {
                    WrapAddrOffs (Expr);
                } else {
                    IntOffs (Expr);
                }
                /* No runtime code */
                SubDone = 1;
            } else if (rscale == 1 && Expr->Sym == Expr2.Sym) {
                /* The result is the diff of the offsets */
                Expr->IVal -= Expr2.IVal;
                /* Get rid of unneeded bases and flags etc. */
                ED_MakeConstAbs (Expr, Expr->IVal, Expr->Type);
                /* No runtime code */
                SubDone = 1;
            }

            if (SubDone) {
                /* Remove loaded and pushed value from stack */
                RemoveCode (&Mark1);
                if (IsClassInt (lhst)) {
                    /* Just adjust the result type */
                    Expr->Type = ArithmeticConvert (Expr->Type, Expr2.Type);
                    /* And limit the calculated value to the range of it */
                    LimitExprValue (Expr, 1);
                }
                /* The result is always an rvalue */
                ED_MarkExprAsRVal (Expr);
            } else {
                if (ED_IsConstAbs (&Expr2)) {
                    /* Remove pushed value from stack */
                    RemoveCode (&Mark2);
                    if (IsClassInt (lhst)) {
                        /* Adjust the types */
                        flags = typeadjust (Expr, &Expr2, 1);
                    }
                    /* Do the subtraction */
                    g_dec (flags | CF_CONST, Expr2.IVal * rscale);
                } else {
                    if (IsClassInt (lhst)) {
                        /* Adjust the types */
                        flags = typeadjust (Expr, &Expr2, 0);
                    }
                    /* Load rhs into the primary */
                    LoadExpr (CF_NONE, &Expr2);
                    if (IsClassPtr (lhst)) {
                        ScaleIndex (CG_TypeOf (rhst), rhst, rscale, lhst);
                    } else {
                        g_scale (CG_TypeOf (rhst), rscale);
                    }
                    /* Generate code for the sub (the & is a hack here) */
                    g_sub (flags & ~CF_CONST, 0);
                }
                /* Result is an rvalue in the primary register */
                ED_FinalizeRValLoad (Expr);
            }

        } else {

            /* Left hand side is not constant, right hand side is */
            if (IsClassPtr (lhst) && IsClassInt (rhst)) {
                /* Pointer subtraction. We've got the scale factor and flags above */
            } else if (IsClassInt (lhst) && IsClassInt (rhst)) {
                /* Integer subtraction. We'll adjust the types later */
            } else {
                /* OOPS */
                Error ("Invalid operands for binary operator '-'");
                flags = CF_INT;
            }

            if (ED_IsConstAbs (&Expr2)) {
                /* Remove pushed value from stack */
                RemoveCode (&Mark2);
                if (IsClassInt (lhst)) {
                    /* Adjust the types */
                    flags = typeadjust (Expr, &Expr2, 1);
                } else if (LongPtr (lhst)) {
                    /* oocc C4(e): from the pointer's low word */
                    flags |= CF_PTRLOW;
                }
                /* Do the subtraction */
                g_dec (flags | CF_CONST, Expr2.IVal * rscale);
            } else {
                if (IsClassInt (lhst)) {
                    /* Adjust the types */
                    flags = typeadjust (Expr, &Expr2, 0);
                }
                /* Load rhs into the primary */
                LoadExpr (CF_NONE, &Expr2);
                if (IsClassPtr (lhst)) {
                    ScaleIndex (CG_TypeOf (rhst), rhst, rscale, lhst);
                } else {
                    g_scale (CG_TypeOf (rhst), rscale);
                }
                /* Generate code for the sub (the & is a hack here) */
                g_sub (flags & ~CF_CONST, 0);
            }

            /* Result is an rvalue in the primary register */
            ED_FinalizeRValLoad (Expr);
        }

    } else {

        /* We'll use the pushed lhs on stack instead of the original source */
        ED_FinalizeRValLoad (Expr);

        /* Right hand side is not constant, load into the primary */
        LoadExpr (CF_NONE, &Expr2);

        /* Check for pointer arithmetic */
        if (IsClassPtr (lhst) && IsClassInt (rhst)) {
            /* Left is pointer, right is int, must scale rhs (oocc C4(e): in
            ** the large data model in 16 bits, and taken from the pointer's
            ** low word: CF_PTRLOW)
            */
            if (LongPtr (lhst)) {
                g_scale (CF_INT, rscale);
                flags |= CF_PTRLOW;
            } else {
                ScaleIndex (CF_INT, rhst, rscale, lhst);
            }
        } else if (IsClassInt (lhst) && IsClassInt (rhst)) {
            /* Adjust operand types */
            flags = typeadjust (Expr, &Expr2, 0);
        } else {
            /* OOPS */
            Error ("Invalid operands for binary operator '-'");
        }

        /* Generate code for the sub (the & is a hack here) */
        g_sub (flags & ~CF_CONST, 0);

        /* Result is an rvalue in the primary register */
        ED_FinalizeRValLoad (Expr);
    }

    /* Result type is either a pointer or an integer */
    Expr->Type = StdConversion (Expr->Type);

    /* Condition code not set */
    ED_MarkAsUntested (Expr);

    /* oocc#120: the result's marks */
    P32Result (Expr, TOK_MINUS, lhst, LMark, &Expr2);

    /* Propagate viral flags */
    ED_PropagateFrom (Expr, &Expr2);
}



void hie8 (ExprDesc* Expr)
/* Process + and - binary operators. */
{
    ExprWithCheck (hie9, Expr);
    while (CurTok.Tok == TOK_PLUS || CurTok.Tok == TOK_MINUS) {
        if (CurTok.Tok == TOK_PLUS) {
            parseadd (Expr, 0);
        } else {
            parsesub (Expr);
        }
    }
}



static void hie6 (ExprDesc* Expr)
/* Handle greater-than type comparators */
{
    static const GenDesc hie6_ops [] = {
        { TOK_LT,       GEN_NOPUSH | GEN_NOFUNC,     g_lt    },
        { TOK_LE,       GEN_NOPUSH | GEN_NOFUNC,     g_le    },
        { TOK_GE,       GEN_NOPUSH | GEN_NOFUNC,     g_ge    },
        { TOK_GT,       GEN_NOPUSH | GEN_NOFUNC,     g_gt    },
        { TOK_INVALID,  0,                           0       }
    };
    hie_compare (hie6_ops, Expr, ShiftExpr);
}



static void hie5 (ExprDesc* Expr)
/* Handle == and != */
{
    static const GenDesc hie5_ops[] = {
        { TOK_EQ,       GEN_NOPUSH,     g_eq    },
        { TOK_NE,       GEN_NOPUSH,     g_ne    },
        { TOK_INVALID,  0,              0       }
    };
    hie_compare (hie5_ops, Expr, hie6);
}



static void hie4 (ExprDesc* Expr)
/* Handle & (bitwise and) */
{
    static const GenDesc hie4_ops[] = {
        { TOK_AND,      GEN_NOPUSH | GEN_COMM,  g_and   },
        { TOK_INVALID,  0,                      0       }
    };
    int UsedGen;

    hie_internal (hie4_ops, Expr, hie5, &UsedGen);
}



static void hie3 (ExprDesc* Expr)
/* Handle ^ (bitwise exclusive or) */
{
    static const GenDesc hie3_ops[] = {
        { TOK_XOR,      GEN_NOPUSH | GEN_COMM,  g_xor   },
        { TOK_INVALID,  0,                      0       }
    };
    int UsedGen;

    hie_internal (hie3_ops, Expr, hie4, &UsedGen);
}



static void hie2 (ExprDesc* Expr)
/* Handle | (bitwise or) */
{
    static const GenDesc hie2_ops[] = {
        { TOK_OR,       GEN_NOPUSH | GEN_COMM,  g_or    },
        { TOK_INVALID,  0,                      0       }
    };
    int UsedGen;

    hie_internal (hie2_ops, Expr, hie3, &UsedGen);
}



static int hieAnd (ExprDesc* Expr, unsigned* TrueLab, int* TrueLabAllocated)
/* Process "exp && exp". This should only be called within hieOr.
** Return true if logic AND does occur.
*/
{
    ExprFlags Flags = Expr->Flags & E_MASK_KEEP_SUBEXPR;
    int HasFalseJump = 0, HasTrueJump = 0;
    CodeMark Start;

    /* The label that we will use for false expressions */
    int FalseLab = 0;

    /* Get lhs */
    GetCodePos (&Start);
    ExprWithCheck (hie2, Expr);
    if ((Flags & E_EVAL_UNEVAL) == E_EVAL_UNEVAL) {
        RemoveCode (&Start);
    }

    if (CurTok.Tok == TOK_BOOL_AND) {

        ExprDesc Expr2;

        /* Check type */
        if (!ED_IsBool (Expr)) {
            Error ("Scalar expression expected");
            ED_MakeConstBool (Expr, 0);
        } else if ((Flags & E_EVAL_UNEVAL) != E_EVAL_UNEVAL) {
            if (!ED_IsConstBool (Expr)) {
                /* Set the test flag */
                ED_RequireTest (Expr);

                /* Load the value */
                LoadExpr (CF_FORCECHAR, Expr);

                /* Append deferred inc/dec at sequence point */
                DoDeferred (SQP_KEEP_TEST, Expr);

                /* Clear the test flag */
                ED_RequireNoTest (Expr);

                if (HasFalseJump == 0) {
                    /* Remember that the jump is used */
                    HasFalseJump = 1;
                    /* Get a label for false expressions */
                    FalseLab = GetLocalLabel ();
                }

                /* Generate the jump */
                g_falsejump (CF_NONE, FalseLab);
            } else {
                /* Constant boolean subexpression could still have deferred inc/dec
                ** operations, so just flush their side-effects at this sequence
                ** point.
                */
                DoDeferred (SQP_KEEP_NONE, Expr);

                if (ED_IsConstFalse (Expr)) {
                    /* Skip remaining */
                    Flags |= E_EVAL_UNEVAL;
                }
            }
        }

        /* Parse more boolean and's */
        while (CurTok.Tok == TOK_BOOL_AND) {

            ED_Init (&Expr2);
            Expr2.Flags = Flags;

            /* Skip the && */
            NextToken ();

            /* Get rhs */
            GetCodePos (&Start);
            hie2 (&Expr2);
            if ((Flags & E_EVAL_UNEVAL) == E_EVAL_UNEVAL) {
                RemoveCode (&Start);
            }

            /* Check type */
            if (!ED_IsBool (&Expr2)) {
                Error ("Scalar expression expected");
                ED_MakeConstBool (&Expr2, 0);
            } else if ((Flags & E_EVAL_UNEVAL) != E_EVAL_UNEVAL) {
                if (!ED_IsConstBool (&Expr2)) {
                    ED_RequireTest (&Expr2);
                    LoadExpr (CF_FORCECHAR, &Expr2);

                    /* Append deferred inc/dec at sequence point */
                    DoDeferred (SQP_KEEP_TEST, &Expr2);

                    /* Do short circuit evaluation */
                    if (CurTok.Tok == TOK_BOOL_AND) {
                        if (HasFalseJump == 0) {
                            /* Remember that the jump is used */
                            HasFalseJump = 1;
                            /* Get a label for false expressions */
                            FalseLab = GetLocalLabel ();
                        }
                        g_falsejump (CF_NONE, FalseLab);
                    } else {
                        /* We need the true label for the last expression */
                        HasTrueJump = 1;
                    }
                } else {
                    /* Constant boolean subexpression could still have deferred inc/
                    ** dec operations, so just flush their side-effects at this
                    ** sequence point.
                    */
                    DoDeferred (SQP_KEEP_NONE, &Expr2);

                    if (ED_IsConstFalse (&Expr2)) {
                        /* Skip remaining */
                        Flags |= E_EVAL_UNEVAL;
                        /* The value of the expression will be false */
                        ED_MakeConstBool (Expr, 0);
                    }
                }
            }

            /* Propagate viral flags */
            if ((Expr->Flags & E_EVAL_UNEVAL) != E_EVAL_UNEVAL) {
                ED_PropagateFrom (Expr, &Expr2);
            }

        }

        /* Last expression */
        if ((Flags & E_EVAL_UNEVAL) != E_EVAL_UNEVAL) {
            if (HasFalseJump || HasTrueJump) {
                if (*TrueLabAllocated == 0) {
                    /* Get a label that we will use for true expressions */
                    *TrueLab = GetLocalLabel ();
                    *TrueLabAllocated = 1;
                }
                if (!ED_IsConstAbs (&Expr2)) {
                    /* Will branch to true and fall to false */
                    g_truejump (CF_NONE, *TrueLab);
                } else {
                    /* Will jump away */
                    g_jump (*TrueLab);
                }
                /* The result is an rvalue in primary */
                ED_FinalizeRValLoad (Expr);
                /* No need to test as the result will be jumped to */
                ED_TestDone (Expr);
            }
        }

        if (HasFalseJump) {
            /* Define the false jump label here */
            g_defcodelabel (FalseLab);
        }

        /* Convert to bool */
        if ((ED_IsConstAbs (Expr) && Expr->IVal != 0) ||
            ED_IsAddrExpr (Expr)) {
            ED_MakeConstBool (Expr, 1);
        } else {
            Expr->Type = type_bool;
        }
        Expr->Port32 = 0;               /* oocc#120: a new value */

        /* Tell our caller that we're evaluating a boolean */
        return 1;
    }

    return 0;
}



static void hieOr (ExprDesc *Expr)
/* Process "exp || exp". */
{
    ExprFlags Flags = Expr->Flags & E_MASK_KEEP_SUBEXPR;
    int      AndOp;             /* Did we have a && operation? */
    unsigned TrueLab;           /* Jump to this label if true */
    int      HasTrueJump = 0;
    CodeMark Start;

    /* Call the next level parser */
    GetCodePos (&Start);
    AndOp = hieAnd (Expr, &TrueLab, &HasTrueJump);
    if ((Flags & E_EVAL_UNEVAL) == E_EVAL_UNEVAL) {
        RemoveCode (&Start);
    }

    /* Any boolean or's? */
    if (CurTok.Tok == TOK_BOOL_OR) {

        /* Check type */
        if (!ED_IsBool (Expr)) {
            Error ("Scalar expression expected");
            ED_MakeConstBool (Expr, 0);
        } else if ((Flags & E_EVAL_UNEVAL) != E_EVAL_UNEVAL) {

            if (!ED_IsConstBool (Expr)) {
                /* Test the lhs if we haven't had && operators. If we had them, the
                ** jump is already in place and there's no need to do the test.
                */
                if (!AndOp) {
                    /* Set the test flag */
                    ED_RequireTest (Expr);

                    /* Get first expr */
                    LoadExpr (CF_FORCECHAR, Expr);

                    /* Append deferred inc/dec at sequence point */
                    DoDeferred (SQP_KEEP_TEST, Expr);

                    /* Clear the test flag */
                    ED_RequireNoTest (Expr);

                    if (HasTrueJump == 0) {
                        /* Get a label that we will use for true expressions */
                        TrueLab = GetLocalLabel();
                        HasTrueJump = 1;
                    }

                    /* Jump to TrueLab if true */
                    g_truejump (CF_NONE, TrueLab);
                }
            } else {
                /* Constant boolean subexpression could still have deferred inc/dec
                ** operations, so just flush their side-effects at this sequence
                ** point.
                */
                DoDeferred (SQP_KEEP_NONE, Expr);

                if (ED_IsConstTrue (Expr)) {
                    /* Skip remaining */
                    Flags |= E_EVAL_UNEVAL;
                }
            }
        }

        /* while there's more expr */
        while (CurTok.Tok == TOK_BOOL_OR) {

            ExprDesc Expr2;
            ED_Init (&Expr2);
            Expr2.Flags = Flags;

            /* skip the || */
            NextToken ();

            /* Get rhs subexpression */
            GetCodePos (&Start);
            AndOp = hieAnd (&Expr2, &TrueLab, &HasTrueJump);
            if ((Flags & E_EVAL_UNEVAL) == E_EVAL_UNEVAL) {
                RemoveCode (&Start);
            }

            /* Check type */
            if (!ED_IsBool (&Expr2)) {
                Error ("Scalar expression expected");
                ED_MakeConstBool (&Expr2, 0);
            } else if ((Flags & E_EVAL_UNEVAL) != E_EVAL_UNEVAL) {

                if (!ED_IsConstBool (&Expr2)) {
                    /* If there is more to come, add shortcut boolean eval */
                    if (!AndOp) {
                        ED_RequireTest (&Expr2);
                        LoadExpr (CF_FORCECHAR, &Expr2);

                        /* Append deferred inc/dec at sequence point */
                        DoDeferred (SQP_KEEP_TEST, &Expr2);

                        if (HasTrueJump == 0) {
                            TrueLab = GetLocalLabel();
                            HasTrueJump = 1;
                        }
                        g_truejump (CF_NONE, TrueLab);
                    }
                } else {
                    /* Constant boolean subexpression could still have deferred inc/
                    ** dec operations, so just flush their side-effects at this
                    ** sequence point.
                    */
                    DoDeferred (SQP_KEEP_NONE, &Expr2);

                    if (ED_IsConstTrue (&Expr2)) {
                        /* Skip remaining */
                        Flags |= E_EVAL_UNEVAL;
                        /* The result is always true */
                        ED_MakeConstBool (Expr, 1);
                    }
                }
            }

            /* Propagate viral flags */
            if ((Expr->Flags & E_EVAL_UNEVAL) != E_EVAL_UNEVAL) {
                ED_PropagateFrom (Expr, &Expr2);
            }

        }

        /* Convert to bool */
        if ((ED_IsConstAbs (Expr) && Expr->IVal != 0) ||
            ED_IsAddrExpr (Expr)) {
            ED_MakeConstBool (Expr, 1);
        } else {
            Expr->Type = type_bool;
        }
    }

    /* If we really had boolean ops, generate the end sequence if necessary */
    if (HasTrueJump) {
        if ((Flags & E_EVAL_UNEVAL) != E_EVAL_UNEVAL) {
            /* False case needs to jump over true case */
            unsigned DoneLab = GetLocalLabel ();
            /* Load false only if the result is not true */
            g_getimmed (CF_INT | CF_CONST, 0, 0);   /* Load FALSE */
            g_falsejump (CF_NONE, DoneLab);

            /* Load the true value */
            g_defcodelabel (TrueLab);
            g_getimmed (CF_INT | CF_CONST, 1, 0);   /* Load TRUE */
            g_defcodelabel (DoneLab);
        } else {
            /* Load the true value */
            g_defcodelabel (TrueLab);
            g_getimmed (CF_INT | CF_CONST, 1, 0);   /* Load TRUE */
        }

        /* The result is an rvalue in primary */
        ED_FinalizeRValLoad (Expr);
        /* Condition codes are set */
        ED_TestDone (Expr);
        ED_MarkZeroOne (Expr);          /* oocc#176: 0 or 1 */
        Expr->Port32 = 0;               /* oocc#120: a new value */
    }
}



static void MoveTrueCvt (const CodeMark* Start, const CodeMark* End, const CodeMark* Target)
/* Move a "?:"'s true branch's conversion code, made after the false branch,
** in front of the true branch's jump to the end (at Target). Natively, the
** labels on that jump, where the true branch's own code ends (its "!x",
** "a < b", "x && y" or a nested "?:" ends in a label), move to the
** conversion's first insn: the paths that reach them must be converted too.
** And natively, the labels the conversion's first insn took when it was made,
** where the false branch's own code ends (a nested "?:" there, oodos's ask
** 6), stay at the end: they go back to the label pool, for the insn after the
** "?:". The conversion is the true branch's alone. On the 6502 the labels stay
** where they are (upstream's bugs, UPSTREAM-BUGS.md: there the first skips
** axlong, and the second goes through it a second time).
*/
{
    unsigned N = End->Pos - Start->Pos;
    if (N > 0) {
        CS_PoolLabels (CS->Code, CS_GetEntry (CS->Code, Start->Pos));
    }
    MoveCode (Start, End, Target);
    if (N > 0) {
        CodeEntry* First = CS_GetEntry (CS->Code, Target->Pos);
        CodeEntry* Jump  = CS_GetEntry (CS->Code, Target->Pos + N);
        if (CE_HasLabel (Jump)) {
            CS_MoveLabels (CS->Code, Jump, First);
        }
    }
}



static int IsStructByAddr (const Type* T)
/* oocc, the upstream fixes (review F3): true natively if T is a struct or
** union that no basic type replaces (3 bytes, or more than 4), so that a
** "?:" of it holds the chosen operand's address, not its value
*/
{
    return IsClassStruct (T) && GetStructReplacementType (T) == T;
}



static void DoDeferredArm (ExprDesc* Arm, int ByAddr)
/* A "?:" operand's deferred inc/dec, the operand kept in the primary. oocc
** (the second review, N3): natively, a struct loaded by its address
** (IsStructByAddr) keeps its address, as many bytes as a data pointer, not
** the struct's
*/
{
    const Type* T = Arm->Type;
    if (ByAddr) {
        Arm->Type = (DataModelLarge || IsFarObj (T))? type_ulong : type_uint;
    }
    DoDeferred (SQP_KEEP_EXPR, Arm);
    Arm->Type = T;
}



static void hieQuest (ExprDesc* Expr)
/* Parse the ternary operator */
{
    int         FalseLab = 0;
    int         TrueLab = 0;
    CodeMark    SkippedBranch;
    CodeMark    TrueCodeEnd;
    ExprDesc    Expr2;          /* Expression 2 */
    ExprDesc    Expr3;          /* Expression 3 */
    int         Expr2IsNULL;    /* Expression 2 is a NULL pointer */
    int         Expr3IsNULL;    /* Expression 3 is a NULL pointer */
    unsigned    Mark2 = 0;      /* oocc#175: the arms' marks, as parsed */
    unsigned    Mark3 = 0;
    Type*       ResultType;     /* Type of result */
    const Type* ObjCT;          /* R253-1: two object pointers' type */
    int         ByAddr = 0;     /* oocc: a struct's address is the result */
    ExprFlags    Need = Expr->Flags & E_MASK_NEED;

    /* oocc (H1): natively, only a "?:" that is the whole of an expression
    ** statement or a for clause (or the arm of one) may leave its arms
    ** unloaded, its value unused. Every operator below this level uses its
    ** operand's value: *, ->, [], ++ and an assignment's left side use it as
    ** an address, and a "?:" in parentheses there must be loaded. So the
    ** operand is parsed as a value, and what was asked of this level is
    ** given back after it (upstream passes "unused" down, and stores
    ** through whatever the primary held, UPSTREAM-BUGS.md).
    */
    Expr->Flags &= ~E_MASK_NEED;

    /* Call the lower level eval routine */
    ExprWithCheck (hieOr, Expr);

    Expr->Flags = (Expr->Flags & ~E_MASK_NEED) | Need;

    /* Check if it's a ternary expression */
    if (CurTok.Tok == TOK_QUEST) {

        /* The constant condition must be compile-time known as well */
        int ConstantCond = ED_IsConstBool (Expr);
        ExprFlags Flags   = Expr->Flags & E_MASK_KEEP_RESULT;

        ED_Init (&Expr2);
        Expr2.Flags = Flags;
        ED_Init (&Expr3);
        Expr3.Flags = Flags;

        if (!ConstantCond) {
            /* Condition codes not set, request a test */
            ED_RequireTest (Expr);
            LoadExpr (CF_NONE, Expr);

            /* Append deferred inc/dec at sequence point */
            DoDeferred (SQP_KEEP_TEST, Expr);

            FalseLab = GetLocalLabel ();
            g_falsejump (CF_NONE, FalseLab);
        } else {
            /* Convert non-integer constant to boolean constant, so that we
            ** may just check it in an easier way later.
            */
            if (ED_IsConstTrue (Expr)) {
                ED_MakeConstBool (Expr, 1);
            } else if (ED_IsConstFalse (Expr)) {
                ED_MakeConstBool (Expr, 0);
            }

            /* Constant boolean subexpression could still have deferred inc/dec
            ** operations, so just flush their side-effects at this sequence point.
            */
            DoDeferred (SQP_KEEP_NONE, Expr);

            if (Expr->IVal == 0) {
                /* Remember the current code position */
                GetCodePos (&SkippedBranch);

                /* Expr2 is unevaluated when the condition is false */
                Expr2.Flags |= E_EVAL_UNEVAL;
            } else {
                /* Expr3 is unevaluated when the condition is true */
                Expr3.Flags |= E_EVAL_UNEVAL;
            }
        }

        /* Skip the question mark */
        NextToken ();

        /* Parse second expression. Remember for later if it is a NULL pointer
        ** constant expression, then load it into the primary.
        */
        ExprWithCheck (hie0, &Expr2);
        Mark2 = P32Get (&Expr2);
        Expr2IsNULL = ED_IsNullPtrConstant (&Expr2);
        if (!IsTypeVoid (Expr2.Type)    &&
            ED_YetToLoad (&Expr2)       &&
            (!ConstantCond || !ED_IsConst (&Expr2))) {
            /* Load it into the primary (oocc, review F3: natively, a struct
            ** with no basic type to replace it by its address, as an
            ** assignment's source and a member's access want it; upstream
            ** loads its first bytes as if they were the address, or stops,
            ** "Unknown address type", UPSTREAM-BUGS.md)
            */
            if (IsStructByAddr (Expr2.Type)) {
                ByAddr = 1;
                ED_AddrExpr (&Expr2);
            }
            LoadExpr (CF_NONE, &Expr2);

            /* Append deferred inc/dec at sequence point */
            DoDeferredArm (&Expr2, IsStructByAddr (Expr2.Type));

            ED_FinalizeRValLoad (&Expr2);
        } else {
            /* Constant subexpression could still have deferred inc/dec
            ** operations, so just flush their side-effects at this sequence
            ** point.
            */
            DoDeferred (SQP_KEEP_NONE, &Expr2);
        }
        Expr2.Type = PtrConversion (Expr2.Type);

        if (!ConstantCond) {
            /* Remember the current code position */
            GetCodePos (&TrueCodeEnd);

            /* Jump around the evaluation of the third expression */
            TrueLab = GetLocalLabel ();

            g_jump (TrueLab);

            /* Jump here if the first expression was false */
            g_defcodelabel (FalseLab);
        } else {
            if (Expr->IVal == 0) {
                /* Remove the load code of Expr2 */
                RemoveCode (&SkippedBranch);
            } else {
                /* Remember the current code position */
                GetCodePos (&SkippedBranch);
            }
        }

        ConsumeColon ();

        /* Parse third expression. Remember for later if it is a NULL pointer
        ** constant expression, then load it into the primary.
        */
        ExprWithCheck (hieQuest, &Expr3);
        Mark3 = P32Get (&Expr3);
        Expr3IsNULL = ED_IsNullPtrConstant (&Expr3);
        if (!IsTypeVoid (Expr3.Type)    &&
            ED_YetToLoad (&Expr3)       &&
            (!ConstantCond || !ED_IsConst (&Expr3))) {
            /* Load it into the primary (oocc: a struct by its address, as
            ** the second expression above)
            */
            if (IsStructByAddr (Expr3.Type)) {
                ByAddr = 1;
                ED_AddrExpr (&Expr3);
            }
            LoadExpr (CF_NONE, &Expr3);

            /* Append deferred inc/dec at sequence point */
            DoDeferredArm (&Expr3, IsStructByAddr (Expr3.Type));

            ED_FinalizeRValLoad (&Expr3);
        } else {
            /* Constant subexpression could still have deferred inc/dec
            ** operations, so just flush their side-effects at this sequence
            ** point.
            */
            DoDeferred (SQP_KEEP_NONE, &Expr3);
        }
        Expr3.Type = PtrConversion (Expr3.Type);

        if (ConstantCond && Expr->IVal != 0) {
            /* Remove the load code of Expr3 */
            RemoveCode (&SkippedBranch);
        }

        /* Check if any conversions are needed, if so, do them.
        ** Conversion rules for ?: expression are:
        **   - if both expressions are int expressions, default promotion
        **     rules for ints apply.
        **   - if both expressions have the same structure, union or void type,
        **     the result has the same type.
        **   - if both expressions are pointers to compatible types (possibly
        **     qualified differently), the result of the expression is an
        **     appropriately qualified version of the composite type.
        **   - if one of the expressions is a pointer and the other is a
        **     pointer to (possibly qualified) void, the resulting type is a
        **     pointer to appropriately qualified void.
        **   - if one of the expressions is a pointer and the other is
        **     a null pointer constant, the resulting type is that of the
        **     pointer type.
        **   - all other cases are flagged by an error.
        */
        if ((IsTypeFuncPtr (Expr2.Type) || IsTypeFuncPtr (Expr3.Type)) &&
            (IsClassPtr (Expr2.Type) || Expr2IsNULL) &&
            (IsClassPtr (Expr3.Type) || Expr3IsNULL) &&
            !(IsTypeFuncPtr (Expr2.Type) && IsTypeFuncPtr (Expr3.Type))) {
            /* oocc: natively a function pointer is 4 bytes and a data pointer
            ** 2. With a null pointer constant (0 or NULL) beside a function
            ** pointer, the result is the function pointer's type (C11
            ** 6.5.15p6 checks this before the void* rule), and the null
            ** branch, if loaded, is widened: X, the bank, is set. A function
            ** pointer beside a data pointer is answer 1's error.
            */
            if (Expr2IsNULL || Expr3IsNULL) {
                ResultType = TypeDup (Expr2IsNULL? Expr3.Type : Expr2.Type);
                if (!ConstantCond) {
                    if (Expr3IsNULL) {
                        g_typecast (CG_TypeOf (ResultType), CG_TypeOf (Expr3.Type));
                    } else {
                        CodeMark CvtCodeStart;
                        CodeMark CvtCodeEnd;
                        GetCodePos (&CvtCodeStart);
                        g_typecast (CG_TypeOf (ResultType), CG_TypeOf (Expr2.Type));
                        GetCodePos (&CvtCodeEnd);
                        MoveTrueCvt (&CvtCodeStart, &CvtCodeEnd, &TrueCodeEnd);
                    }
                }
            } else {
                Error ("Natively, a function pointer and a data pointer can't be converted to each other");
                /* The data pointer's type: no second error where it's used */
                ResultType = TypeDup (IsTypeFuncPtr (Expr2.Type)? Expr3.Type : Expr2.Type);
            }

        } else if ((IsClassPtr (Expr2.Type) && LongPtr (Expr2.Type) && Expr3IsNULL && IsClassInt (Expr3.Type)) ||
                   (Expr2IsNULL && IsClassInt (Expr2.Type) && IsClassPtr (Expr3.Type) && LongPtr (Expr3.Type))) {
            /* oocc: in the large data model a data pointer is 4 bytes, so an
            ** integer null pointer constant beside one is widened too, as
            ** beside a function pointer above: the result is the pointer's
            ** type, and the null branch, if loaded, has X set
            */
            int NullIs3 = IsClassPtr (Expr2.Type) && Expr3IsNULL && IsClassInt (Expr3.Type);
            ResultType = TypeDup (NullIs3? Expr2.Type : Expr3.Type);
            if (!ConstantCond) {
                if (NullIs3) {
                    g_typecast (CG_TypeOf (ResultType), CG_TypeOf (Expr3.Type) | CF_UNSIGNED);
                } else {
                    CodeMark CvtCodeStart;
                    CodeMark CvtCodeEnd;
                    GetCodePos (&CvtCodeStart);
                    g_typecast (CG_TypeOf (ResultType), CG_TypeOf (Expr2.Type) | CF_UNSIGNED);
                    GetCodePos (&CvtCodeEnd);
                    MoveTrueCvt (&CvtCodeStart, &CvtCodeEnd, &TrueCodeEnd);
                }
            }

        } else if (IsClassInt (Expr2.Type) && IsClassInt (Expr3.Type)) {

            CodeMark    CvtCodeStart;
            CodeMark    CvtCodeEnd;
            CodeMark    Expr3CvtCodeStart;


            /* Get common type */
            ResultType = TypeDup (ArithmeticConvert (Expr2.Type, Expr3.Type));

            /* Convert the third expression to this type if needed. Remember
            ** where the conversion code starts, since it has to be removed
            ** again if a constant condition eliminated the third expression.
            */
            GetCodePos (&Expr3CvtCodeStart);
            TypeConversion (&Expr3, ResultType);

            if (ConstantCond && Expr->IVal != 0) {
                /* Expr3 is dead, remove its conversion code */
                RemoveCode (&Expr3CvtCodeStart);
            }

            /* Emit conversion code for the second expression, but remember
            ** where it starts and ends.
            */
            GetCodePos (&CvtCodeStart);
            TypeConversion (&Expr2, ResultType);
            GetCodePos (&CvtCodeEnd);

            if (!ConstantCond) {
                /* If we had conversion code, move it to the right place */
                if (!CodeRangeIsEmpty (&CvtCodeStart, &CvtCodeEnd)) {
                    MoveTrueCvt (&CvtCodeStart, &CvtCodeEnd, &TrueCodeEnd);
                }
            } else if (Expr->IVal == 0) {
                /* Expr2 is dead, remove its conversion code */
                RemoveCode (&CvtCodeStart);
            }

        } else if (IsClassPtr (Expr2.Type) && IsClassPtr (Expr3.Type)) {
            /* If one of the two is 'void *', the result type is a pointer to
            ** appropriately qualified void.
            */
            if (IsTypeVoid (Indirect (Expr2.Type))) {
                ResultType = NewPointerTo (Indirect (Expr2.Type));
                ResultType[1].C |= GetQualifier (Indirect (Expr3.Type));
            } else if (IsTypeVoid (Indirect (Expr3.Type))) {
                ResultType = NewPointerTo (Indirect (Expr3.Type));
                ResultType[1].C |= GetQualifier (Indirect (Expr2.Type));
            } else if ((ObjCT = ObjCCondType (Expr2.Type, Expr3.Type)) != 0) {
                /* R253-1: two object pointers, Objective-C's rule */
                ResultType = TypeDup (ObjCT);
            } else {
                /* Must point to compatible types */
                if (TypeCmp (Expr2.Type, Expr3.Type).C < TC_VOID_PTR) {
                    TypeCompatibilityDiagnostic (Expr2.Type, Expr3.Type,
                        1, "Incompatible pointer types in ternary: '%s' and '%s'");
                    /* Avoid further errors */
                    ResultType = NewPointerTo (type_void);
                } else {
                    /* Result has the properly qualified composite type */
                    ResultType = TypeDup (Expr2.Type);
                    TypeComposition (ResultType, Expr3.Type);
                    ResultType[1].C |= GetQualifier (Indirect (Expr3.Type));
                }
            }
        } else if (IsClassPtr (Expr2.Type) && Expr3IsNULL) {
            /* Result type is pointer, no cast needed */
            ResultType = TypeDup (Expr2.Type);
        } else if (Expr2IsNULL && IsClassPtr (Expr3.Type)) {
            /* Result type is pointer, no cast needed */
            ResultType = TypeDup (Expr3.Type);
        } else if (IsTypeVoid (Expr2.Type) && IsTypeVoid (Expr3.Type)) {
            /* Result type is void */
            ResultType = TypeDup (type_void);
        } else {
            if (IsClassStruct (Expr2.Type) && IsClassStruct (Expr3.Type) &&
                TypeCmp (Expr2.Type, Expr3.Type).C == TC_IDENTICAL) {
                /* Result type is struct/union */
                ResultType = TypeDup (Expr2.Type);
            } else {
                TypeCompatibilityDiagnostic (Expr2.Type, Expr3.Type, 1,
                    "Incompatible types in ternary '%s' with '%s'");
                ResultType = TypeDup (Expr2.Type);      /* Doesn't matter here */
            }
        }

        /* oocc 1.5: a near pointer beside a far one, in MEDIUM, is made far,
        ** bank 0, as a near struct's address is beside a __far struct's
        ** (spec/abi-65816.md 9.10): converted where it was loaded
        */
        {
            int Far2 = 0;
            int Far3 = 0;
            if (IsClassPtr (Expr2.Type) && IsClassPtr (Expr3.Type) &&
                !IsTypeFuncPtr (Expr2.Type) && !IsTypeFuncPtr (Expr3.Type)) {
                Far2 = IsFarPtr (Expr2.Type);
                Far3 = IsFarPtr (Expr3.Type);
            } else if (IsStructByAddr (Expr2.Type) && IsStructByAddr (Expr3.Type)) {
                Far2 = IsFarObj (Expr2.Type);
                Far3 = IsFarObj (Expr3.Type);
                if (Far2 != Far3) {
                    ResultType[0].C |= T_QUAL_FARDATA;
                }
            }
            if (Far2 != Far3) {
                if (!Far3 && ED_IsLocPrimary (&Expr3) &&
                    (!ConstantCond || Expr->IVal == 0)) {
                    g_typecast (CF_LONG | CF_UNSIGNED, CF_INT | CF_UNSIGNED);
                }
                if (!Far2 && ED_IsLocPrimary (&Expr2)) {
                    if (!ConstantCond) {
                        CodeMark CvtCodeStart;
                        CodeMark CvtCodeEnd;
                        GetCodePos (&CvtCodeStart);
                        g_typecast (CF_LONG | CF_UNSIGNED, CF_INT | CF_UNSIGNED);
                        GetCodePos (&CvtCodeEnd);
                        MoveTrueCvt (&CvtCodeStart, &CvtCodeEnd, &TrueCodeEnd);
                    } else if (Expr->IVal != 0) {
                        g_typecast (CF_LONG | CF_UNSIGNED, CF_INT | CF_UNSIGNED);
                    }
                }
            }
        }

        if (!ConstantCond) {
            /* Define the final label */
            g_defcodelabel (TrueLab);
            /* Set up the result expression type */
            ED_FinalizeRValLoad (Expr);
            /* Restore the original evaluation flags */
            Expr->Flags = (Expr->Flags & ~E_MASK_KEEP_RESULT) | Flags;
        } else {
            if (Expr->IVal != 0) {
                *Expr = Expr2;
            } else {
                *Expr = Expr3;
            }
            /* The result expression is always an rvalue */
            ED_MarkExprAsRVal (Expr);
        }

        /* Setup the target expression */
        Expr->Type = ResultType;

        /* oocc: a struct's address in the primary: the struct is referenced
        ** there, an rvalue still (a "?:" is no lvalue)
        */
        if (ByAddr && IsStructByAddr (ResultType) && ED_IsLocPrimary (Expr)) {
            ED_IndExpr (Expr);
            ED_MarkExprAsRVal (Expr);
        }

        /* Propagate viral flags */
        if ((Expr2.Flags & E_EVAL_UNEVAL) != E_EVAL_UNEVAL) {
            ED_PropagateFrom (Expr, &Expr2);
        }
        if ((Expr3.Flags & E_EVAL_UNEVAL) != E_EVAL_UNEVAL) {
            ED_PropagateFrom (Expr, &Expr3);
        }

        /* oocc#120: the arms were checked where they were converted;
        ** oocc#175: the result needs the bits the wider arm needs
        */
        P32Choose (Expr, Mark2, Mark3);
    }
}



void hie1 (ExprDesc* Expr)
/* Parse first level of expression hierarchy. */
{
    /* oocc: whether the result is used (plans/unused-warn.md) */
    int Unused = (Expr->Flags & E_MASK_NEED) == E_NEED_NONE;
    unsigned long First = CurTokNum;
    SymEntry* Bare = 0;

    hieQuest (Expr);
    switch (CurTok.Tok) {

        case TOK_ASSIGN:
            /* oocc: a plain store to a variable named here doesn't read it,
            ** if the assignment's value isn't used either, as gcc
            ** (plans/unused-warn.md). oocc#8: if it is used here, it may
            ** still not be, the store in parentheses or a comma's operand:
            ** BareUnused decides when it knows.
            */
            if (Expr->StoreSym != 0 && ED_IsLVal (Expr)) {
                if (!Unused) {
                    Bare = Expr->StoreSym;
                } else if (Expr->StoreSym->Reads > 0) {
                    --Expr->StoreSym->Reads;
                }
            }
            OpAssign (0, Expr, "=");
            if (Bare != 0) {
                Expr->BareSym = Bare;
                Expr->BareFirst = First;
                Expr->BareNext = CurTokNum;
            }
            break;

        case TOK_PLUS_ASSIGN:
            OpAddSubAssign (&GenPASGN, Expr, "+=");
            break;

        case TOK_MINUS_ASSIGN:
            OpAddSubAssign (&GenSASGN, Expr, "-=");
            break;

        case TOK_MUL_ASSIGN:
            OpAssign (&GenMASGN, Expr, "*=");
            break;

        case TOK_DIV_ASSIGN:
            OpAssign (&GenDASGN, Expr, "/=");
            break;

        case TOK_MOD_ASSIGN:
            OpAssign (&GenMOASGN, Expr, "%=");
            break;

        case TOK_SHL_ASSIGN:
            OpAssign (&GenSLASGN, Expr, "<<=");
            break;

        case TOK_SHR_ASSIGN:
            OpAssign (&GenSRASGN, Expr, ">>=");
            break;

        case TOK_AND_ASSIGN:
            OpAssign (&GenAASGN, Expr, "&=");
            break;

        case TOK_XOR_ASSIGN:
            OpAssign (&GenXOASGN, Expr, "^=");
            break;

        case TOK_OR_ASSIGN:
            OpAssign (&GenOASGN, Expr, "|=");
            break;

        default:
            break;
    }
}



void hie0 (ExprDesc *Expr)
/* Parse comma operator. */
{
    ExprFlags Flags = Expr->Flags & E_MASK_KEEP_MAKE;
    unsigned PrevErrorCount = ErrorCount;
    CodeMark Start, End;
    unsigned long First = CurTokNum;    /* oocc#8: the whole one's first token */
    unsigned long Last = First;         /* and this operand's */

    /* Remember the current code position */
    GetCodePos (&Start);

    hie1 (Expr);
    while (CurTok.Tok == TOK_COMMA) {
        /* oocc#8: a comma's left operand's value is unused */
        BareUnused (Expr, Last);

        /* Append deferred inc/dec at sequence point */
        DoDeferred (SQP_KEEP_NONE, Expr);

        /* If the expression has no observable effect and isn't cast to type
        ** void, emit a warning and remove useless code if any.
        */
        GetCodePos (&End);
        if (CodeRangeIsEmpty (&Start, &End) ||
            (Expr->Flags & E_SIDE_EFFECTS) == 0) {

            if (!ED_MayHaveNoEffect (Expr)  &&
                IS_Get (&WarnNoEffect)      &&
                PrevErrorCount == ErrorCount) {
                Warning ("Left-hand operand of comma expression has no effect");
            }

            /* Remove code with no effect */
            RemoveCode (&Start);
        }

        PrevErrorCount = ErrorCount;

        /* Remember the current code position */
        GetCodePos (&Start);

        /* Keep viral flags propagated from subexpressions */
        Flags |= Expr->Flags & E_MASK_VIRAL;

        /* Reset the expression */
        ED_Init (Expr);
        Expr->Flags = Flags & ~E_MASK_VIRAL;
        NextToken ();
        Last = CurTokNum;
        hie1 (Expr);

        /* oocc (N4): natively, a struct result is no lvalue, though loaded as
        ** one (its loads as they were): (x, s).m = 1 is refused (upstream
        ** stores to s, UPSTREAM-BUGS.md). H6: nor is any other (C11 6.5.17):
        ** (c, x) = 5, (c, x)++ and &(c, x) are refused too. J3: an array or a
        ** function is converted to a pointer (C11 6.3.2.1): sizeof (c, a) is
        ** a pointer's size, not the array's (upstream, UPSTREAM-BUGS.md). The
        ** address is as it was, an rvalue, as hieQuest's arms are.
        */
            Expr->Flags |= E_NOT_LVAL;
        Expr->Type = PtrConversion (Expr->Type);
    }

    /* oocc#8: the last operand's value is the whole one's: a plain store
    ** there is still one (BareUnused)
    */
    if (Expr->BareSym != 0 && Expr->BareFirst == Last && Expr->BareNext == CurTokNum) {
        Expr->BareFirst = First;
    }

    /* Propagate viral flags */
    Expr->Flags |= Flags & E_MASK_VIRAL;
}



void Expression0 (ExprDesc* Expr)
/* Evaluate an expression via hie0 and put the result into the primary register.
** The expression is completely evaluated and all side effects complete.
*/
{
    ExprFlags Flags = Expr->Flags & E_MASK_KEEP_RESULT;
    unsigned long First = CurTokNum;

    /* Only check further after the expression is evaluated */
    ExprWithCheck (hie0, Expr);

    /* oocc#8: a statement's, or a for clause's, value is unused */
    if ((Flags & E_MASK_NEED) == E_NEED_NONE) {
        BareUnused (Expr, First);
    }

    if ((Expr->Flags & Flags & E_MASK_EVAL) != (Flags & E_MASK_EVAL)) {
        Internal ("Expression flags tampered: %08lX", (unsigned long) Flags);
    }

    if (ED_YetToLoad (Expr)) {
        LoadExpr (CF_NONE, Expr);
    }

    /* Append deferred inc/dec at sequence point */
    DoDeferred (SQP_KEEP_EXPR, Expr);
}



void BoolExpr (void (*Func) (ExprDesc*), ExprDesc* Expr)
/* Will evaluate an expression via the given function. If the result is not
** something that may be evaluated in a boolean context, a diagnostic will be
** printed, and the value is replaced by a constant one to make sure there
** are no internal errors that result from this input error.
*/
{
    ExprWithCheck (Func, Expr);
    if (!ED_IsBool (Expr)) {
        Error ("Scalar expression expected");
        /* To avoid any compiler errors, make the expression a valid int */
        ED_MakeConstBool (Expr, 1);
    }
}



ExprDesc NoCodeConstExpr (void (*Func) (ExprDesc*))
/* Get an expression evaluated via the given function. If the result is not a
** constant expression without runtime code generated, a diagnostic will be
** printed, and the value is replaced by a constant one to make sure there are
** no internal errors that result from this input error.
*/
{
    ExprDesc Expr;
    ED_Init (&Expr);

    Expr.Flags |= E_EVAL_C_CONST;
    MarkedExprWithCheck (Func, &Expr);
    if (!ED_IsConst (&Expr) || !ED_CodeRangeIsEmpty (&Expr)) {
        Error ("Constant expression expected");
        /* To avoid any compiler errors, make the expression a valid const */
        Expr.Flags &= E_MASK_RTYPE | E_MASK_KEEP_MAKE;
        Expr.Flags |= E_LOC_NONE;

        /* Remove any non-constant code generated */
        if (!ED_CodeRangeIsEmpty (&Expr)) {
            RemoveCodeRange (&Expr.Start, &Expr.End);
        }
    }

    /* Return by value */
    return Expr;
}



ExprDesc NoCodeConstAbsIntExpr (void (*Func) (ExprDesc*))
/* Get an expression evaluated via the given function. If the result is not a
** constant numeric integer value without runtime code generated, a diagnostic
** will be printed, and the value is replaced by a constant one to make sure
** there are no internal errors that result from this input error.
*/
{
    ExprDesc Expr;
    ED_Init (&Expr);

    Expr.Flags |= E_EVAL_C_CONST;
    MarkedExprWithCheck (Func, &Expr);
    if (!ED_IsConstAbsInt (&Expr) || !ED_CodeRangeIsEmpty (&Expr)) {
        Error ("Constant integer expression expected");
        /* To avoid any compiler errors, make the expression a valid const */
        ED_MakeConstAbsInt (&Expr, 1);

        /* Remove any non-constant code generated */
        if (!ED_CodeRangeIsEmpty (&Expr)) {
            RemoveCodeRange (&Expr.Start, &Expr.End);
        }
    }

    /* Return by value */
    return Expr;
}
