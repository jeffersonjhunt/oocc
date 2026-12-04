/*****************************************************************************/
/*                                                                           */
/*                               codegen816.h                                */
/*                                                                           */
/*          oocc: the native 65816 code generator (spec/abi-65816.md)        */
/*                                                                           */
/*****************************************************************************/



/* oocc, an altered version of cc65 (zlib licence, LICENSE). Each g_* function
** in codegen.c calls the n816_* one of the same name when Native816 is set.
** What C1(a) doesn't build yet stops the compile with an error, through
** n816_todo, rather than emitting 6502 code.
*/



#ifndef CODEGEN816_H
#define CODEGEN816_H



#include <stdint.h>

/* cc65 */
#include "datatype.h"
#include "funcdesc.h"



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



void n816_todo (const char* What);
/* Report that the native back end can't compile What yet (an error) */

unsigned N816_ArgSlot (const Type* T);
/* The bytes an argument of type T takes on the stack: 2 or 4 (section 3) */

int N816_FirstInRegister (const FuncDesc* D);
/* True if D's first argument comes in A (and X) rather than on the stack */

void n816_preamble (void);
void n816_enter (unsigned Flags, unsigned ArgSize);
void n816_leave (void);
void n816_getimmed (unsigned Flags, uintptr_t Val, long Offs);
void n816_getlocal (unsigned Flags, int Offs);
void n816_putlocal (unsigned Flags, int Offs, long Val);
void n816_push (unsigned Flags, unsigned long Val);
void n816_pullfirst (unsigned Slot);
void n816_add (unsigned Flags, unsigned long Val);
void n816_call (unsigned Flags, const char* Label, unsigned ArgSize);
void n816_space (int Space);
void n816_drop (unsigned Space);



/* End of codegen816.h */

#endif
