/*****************************************************************************/
/*                                                                           */
/*                                initdata.h                                 */
/*                                                                           */
/*                    Parse and generate initializer data                    */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 1998-2009, Ullrich von Bassewitz                                      */
/*                Roemerstrasse 52                                           */
/*                D-70794 Filderstadt                                        */
/* EMail:         uz@cc65.org                                                */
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



#ifndef INITDATA_H
#define INITDATA_H



/* cc65 */
#include "datatype.h"
#include "exprdesc.h"
#include "scanner.h"



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



unsigned ParseAutoInit (Type* T, int Offs);
/* oocc 1.5: ParseInit for an automatic aggregate at stack offset Offs, whose
** elements need not be constant
*/

unsigned ParseInit (Type* T);
/* Parse initialization of variables. Return the number of initialized data
** bytes.
*/

int DesignatorAhead (const Token* T);
/* oocc#122: true if an initializer's element beginning with T begins with a
** designator ('[' or '.' in C): the one place that decides it, where
** Objective-C's message expressions join (2.0's step E)
*/

void ParseCompoundLiteral (const Type* Spec, ExprDesc* Expr);
/* oocc#122: a compound literal of type Spec, the current token its '{': Expr
** is made the object, an lvalue
*/



/* End of initdata.h */

#endif
