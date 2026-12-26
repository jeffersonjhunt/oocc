/*****************************************************************************/
/*                                                                           */
/*                                exprdesc.h                                 */
/*                                                                           */
/*                      Expression descriptor structure                      */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 2002-2010, Ullrich von Bassewitz                                      */
/*                Roemerstrasse 52                                           */
/*                D-70794 Filderstadt                                        */
/* EMail:         uz@cc65.org                                                */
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



#ifndef EXPRDESC_H
#define EXPRDESC_H



#include <inttypes.h>
#include <string.h>

/* common */
#include "fp.h"

/* cc65 */
#include "asmcode.h"
#include "datatype.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* Defines for the flags field of the expression descriptor */
/* oocc: the flags are 32 bits, more than an unsigned holds natively (16):
** every variable, parameter and field that carries them is an ExprFlags, and
** each constant a uint32_t, so that ~ of one keeps the high bits (oocc#2)
*/
typedef uint32_t ExprFlags;

/* Location: Where is the value we're talking about?
**
** Remarks:
** - E_LOC_<else> refers to any other than E_LOC_NONE and E_LOC_PRIMARY.
** - E_LOC_EXPR can be regarded as a generalized E_LOC_<else>.
** - E_LOC_NONE can be regarded as E_LOC_PRIMARY + E_ADDRESS_OF unless
**    remarked otherwise (see below).
** - An E_LOC_NONE value is not considered to be an "address".
** - ref-load doesn't change the location, while rval-load puts into the
**    primary register a "temporary" that is the straight integer rvalue or
**    a "delegate" to the real rvalue somewhere else.
** - ref-load doesn't change the rval/lval category of the expression,
**    while rval-load converts it to an rvalue if it wasn't.
** - In practice, ref-load is unimplemented, and can be simulated with
**    adding E_ADDRESS_OF temporaily through LoadExpr + FinalizeLoad,
**    whilst val-load is done with LoadExpr + FinalizeRValLoad.
**
** E_LOC_NONE     -- ref-load     -> + E_LOADED (int rvalue)
** E_LOC_PRIMARY  -- ref-load     -> + E_LOADED (unchanged)
** E_LOC_<else>   -- ref-load     -> + E_LOADED (reference lvalue)
** + E_ADDRESS_OF -- ref-load     -> + E_LOADED (address rvalue)
** E_LOC_NONE     -- val-load     -> E_LOC_PRIMARY (int rvalue)
** E_LOC_PRIMARY  -- val-load     -> E_LOC_PRIMARY (unchanged)
** E_LOC_<else>   -- val-load     -> E_LOC_PRIMARY (rvalue/delegate)
** + E_ADDRESS_OF -- val-load     -> E_LOC_PRIMARY (address rvalue)
** E_LOC_NONE     -- take address -> (error)
** E_LOC_PRIMARY  -- take address -> + E_ADDRESS_OF (or error)
** E_LOC_EXPR     -- take address -> E_LOC_PRIMARY (address)
** E_LOC_<else>   -- take address -> + E_ADDRESS_OF (address)
** + E_ADDRESS_OF -- take address -> (error)
** E_LOC_NONE     -- dereference  -> E_LOC_ABS (lvalue reference)
** E_LOC_PRIMARY  -- dereference  -> E_LOC_EXPR (lvalue reference)
** E_LOC_<else>   -- dereference  -> E_LOC_EXPR (pointed-to-value, must load)
** + E_ADDRESS_OF -- dereference  -> (lvalue reference)
*/
#define E_MASK_LOC               UINT32_C(0x01FF)
#define E_LOC_NONE               UINT32_C(0x0000)        /* Pure rvalue with no storage */
#define E_LOC_ABS                UINT32_C(0x0001)        /* Absolute numeric addressed variable */
#define E_LOC_GLOBAL             UINT32_C(0x0002)        /* Global variable */
#define E_LOC_STATIC             UINT32_C(0x0004)        /* Local static variable */
/* 0x0008 was cc65's E_LOC_REGISTER, a register variable (oocc: gone,
** plans/clean-fork.md, unit 3)
*/
#define E_LOC_STACK              UINT32_C(0x0010)        /* Value on the stack */
#define E_LOC_PRIMARY            UINT32_C(0x0020)        /* Temporary in primary register */
#define E_LOC_EXPR               UINT32_C(0x0040)        /* A location that the primary register points to */
#define E_LOC_LITERAL            UINT32_C(0x0080)        /* Literal in the literal pool */
#define E_LOC_CODE               UINT32_C(0x0100)        /* C code label location (&&Label) */

/* Immutable location addresses (immutable bases and offsets) */
#define E_LOC_CONST              (E_LOC_NONE | E_LOC_ABS | E_LOC_GLOBAL | E_LOC_STATIC | \
                                  E_LOC_LITERAL | E_LOC_CODE)

/* Not-so-immutable location addresses (stack offsets may change dynamically) */
#define E_LOC_QUASICONST         (E_LOC_CONST | E_LOC_STACK)

/* Expression type modifiers */
#define E_ADDRESS_OF             UINT32_C(0x0400)        /* Expression is the address of the lvalue */

/* lvalue/rvalue in C language's sense */
#define E_MASK_RTYPE             UINT32_C(0x0800)
#define E_RTYPE_RVAL             UINT32_C(0x0000)
#define E_RTYPE_LVAL             UINT32_C(0x0800)

/* Expression status */
#define E_LOADED                 UINT32_C(0x1000)        /* Expression is loaded in primary */
#define E_CC_SET                 UINT32_C(0x2000)        /* Condition codes are set */
#define E_HAVE_MARKS             UINT32_C(0x4000)        /* Code marks are valid */
#define E_SIDE_EFFECTS           UINT32_C(0x8000)        /* Expression has had side effects */

/* Optimization hints */
#define E_MASK_NEED              UINT32_C(0x030000)
#define E_NEED_EAX               UINT32_C(0x000000)      /* Expression result needs to be loaded in Primary */
#define E_NEED_NONE              UINT32_C(0x010000)      /* Expression result is unused */
#define E_NEED_TEST              UINT32_C(0x020000)      /* Expression needs a test to set cc */

/* Expression evaluation requirements.
** Usage: (Flags & E_EVAL_<Flag>) == E_EVAL_<Flag>
**
** Remark:
** - Expression result, that is the "final value" of the expression, is no
**    more than one of the effects of the whole expression. Effects other
**    than it are usually consided "side-effects" in this regard.
** - The compiler front end cannot know things determined by the linker,
**    such as the actual address of an object with static storage. What it
**    can know is categorized as "compiler-known" here.
** - The concept "immutable" here means that once something is determined
**    (not necessarily by the compiler), it will never change. This is not
**    the same meaning as the "constant" word in the C standard.
** - The concept "compile-time" ( not to be confued with "compiler-known"),
**    or "static" (compared to "run-time" as in "_Static_assert" in C, not
**    to be confused with the "static" storage) here means that something
**    has no run-time behaviors, enforced by the fact that it generates no
**    target code (hence "no-code"). It is closely related to the concepts
**    above but not the same.
** - An "unevaluated" expression is special and different from the above:
**    while it generates no code, cannot change its "value" (it actually has
**    no value), and must be completely handled by the compiler front-end,
**    it is unique in that it is not "evaluated" while the others are, and
**    the codegen routine of such an expression is usually separated from
**    the normally evaluated ones. Therefore it is treated differently from
**    the above and uses a separate flag that implies none of the above.
** - The "maybe-unused" flag is to suppress the checking and warning on
**    expressions with no effects. It doesn't have any special meanings
**    beyond that, and is independent from the E_NEED_<flag>s. All
**    "unevaluated" expressions are  flagged as "maybe-unused" just to
**    avoid unnecessary warnings.
**
** Relationship of some concepts:
** - "no-code" implies "no-side-effects"
** - "immutable" = "compiler-known" OR "no-code"
** - "constant expression" in C = "compiler-known" AND "no-code", with minor differences
*/
#define E_MASK_EVAL              UINT32_C(0xFC0000)
#define E_EVAL_NONE              UINT32_C(0x000000)      /* No requirements */
#define E_EVAL_IMMUTABLE_RESULT  UINT32_C(0x040000)      /* Expression result must be immutable */
#define E_EVAL_COMPILER_KNOWN    UINT32_C(0x0C0000)      /* Expression result must be known to the compiler */
#define E_EVAL_NO_SIDE_EFFECTS   UINT32_C(0x100000)      /* Evaluation must have no side effects */
#define E_EVAL_NO_CODE           UINT32_C(0x340000)      /* Evaluation must generate no code */
#define E_EVAL_MAYBE_UNUSED      UINT32_C(0x400000)      /* Expression result may be unused */
#define E_EVAL_UNEVAL            UINT32_C(0xC00000)      /* Expression is unevaluated */

/* Expression result must be known to the compiler and generate no code to load */
#define E_EVAL_C_CONST           (E_EVAL_COMPILER_KNOWN | E_EVAL_NO_CODE)

/* oocc C4(e): natively in the large data model, an E_LOC_EXPR whose
** address in the primary is a static object's element, so in the data
** bank (spec/abi-65816.md 9.3): A and X hold all 24 bits as for any
** pointer, and the templates may reach it by its low 16 through DBR
** (9.4). Set only by parseadd's subscript of a static by name, after
** ED_IndExpr; cleared wherever the location changes, and kept by none of
** the masks below.
*/
#define E_DATA_BANK              UINT32_C(0x1000000)

/* oocc, the upstream fixes (review F1): natively, the address of a
** static object, a global or a literal whose constant offset, folded by
** pointer arithmetic (expr.c's WrapAddrOffs), lies outside the object
** (from $8000 where its size isn't known): loaded as 24 bits its bank is
** the object's, ^sym, as a variable index's is, and as an immediate it
** is taken in 16 bits (CF_OBJBANK). An integer's fold clears it; kept by
** none of the masks below.
*/
#define E_OBJ_BANK               UINT32_C(0x2000000)

/* oocc, the upstream fixes (the second review, N1): natively, the address
** of a static object, a global or a literal whose offset an integer's
** fold changed, as in (char *) ((long) buf + 0x10000L): in the large
** model, a later constant pointer step on it is folded as upstream folds
** it, the 24-bit sum (expr.c's WrapAddrOffs). Kept by none of the masks
** below.
*/
#define E_INT_OFFS               UINT32_C(0x4000000)

/* oocc (N4, plans/struct-rvalue.md): natively, a struct that C says is
** no lvalue though it is loaded as one, so that its loads are as they
** were (a comma's result, a struct assignment's value referenced in the
** primary, a "?:" of a struct loaded by its address when its arms aren't
** loaded), and its members: an assignment, ++, -- or & on it is refused
** as on an rvalue (ED_IsModifiable). Cleared where the location changes
** (ED_FinalizeRValLoad, ED_AddrExpr, ED_IndExpr), and kept by none of the
** masks below.
*/
#define E_NOT_LVAL               UINT32_C(0x8000000)

/* oocc#176: a value in the primary that is 0 or 1, as a comparison's, a
** "!", a "&&" or a "||" leaves it (set by each after its code): converted to
** _Bool, it needs no test. Cleared wherever the location changes
** (ED_FinalizeRValLoad, ED_AddrExpr, ED_IndExpr), so by any operation on
** the value, and kept by none of the masks below.
*/
#define E_ZERO_ONE               UINT32_C(0x10000000)

/* Flags to combine from subexpressions */
#define E_MASK_VIRAL             (E_SIDE_EFFECTS)

/* Flags to keep in subexpressions of most operations other than ternary */
#define E_MASK_KEEP_SUBEXPR      (E_MASK_EVAL)

/* Flags to keep for the two result subexpressions of the ternary operation */
#define E_MASK_KEEP_RESULT       (E_MASK_NEED | E_MASK_EVAL)

/* Flags to keep when using the ED_Make functions */
#define E_MASK_KEEP_MAKE         (E_HAVE_MARKS | E_MASK_KEEP_RESULT)

/* Forward */
struct Literal;

/* Describe the result of an expression */
typedef struct ExprDesc ExprDesc;
struct ExprDesc {
    const Type*         Type;           /* C type of the expression */
    ExprFlags           Flags;          /* Properties of the expression */
    uintptr_t           Name;           /* Name pointer or label number */
    struct SymEntry*    Sym;            /* Symbol table entry if any */
    struct SymEntry*    StoreSym;       /* oocc: the variable this lvalue lies in, named directly (x, x.m,
                                        ** or x[i] of an array x): a plain store to it takes back the read
                                        ** that naming it counted (plans/unused-warn.md) */
    /* oocc#8: the expression whose tokens are BareFirst up to BareNext (CurTokNum) is a plain store to BareSym, as
    ** StoreSym has it, in parentheses or last after commas, whose read is still counted: if its value is then
    ** unused, the read is taken back (plans/unused-warn.md's M1)
    */
    struct SymEntry*    BareSym;
    unsigned long       BareFirst;
    unsigned long       BareNext;
    IValT               IVal;           /* Integer value if expression constant (oocc#123: 64 bits) */
    unsigned char       Port32;         /* oocc#120: P32_ marks of the value's last operation (port32.h) */
    unsigned char       Port32Op;       /* oocc#120: and its operator, for P32_ARITH */
    unsigned char       Port32Width;    /* oocc#120: and the bits its value needs, for P32_RANGE */
    union {
        Double          FVal;           /* Floating point value */
        struct Literal* LVal;           /* Literal value */
    } V;

    /* Start and end of generated code */
    CodeMark            Start;
    CodeMark            End;
};



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



ExprDesc* ED_Init (ExprDesc* Expr);
/* Initialize an ExprDesc */



/*****************************************************************************/
/*                              Info Extraction                              */
/*****************************************************************************/



static inline ExprFlags ED_GetLoc (const ExprDesc* Expr)
/* Return the location flags from the expression */
{
    return (Expr->Flags & E_MASK_LOC);
}

static inline ExprFlags ED_GetNeeds (const ExprDesc* Expr)
/* Get flags about what the expression needs. */
{
    return (Expr->Flags & E_MASK_NEED);
}

const char* ED_GetLabelName (const ExprDesc* Expr, long Offs);
/* Return the assembler label name of the given expression. Beware: This
** function may use a static buffer, so the name may get "lost" on the second
** call to the function.
*/

/*****************************************************************************/
/*                                Predicates                                 */
/*****************************************************************************/



static inline int ED_IsLocNone (const ExprDesc* Expr)
/* Return true if the expression is an absolute value */
{
    return (Expr->Flags & E_MASK_LOC) == E_LOC_NONE;
}

static inline int ED_IsLocAbs (const ExprDesc* Expr)
/* Return true if the expression is referenced with an absolute address */
{
    return (Expr->Flags & E_MASK_LOC) == E_LOC_ABS;
}

static inline int ED_IsLocStack (const ExprDesc* Expr)
/* Return true if the expression is located on the stack */
{
    return (Expr->Flags & E_MASK_LOC) == E_LOC_STACK;
}

static inline int ED_IsLocPrimary (const ExprDesc* Expr)
/* Return true if the expression is an expression in the primary */
{
    return (Expr->Flags & E_MASK_LOC) == E_LOC_PRIMARY;
}

static inline int ED_IsLocExpr (const ExprDesc* Expr)
/* Return true if the expression is an expression referenced in the primary */
{
    return (Expr->Flags & E_MASK_LOC) == E_LOC_EXPR;
}

static inline int ED_IsDataBankExpr (const ExprDesc* Expr)
/* oocc: true if the expression is E_LOC_EXPR and its address is known to be
** in the data bank (E_DATA_BANK)
*/
{
    return (Expr->Flags & (E_MASK_LOC | E_DATA_BANK)) == (E_LOC_EXPR | E_DATA_BANK);
}

static inline int ED_IsLocConst (const ExprDesc* Expr)
/* Return true if the expression is a constant location of some sort */
{
    return ((Expr)->Flags & E_MASK_LOC & ~E_LOC_CONST) == 0;
}

static inline int ED_IsLocQuasiConst (const ExprDesc* Expr)
/* Return true if the expression is a constant location of some sort or on the
** stack.
*/
{
    return ED_IsLocConst (Expr) || ED_IsLocStack (Expr);
}

int ED_IsLocZP (const ExprDesc* Expr);
/* Return true if the expression is in a location on a zeropage */

static inline int ED_IsLocPrimaryOrExpr (const ExprDesc* Expr)
/* Return true if the expression is E_LOC_PRIMARY or E_LOC_EXPR */
{
    return ED_IsLocPrimary (Expr) || ED_IsLocExpr (Expr);
}

static inline int ED_NeedsPrimary (const ExprDesc* Expr)
/* Check if the expression needs to be in Primary. */
{
    return (Expr->Flags & E_MASK_NEED) == E_NEED_EAX;
}

static inline int ED_NeedsTest (const ExprDesc* Expr)
/* Check if the expression needs a test. */
{
    return (Expr->Flags & E_NEED_TEST) != 0;
}

static inline int ED_IsTested (const ExprDesc* Expr)
/* Check if the expression has set the condition codes. */
{
    return (Expr->Flags & E_CC_SET) != 0;
}

static inline int ED_YetToTest (const ExprDesc* Expr)
/* Check if the expression needs to be tested but not yet. */
{
    return ((Expr)->Flags & (E_NEED_TEST | E_CC_SET)) == E_NEED_TEST;
}

static inline int ED_IsLoaded (const ExprDesc* Expr)
/* Check if the expression is loaded.
** NOTE: This is currently unused and not working due to code complexity.
*/
{
    return (Expr->Flags & E_LOADED) != 0;
}

int ED_YetToLoad (const ExprDesc* Expr);
/* Check if the expression is yet to be loaded somehow. */

static inline int ED_NeedsConst (const ExprDesc* Expr)
/* Check if the expression need be immutable */
{
    return (Expr->Flags & E_EVAL_IMMUTABLE_RESULT) == E_EVAL_IMMUTABLE_RESULT;
}

static inline int ED_IsUneval (const ExprDesc* Expr)
/* Check if the expression is not to be evaluated */
{
    return (Expr->Flags & E_EVAL_UNEVAL) == E_EVAL_UNEVAL;
}

static inline int ED_MayHaveNoEffect (const ExprDesc* Expr)
/* Check if the expression may be present without effects */
{
    return (Expr->Flags & E_EVAL_MAYBE_UNUSED) == E_EVAL_MAYBE_UNUSED;
}

static inline int ED_IsAddrExpr (const ExprDesc* Expr)
/* Check if the expression is taken address of instead of its value.
*/
{
    return (Expr->Flags & E_ADDRESS_OF) != 0;
}

static inline int ED_IsIndExpr (const ExprDesc* Expr)
/* Check if the expression is a reference to its value */
{
    return (Expr->Flags & E_ADDRESS_OF) == 0 &&
           !ED_IsLocNone (Expr) && !ED_IsLocPrimary (Expr);
}

static inline int ED_IsLVal (const ExprDesc* Expr)
/* Return true if the expression is a reference */
{
    return ((Expr)->Flags & E_MASK_RTYPE) == E_RTYPE_LVAL;
}

static inline int ED_IsRVal (const ExprDesc* Expr)
/* Return true if the expression is an rvalue */
{
    return ((Expr)->Flags & E_MASK_RTYPE) == E_RTYPE_RVAL;
}

static inline int ED_IsModifiable (const ExprDesc* Expr)
/* Return true if the expression is an lvalue that may be stored to or have
** its address taken: oocc (N4), not one marked E_NOT_LVAL
*/
{
    return ED_IsLVal (Expr) && (Expr->Flags & E_NOT_LVAL) == 0;
}

static inline int ED_IsAbs (const ExprDesc* Expr)
/* Return true if the expression denotes a numeric value or address. */
{
    return (Expr->Flags & (E_MASK_LOC)) == (E_LOC_NONE) ||
           (Expr->Flags & (E_MASK_LOC|E_ADDRESS_OF)) == (E_LOC_ABS|E_ADDRESS_OF);
}

static inline int ED_IsConstAbs (const ExprDesc* Expr)
/* Return true if the expression denotes a constant absolute value. This can be
** a numeric constant, cast to any type.
*/
{
    return ED_IsRVal (Expr) && ED_IsAbs (Expr);
}

int ED_IsConstAbsInt (const ExprDesc* Expr);
/* Return true if the expression is a constant (numeric) integer. */

int ED_IsConstBool (const ExprDesc* Expr);
/* Return true if the expression can be constantly evaluated as a boolean. */

int ED_IsConstTrue (const ExprDesc* Expr);
/* Return true if the constant expression can be evaluated as boolean true at
** compile time.
*/

int ED_IsConstFalse (const ExprDesc* Expr);
/* Return true if the constant expression can be evaluated as boolean false at
** compile time.
*/

int ED_IsConst (const ExprDesc* Expr);
/* Return true if the expression denotes a constant of some sort. This can be a
** numeric constant, the address of a global variable (maybe with offset) or
** similar.
*/

int ED_IsQuasiConst (const ExprDesc* Expr);
/* Return true if the expression denotes a quasi-constant of some sort. This
** can be a numeric constant, a constant address or a stack variable address.
*/

int ED_IsConstAddr (const ExprDesc* Expr);
/* Return true if the expression denotes a constant address of some sort. This
** can be the address of a global variable (maybe with offset) or similar.
*/

int ED_IsQuasiConstAddr (const ExprDesc* Expr);
/* Return true if the expression denotes a quasi-constant address of some sort.
** This can be a constant address or a stack variable address.
*/

int ED_IsNullPtr (const ExprDesc* Expr);
/* Return true if the given expression is a null pointer.
** Note: A null pointer constant converted to a pointer type is a null pointer.
*/

int ED_IsNullPtrConstant (const ExprDesc* Expr);
/* Return true if the given expression is a null pointer constant.
** Note: An integer constant expression with value 0, or such an
** expression cast to void* is a null pointer constant. However, a
** null pointer constant converted to a pointer type is just a null
** pointer, not necessarily a constant in ISO C.
*/

int ED_IsEntityAddr (const ExprDesc* Expr);
/* Return true if the expression denotes the address of an object or function.
*/

int ED_IsBool (const ExprDesc* Expr);
/* Return true if the expression can be treated as a boolean, that is, it can
** be an operand to a compare operation with 0/NULL.
*/



/*****************************************************************************/
/*                               Manipulation                                */
/*****************************************************************************/



ExprDesc* ED_MakeConstAbs (ExprDesc* Expr, IValT Value, const Type* Type);
/* Replace Expr with an absolute const with the given value and type */

ExprDesc* ED_MakeConstAbsInt (ExprDesc* Expr, IValT Value);
/* Replace Expr with an constant integer with the given value */

ExprDesc* ED_MakeConstBool (ExprDesc* Expr, IValT Value);
/* Replace Expr with a constant boolean expression with the given value */

ExprDesc* ED_FinalizeRValLoad (ExprDesc* Expr);
/* Finalize the result of LoadExpr to be an rvalue in the primary register */

static inline void ED_MarkExprAsLVal (ExprDesc* Expr)
/* Mark the expression as an lvalue.
** HINT: Consider using ED_IndExpr instead of this, unless you know what
**       consequence there will be, as there are both a big part in the code
**       assuming rvalue = const and a big part assuming rvalue = address.
*/
{
    Expr->Flags |= E_RTYPE_LVAL;
}

static inline void ED_MarkExprAsRVal (ExprDesc* Expr)
/* Mark the expression as an rvalue.
** HINT: Consider using ED_AddrExpr instead of this, unless you know what
**       consequence there will be, as there are both a big part in the code
**       assuming rvalue = const and a big part assuming rvalue = address.
*/
{
    Expr->Flags &= ~E_RTYPE_LVAL;
}

void ED_AddrExpr (ExprDesc* Expr);
/* Take address of Expr */

void ED_IndExpr (ExprDesc* Expr);
/* Dereference Expr */

static inline int ED_IsZeroOne (const ExprDesc* Expr)
/* oocc#176: return true if the value in the primary is known to be 0 or 1 */
{
    return (Expr->Flags & (E_ZERO_ONE | E_MASK_LOC)) == (E_ZERO_ONE | E_LOC_PRIMARY);
}

static inline void ED_MarkZeroOne (ExprDesc* Expr)
/* oocc#176: mark the value in the primary as 0 or 1 */
{
    Expr->Flags |= E_ZERO_ONE;
}

static inline void ED_RequireTest (ExprDesc* Expr)
/* Mark the expression for a test. */
{
    Expr->Flags |= E_NEED_TEST;
}

static inline void ED_RequireNoTest (ExprDesc* Expr)
/* Mark the expression not for a test. */
{
    Expr->Flags &= ~E_NEED_TEST;
}

static inline void ED_TestDone (ExprDesc* Expr)
/* Mark the expression as tested and condition codes set. */
{
    Expr->Flags |= E_CC_SET;
}

static inline void ED_MarkAsUntested (ExprDesc* Expr)
/* Mark the expression as not tested (condition codes not set). */
{
    Expr->Flags &= ~E_CC_SET;
}

void ED_MarkForUneval (ExprDesc* Expr);
/* Mark the expression as not to be evaluated */

static inline void ED_PropagateFrom (ExprDesc* Expr, const ExprDesc* SubExpr)
/* Propagate viral flags from subexpression */
{
    Expr->Flags |= SubExpr->Flags & E_MASK_VIRAL;
}

const Type* ReplaceType (ExprDesc* Expr, const Type* NewType);
/* Replace the type of Expr by a copy of Newtype and return the old type string */



/*****************************************************************************/
/*                               Other Helpers                               */
/*****************************************************************************/



void PrintExprDesc (FILE* F, ExprDesc* Expr);
/* Print an ExprDesc */

void ED_SetCodeRange (ExprDesc* Expr, const CodeMark* Start, const CodeMark* End);
/* Set the code range for this expression */

int ED_CodeRangeIsEmpty (const ExprDesc* Expr);
/* Return true if no code was output for this expression */



/* End of exprdesc.h */

#endif
