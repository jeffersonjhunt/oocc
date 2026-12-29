/*****************************************************************************/
/*                                                                           */
/*                                objcclass.h                                */
/*                                                                           */
/*    oocc: Objective-C classes from source, and their records (#186)        */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



#ifndef OBJCCLASS_H
#define OBJCCLASS_H



/* cc65 */
#include "datatype.h"
#include "exprdesc.h"



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



struct SymEntry;

void ObjCBegin (void);
/* oocc#249: before an Objective-C file is read, the compiler's typedef
** instancetype, which only a method's result may name
*/

int ObjCIsInstancetype (const struct SymEntry* Sym);
/* oocc#249: true if Sym is the typedef instancetype, the compiler's */

void ObjCInstancetypeRefused (Type* T);
/* oocc#249: instancetype named where a type is parsed (not a method's
** result): refused, and T made id
*/

void ObjCDeclaration (void);
/* At file scope, CurTok is @interface, @implementation, @class or (oocc#187)
** @protocol: parse it
*/

int ObjCIvarAhead (const char* Name);
/* True if Name, in an instance method's body, is an instance variable of the
** method's class and no local or parameter of that name hides it
*/

int ObjCPtrConvertible (const Type* To, const Type* From);
/* True if, in Objective-C, a pointer of type From converts to To without a
** cast: id and Class to and from any object pointer, and a class's to its
** superclass's
*/

const Type* ObjCCondType (const Type* A, const Type* B);
/* R253-1: the type of a ?: whose two operands are A and B, if both are
** object pointers and of different types, by Objective-C's rule: id if
** either is id or Class; of a class and its subclass, the superclass's; of
** two unrelated classes, id, with a warning. 0 if C's rule applies
*/

int ObjCPtrQualDropOk (const Type* To, const Type* From);
/* True if, in Objective-C, the pointer From converts to To without a cast
** though it drops a qualifier: a Class (whose class is const) to an object
** pointer; a class pointer that drops const is warned of, as C's are
*/

int ObjCMessageAhead (void);
/* oocc#117: true if CurTok, a '[' at the start of an initializer's element,
** begins a message expression rather than a designator, by the token after it
*/

void ObjCMessage (ExprDesc* E);
/* oocc#117: CurTok is a message's '[': the send, its result in E */

void ObjCSelector (ExprDesc* E);
/* oocc#117: CurTok is @selector: the selector, a constant of type SEL */

void ObjCProtocolExpr (ExprDesc* E);
/* oocc#187: CurTok is @protocol and NextTok '(': the address of this file's
** copy of the protocol's record
*/

void ObjCStringExpr (ExprDesc* E);
/* oocc#189: CurTok is '@' and NextTok a string: @"...", the address of this
** file's NSConstantString record of its bytes, of type "NSString *"
*/

struct DeclSpec;
void ObjCProtoQual (struct DeclSpec* Spec);
/* oocc#187: CurTok is '<' after the type specifier id or a class's name: its
** protocols, "<P, ...>"
*/

void ObjCFinish (void);
/* At the end of the file, the records of the classes and categories it
** implements, and of the protocols it uses
*/



/* End of objcclass.h */

#endif
