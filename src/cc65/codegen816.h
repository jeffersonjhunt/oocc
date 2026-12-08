/*****************************************************************************/
/*                                                                           */
/*                               codegen816.h                                */
/*                                                                           */
/*          oocc: the native 65816 code generator (spec/abi-65816.md)        */
/*                                                                           */
/*****************************************************************************/



/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
**
** Each g_* function in codegen.c calls the n816_* one of the same name when
** Native816 is set.
** What isn't built yet stops the compile with an error, through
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

/* C1(b) */
void n816_sub (unsigned Flags, unsigned long Val);
void n816_and (unsigned Flags, unsigned long Val);
void n816_or (unsigned Flags, unsigned long Val);
void n816_xor (unsigned Flags, unsigned long Val);
void n816_asl (unsigned Flags, unsigned long Val);
void n816_asr (unsigned Flags, unsigned long Val);
void n816_mul (unsigned Flags, unsigned long Val);
void n816_div (unsigned Flags, unsigned long Val);
void n816_mod (unsigned Flags, unsigned long Val);
void n816_neg (unsigned Flags);
void n816_com (unsigned Flags);
void n816_bneg (unsigned Flags);
void n816_eq (unsigned Flags, unsigned long Val);
void n816_ne (unsigned Flags, unsigned long Val);
void n816_lt (unsigned Flags, unsigned long Val);
void n816_le (unsigned Flags, unsigned long Val);
void n816_gt (unsigned Flags, unsigned long Val);
void n816_ge (unsigned Flags, unsigned long Val);
void n816_cmp (unsigned Flags, unsigned long Val);
void n816_test (unsigned Flags);
void n816_truejump (unsigned Label);
void n816_falsejump (unsigned Label);
void n816_branch (unsigned Label);
void n816_inc (unsigned Flags, unsigned long Val);
void n816_dec (unsigned Flags, unsigned long Val);
void n816_regint (unsigned From);
void n816_tosint (unsigned Flags);
void n816_save (unsigned Flags);
void n816_restore (unsigned Flags);
void n816_swap (unsigned Flags);
void n816_getstatic (unsigned Flags, uintptr_t Label, long Offs);
void n816_putstatic (unsigned Flags, uintptr_t Label, long Offs);
void n816_getind (unsigned Flags, unsigned Offs);
void n816_putind (unsigned Flags, unsigned Offs);
void n816_leasp (unsigned Flags, int Offs);
void n816_addaddr_local (unsigned Flags, int Offs);
void n816_addaddr_static (unsigned Flags, uintptr_t Label, long Offs);
void n816_addlocal (unsigned Flags, int Offs);
void n816_addstatic (unsigned Flags, uintptr_t Label, long Offs);
void n816_addeqlocal (unsigned Flags, int Offs, unsigned long Val, int Sub);
void n816_addeqstatic (unsigned Flags, uintptr_t Label, long Offs,
                       unsigned long Val, int Sub);
void n816_addeqind (unsigned Flags, unsigned Offs, unsigned long Val, int Sub);
void n816_initauto (unsigned Label, unsigned Size);
void n816_initstatic (unsigned InitLabel, unsigned VarLabel, unsigned Size);
void n816_lateadjustSP (unsigned Label);
void n816_copy (unsigned Size);

/* C1(c) */
void n816_reglong (unsigned From);
void n816_toslong (unsigned Flags);

/* C1(d) */
void n816_callind (unsigned PullSlot, unsigned ArgSize);
/* C1(e) */
unsigned n816_argframe_begin (void);
void n816_argframe_put (unsigned Flags, unsigned At);
void n816_argframe_end (unsigned Size);
/* H2 */
void n816_tmpaddr (unsigned Flags);
const char* n816_tmpname (void);

void n816_switch (struct Collection* Nodes, unsigned DefaultLabel, unsigned Depth);



/* End of codegen816.h */

#endif
