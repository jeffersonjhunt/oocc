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

void ObjCFinish (void);
/* At the end of the file, the records of the classes it implements */



/* End of objcclass.h */

#endif
