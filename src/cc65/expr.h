/*
** expr.h
**
** Ullrich von Bassewitz, 21.06.1998
** Altered for oocc by Jefferson J Hunt @ OOE, 2026.
*/



#ifndef EXPR_H
#define EXPR_H



/* cc65 */
#include "codegen.h"
#include "datatype.h"
#include "exprdesc.h"



/*****************************************************************************/
/*                                   data                                    */
/*****************************************************************************/



/* Generator attributes */
#define GEN_NOPUSH      0x01        /* Don't push lhs */
#define GEN_COMM        0x02        /* Operator is commutative */
#define GEN_NOFUNC      0x04        /* Not allowed for function pointers */

/* Map a generator function and its attributes to a token */
typedef struct GenDesc {
    long        Tok;                /* Token to map to */
    unsigned    Flags;              /* Flags for generator function */
    void        (*Func) (CGFlags, UIValT);  /* Generator func */
} GenDesc;



/*****************************************************************************/
/*                                   code                                    */
/*****************************************************************************/



CGFlags CG_AddrModeFlags (const ExprDesc* Expr);
/* Return the addressing mode flags for the given expression */

CGFlags CG_FarRoFlag (const ExprDesc* Expr);
/* oocc#265: CF_FARRO if, with --far-rodata, Expr is a global, static or
** literal by name that may be read-only data; else 0
*/

CGFlags CG_StackFlags (const ExprDesc* Expr);
/* oocc (J1): CF_STACKARG or CF_STACKLOCAL for a stack object's address */

CGFlags CG_TypeOf (const Type* T);
/* Get the code generator base type of the object */

CGFlags CG_FarFlag (const Type* T);
/* oocc 1.5: CF_FAR if an object of type T is __far, in MEDIUM, so reached by
** its far address (spec/abi-65816.md 9.10); else 0
*/

CGFlags CG_PtrType (const Type* T);
/* oocc 1.5: the codegen type of the pointer T (or of an array's address):
** CF_PTR, or CF_LONG | CF_FAR for a far one in MEDIUM
*/

CGFlags CG_AddrType (const Type* T);
/* oocc 1.5: the codegen type of the address of an object of type T: CF_PTR,
** or CF_LONG for a __far one in MEDIUM
*/

CGFlags FarCopyPrep (CGFlags DstFar, CGFlags SrcFar);
/* oocc 1.5: before g_copy, the source's address in the primary and the
** destination's on the stack: if either is far (CF_FAR, a __far object in
** MEDIUM), both are made far. Return CF_FAR if they were, else 0: the flag
** for g_copy, and the source's address is then pushed as a long.
*/

int LongPtr (const Type* T);
/* oocc 1.5: true if the pointer T (or an array's address) is 24 bits: every
** data pointer in the large data model, and a far one in MEDIUM
*/

CGFlags CG_CallFlags (const Type* T);
/* Get the code generator flags for calling the function */

void ExprWithCheck (void (*Func) (ExprDesc*), ExprDesc* Expr);
/* Call an expression function with checks. */

void MarkedExprWithCheck (void (*Func) (ExprDesc*), ExprDesc* Expr);
/* Call an expression function with checks and record start and end of the
** generated code.
*/

void LimitExprValue (ExprDesc* Expr, int WarnOverflow);
/* Limit the constant value of the expression to the range of its type */

void LoadStructAddr (ExprDesc* Expr);
/* oocc 1.5: the address of the struct or union Expr into the primary */

void PushAddr (const ExprDesc* Expr);
/* If the expression contains an address that was somehow evaluated,
** push this address on the stack. This is a helper function for all
** sorts of implicit or explicit assignment functions where the lvalue
** must be saved if it's not constant, before evaluating the rhs.
*/

void InitDeferredOps (void);
/* Init the collection for storing deferred ops */

void DoneDeferredOps (void);
/* Deinit the collection for storing deferred ops */

int GetDeferredOpCount (void);
/* Return how many deferred operations are still waiting in the queque */

void CheckDeferredOpAllDone (void);
/* Check if all deferred operations are done at sequence points.
** Die off if check fails.
*/

void DoDeferred (unsigned Flags, ExprDesc* Expr);
/* Do deferred operations such as post-inc/dec at sequence points */

void PostfixOps (ExprDesc* Expr);
/* oocc#122: the postfix operators after a primary expression, or after a
** compound literal
*/

void Store (ExprDesc* Expr, const Type* StoreType);
/* Store the primary register into the location denoted by lval. If StoreType
** is given, use this type when storing instead of lval->Type. If StoreType
** is NULL, use lval->Type instead.
*/

void Expression0 (ExprDesc* Expr);
/* Evaluate an expression via hie0 and put the result into the primary register.
** The expression is completely evaluated and all side effects complete.
*/

void BoolExpr (void (*Func) (ExprDesc*), ExprDesc* Expr);
/* Will evaluate an expression via the given function. If the result is not
** something that may be evaluated in a boolean context, a diagnostic will be
** printed, and the value is replaced by a constant one to make sure there
** are no internal errors that result from this input error.
*/

ExprDesc NoCodeConstExpr (void (*Func) (ExprDesc*));
/* Get an expression evaluated via the given function. If the result is not a
** constant expression without runtime code generated, a diagnostic will be
** printed, and the value is replaced by a constant one to make sure there are
** no internal errors that result from this input error.
*/

ExprDesc NoCodeConstAbsIntExpr (void (*Func) (ExprDesc*));
/* Get an expression evaluated via the given function. If the result is not a
** constant numeric integer value without runtime code generated, a diagnostic
** will be printed, and the value is replaced by a constant one to make sure
** there are no internal errors that result from this input error.
*/

void hie10 (ExprDesc* lval);
/* Handle ++, --, !, unary - etc. */

void hie8 (ExprDesc* Expr);
/* Process + and - binary operators. */

void hie1 (ExprDesc* lval);
/* Parse first level of expression hierarchy. */

void hie0 (ExprDesc* Expr);
/* Parse comma operator. */



/* End of expr.h */

#endif
