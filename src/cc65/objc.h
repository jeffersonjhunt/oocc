/*****************************************************************************/
/*                                                                           */
/*                                  objc.h                                   */
/*                                                                           */
/*   oocc: Objective-C's '@' tokens, refused until they are built (#185)     */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



#ifndef OBJC_H
#define OBJC_H



/* cc65 */
#include "exprdesc.h"
#include "scanner.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* Where an '@' token was met: where a declaration, a statement or an
** expression's operand may begin
*/
typedef enum {
    OBJC_DECL,
    OBJC_STMT,
    OBJC_EXPR
} ObjCWhere;



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



token_t ObjCKeyword (const char* Name);
/* The token of '@' and Name: an '@' keyword's, or TOK_AT_NAME */

int ObjCExprAhead (void);
/* True if CurTok, an '@' token, begins an expression's operand: '@' (a
** literal), @selector, @encode or @protocol followed by '('
*/

void ObjCSkipBalanced (void);
/* If CurTok opens a group, '(', '[' or '{', skip it to its end, nested
** groups in it, and the end
*/

void ObjCSkipPast (token_t End);
/* Skip to End, outside any group, and past it */

void ObjCRefuse (ObjCWhere Where, ExprDesc* E);
/* CurTok is an '@' token: the construct it begins is refused, one error on
** its line, and skipped, so that nothing after it is taken as C. In an
** expression (OBJC_EXPR) E is made the constant 0.
*/



/* End of objc.h */

#endif
