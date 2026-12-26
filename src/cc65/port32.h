/*****************************************************************************/
/*                                                                           */
/*                                 port32.h                                  */
/*                                                                           */
/*      oocc: warnings for code ported from 32-bit machines (oocc#120)       */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



#ifndef PORT32_H
#define PORT32_H



/* cc65 */
#include "datatype.h"
#include "exprdesc.h"
#include "scanner.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* What an expression's last operation leaves in ExprDesc.Port32. A mark
** describes the value as it is, so it is cleared by every operation that
** makes a new one, and is read only where the value is converted to a 32-bit
** type.
*/
#define P32_ARITH       0x01U   /* * << + - done in 16 bits (or 32, oocc#211), an operand not constant */
#define P32_NARROWED    0x02U   /* a cast of a 32-bit (or 64-bit) value to a 16-bit int, or arithmetic on one */
#define P32_RANGE       0x04U   /* Port32Width is the bits the value needs */
#define P32_NONNEG      0x08U   /* and the value is never negative */
#define P32_FROM64      0x10U   /* with P32_NARROWED: the value cast was 64 bits (oocc#211) */



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



unsigned P32Get (const ExprDesc* Expr);
/* The expression's marks, with its operator, for the functions below */

void P32Widen (const Type* T, unsigned Mark, const Type* NewType);
/* A value of type T with the marks Mark is converted to NewType: warn
** (port32) if NewType is 32 bits and T 16 or fewer and the value is marked
*/

void P32Pair (const Type* LT, unsigned LMark, const Type* RT, unsigned RMark);
/* The operands of a binary operator are converted to their common type: warn
** as P32Widen for each
*/

void P32Result (ExprDesc* Expr, token_t Tok, const Type* LT, unsigned LMark, const ExprDesc* Right);
/* Set the marks of Expr, the result of the binary operator Tok on a left
** operand of type LT with the marks LMark, and Right
*/

void P32Implicit (const ExprDesc* Expr, const Type* NewType);
/* An implicit conversion of Expr to NewType (an assignment, an argument, a
** return value, an initialiser): warn (port32) if a 32-bit integer is made a
** narrower int, unsigned or enum and bits may be lost, or if a marked value
** is widened
*/

void P32Converted (ExprDesc* Expr, unsigned OldMark);
/* Expr has just been converted, implicitly, from a value with the marks
** OldMark: it is a new value, whose bits are no more than its old ones
*/

void P32Cast (ExprDesc* Expr, const Type* OldType, unsigned OldMark, int WasConst, IValT OldVal);
/* Expr has just been cast from OldType (its marks OldMark, its value OldVal if
** WasConst): mark it if a 32-bit value was made a 16-bit int, else clear its
** marks
*/

void P32Choose (ExprDesc* Expr, unsigned Mark2, unsigned Mark3);
/* oocc#175: Expr is a ?: whose arms, as parsed, had the marks Mark2 and
** Mark3: it needs the bits the wider needs (its arms were checked where they
** were converted)
*/

void P32OpAssign (const ExprDesc* Expr, const ExprDesc* Expr2, const char* Op);
/* A compound assignment Expr Op Expr2: warn (port32) if a 32-bit value goes
** into a narrower integer, or if Expr2, marked, is widened for a 32-bit Expr
*/



/* End of port32.h */

#endif
