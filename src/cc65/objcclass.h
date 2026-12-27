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



void ObjCDeclaration (void);
/* At file scope, CurTok is @interface, @implementation or @class: parse it */

int ObjCIvarAhead (const char* Name);
/* True if Name, in an instance method's body, is an instance variable of the
** method's class and no local or parameter of that name hides it
*/

int ObjCPtrConvertible (const Type* To, const Type* From);
/* True if, in Objective-C, a pointer of type From converts to To without a
** cast: id and Class to and from any object pointer, and a class's to its
** superclass's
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

void ObjCFinish (void);
/* At the end of the file, the records of the classes it implements */



/* End of objcclass.h */

#endif
