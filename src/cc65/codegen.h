/*****************************************************************************/
/*                                                                           */
/*                                 codegen.h                                 */
/*                                                                           */
/*                            6502 code generator                            */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 1998-2013, Ullrich von Bassewitz                                      */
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



#ifndef CODEGEN_H
#define CODEGEN_H


#include <inttypes.h>
#include <stdint.h>

/* common */
#include "coll.h"

/* cc65 */
#include "datatype.h"
#include "funcdesc.h"
#include "global.h"
#include "segments.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* Code generator flags.
** Note: The type flags are designed so that a smaller type may override a
** larger one by or'ing it into the existing one.
** Note^2: The actual type including the sign flag is in the lower bits, so
** we can mask the information and use them as a table index.
*/
#define CF_NONE         0x0000  /* No special flags */

/* Values for the actual type */
#define CF_CHAR         0x0007  /* Operation on characters */
#define CF_INT          0x0003  /* Operation on ints */
#define CF_SHORT        CF_INT  /* Alias */
/* oocc: a data pointer's type: an int, or natively in the large data model a
** long (spec/abi-65816.md 9.2). Not a constant: no case label may use it.
*/
#define CF_PTR          (DataModelLarge? CF_LONG : CF_INT)
#define CF_LONG         0x0001  /* Operation on longs */
#define CF_FLOAT        0x0010  /* Operation on a float */

/* Signedness */
#define CF_UNSIGNED     0x0008  /* Value is unsigned */

/* Masks for retrieving type information */
#define CF_TYPEMASK     0x0017  /* Type information */
#define CF_STYPEMASK    0x001F  /* Includes signedness */

#define CF_CONST        0x0040  /* Constant value available */
#define CF_TEST         0x0080  /* Test value */
#define CF_FIXARGC      0x0100  /* Function has fixed arg count */
#define CF_FORCECHAR    0x0200  /* Handle chars as chars, not ints */
#define CF_NOKEEP       0x0400  /* Value may get destroyed when storing */
/* oocc C4(e): natively in the large data model, the address in the primary
** (an indirect access's, or an address added to by n816_addaddr_static) is in
** the data bank, so reached by its low 16 bits through DBR
** (spec/abi-65816.md 9.3, 9.4): exprdesc.h's E_DATA_BANK
*/
#define CF_DATABANK     0x10000
/* oocc C4(e): natively in the large data model, a data pointer's arithmetic
** with an integer (p + i, p - i, p++, p += n) on its low word only: the bank
** (X, or the variable's high word) is kept, and the integer, scaled, is 16
** bits (spec/abi-65816.md 9.5's low-16-bit form: the same result for every
** case C defines, as an object never crosses a bank and no object includes a
** bank's last byte, 9.3)
*/
#define CF_PTRLOW       0x20000
/* oocc, the upstream fixes (review F1): natively, an object's address with
** an offset outside the object (exprdesc.h's E_OBJ_BANK): loaded as 24 bits
** (n816_getimmed) its bank is the object's, ^sym, not ^(sym+offs); as an
** immediate word (n816_getimmed, n816_addaddr_static) it is .loword's
*/
#define CF_OBJBANK      0x40000
/* oocc (J1, plans/rvalue-addr.md): natively, the address of a stack object
** (n816_leasp, n816_addaddr_local) is an argument's or a local's, as its
** symbol says. The function's frame of temporaries is between the two, and
** cc65's offset alone can't tell them apart: the end of the first local
** declared is offset 0, as the first argument is. With neither, offset 0 and
** up is taken for an argument's.
*/
#define CF_STACKARG     0x80000
#define CF_STACKLOCAL   0x100000

/* Type of address */
#define CF_ADDRMASK     0xF000  /* Bit mask of address type */
#define CF_IMM          0x0000  /* Value is pure rvalue and has no storage */
#define CF_ABSOLUTE     0x1000  /* Numeric absolute address */
#define CF_EXTERNAL     0x2000  /* External */
#define CF_LITERAL      0x7000  /* Literal */
#define CF_PRIMARY      0x8000  /* Value is in primary register */
#define CF_EXPR         0x9000  /* Value is addressed by primary register */
#define CF_STATIC       0xA000  /* Local static */
#define CF_CODE         0xB000  /* C code label location */
#define CF_STACK        0xC000  /* Function-local auto on stack */



/* Forward */
struct StrBuf;



/*****************************************************************************/
/*                         Files, pre- and postamble                         */
/*****************************************************************************/



void g_preamble (void);
/* Generate the assembler code preamble */

void g_fileinfo (const char* Name, unsigned long Size, unsigned long MTime);
/* If debug info is enabled, place a file info into the source */



/*****************************************************************************/
/*                              Segment support                              */
/*****************************************************************************/



void g_userodata (void);
/* Switch to the read only data segment */

void g_usedata (void);
/* Switch to the data segment */

void g_usebss (void);
/* Switch to the bss segment */

void g_segname (segment_t Seg);
/* Emit the name of a segment if necessary */



/*****************************************************************************/
/*                      Functions handling local labels                      */
/*****************************************************************************/



void g_defcodelabel (unsigned label);
/* Define a local code label */

void g_defdatalabel (unsigned label);
/* Define a local data label */



/*****************************************************************************/
/*                     Functions handling global labels                      */
/*****************************************************************************/



void g_defgloblabel (const char* Name);
/* Define a global label with the given name */

void g_defliterallabel (unsigned label);
/* Define a literal data label */

void g_aliasliterallabel (unsigned label, unsigned baselabel, long offs);
/* Define label as an alias for baselabel+offs */

void g_defexport (const char* Name, int ZP);
/* Export the given label */

void g_defimport (const char* Name, int ZP);
/* Import the given label */

void g_importstartup (void);
/* Forced import of the startup segment */

void g_importmainargs (void);
/* Forced import of a special symbol that handles arguments to main */

void g_mainnoargs (void);
/* oocc: natively, main() without parameters exported as __oocc_main too */



/*****************************************************************************/
/*                                   stack                                   */
/*****************************************************************************/



int pop (unsigned flags);
/* Pop an argument of the given size */

int push (unsigned flags);
/* Push an argument of the given size */

unsigned sizeofarg (unsigned flags);
/* Return the size of a function argument type that is encoded in flags */



/*****************************************************************************/
/*                    type conversion and similiar stuff                     */
/*****************************************************************************/



void g_toslong (unsigned flags);
/* Make sure, the value on TOS is a long. Convert if necessary */

void g_tosint (unsigned flags);
/* Make sure, the value on TOS is an int. Convert if necessary */

void g_regint (unsigned from);
/* Convert the value in the primary register to an int (whose representation
** is irrelevent of signedness).
*/

void g_reglong (unsigned from);
/* Convert the value in the primary register to a long (whose representation
** is irrelevent of signedness).
*/

unsigned g_typeadjust (unsigned lhs, unsigned rhs);
/* Adjust the integer operands before doing a binary operation. lhs is a flags
** value, that corresponds to the value on TOS, rhs corresponds to the value
**  in (e)ax. The return value is the flags value for the resulting type.
*/

unsigned g_typecast (unsigned to, unsigned from);
/* Cast the value in the primary register to the specified operand size and
** signedness. Return the result flags.
*/

void g_scale (unsigned flags, long val);
/* Scale the value in the primary register by the given value. If val is positive,
** scale up, is val is negative, scale down. This function is used to scale
** the operands or results of pointer arithmetic by the size of the type, the
** pointer points to.
*/



/*****************************************************************************/
/*                          Function entry and exit                          */
/*****************************************************************************/



void g_enter (unsigned flags, unsigned argsize);
/* Function prologue */

void g_leave (void);
/* Function epilogue */



/*****************************************************************************/
/*                           Fetching memory cells                           */
/*****************************************************************************/



void g_getimmed (unsigned Flags, uintptr_t Val, long Offs);
/* Load a constant into the primary register */

void g_getstatic (unsigned Flags, uintptr_t Label, long Offs);
/* Fetch an static memory cell into the primary register */

void g_getlocal (unsigned Flags, int Offs);
/* Fetch specified local object (local var). */

void g_getind (unsigned Flags, unsigned Offs);
/* Fetch the specified object type indirect through the primary register
** into the primary register
*/

void g_leasp (unsigned Flags, int Offs);
/* Fetch the address of the specified symbol into the primary register */



/*****************************************************************************/
/*                             Store into memory                             */
/*****************************************************************************/



void g_putstatic (unsigned flags, uintptr_t label, long offs);
/* Store the primary register into the specified static memory cell */

void g_putlocal (unsigned Flags, int Offs, long Val);
/* Put data into local object. */

void g_putind (unsigned flags, unsigned offs);
/* Store the specified object type in the primary register at the address
** on the top of the stack
*/



/*****************************************************************************/
/*              Adds and subs of variables fix a fixed address               */
/*****************************************************************************/



void g_addlocal (unsigned flags, int offs);
/* Add a local variable to ax */

void g_addstatic (unsigned flags, uintptr_t label, long offs);
/* Add a static variable to ax */



/*****************************************************************************/
/*                           Special op= functions                           */
/*****************************************************************************/



void g_addeqstatic (unsigned flags, uintptr_t label, long offs,
                    unsigned long val);
/* Emit += for a static variable */

void g_addeqlocal (unsigned flags, int offs, unsigned long val);
/* Emit += for a local variable */

void g_addeqind (unsigned flags, unsigned offs, unsigned long val);
/* Emit += for the location with address in ax */

void g_subeqstatic (unsigned flags, uintptr_t label, long offs,
                    unsigned long val);
/* Emit -= for a static variable */

void g_subeqlocal (unsigned flags, int offs, unsigned long val);
/* Emit -= for a local variable */

void g_subeqind (unsigned flags, unsigned offs, unsigned long val);
/* Emit -= for the location with address in ax */



/*****************************************************************************/
/*                 Add a variable address to the value in ax                 */
/*****************************************************************************/



void g_addaddr_local (unsigned flags, int offs);
/* Add the address of a local variable to ax */

void g_addaddr_static (unsigned flags, uintptr_t label, long offs);
/* Add the address of a static variable to ax */



/*****************************************************************************/
/*                                                                           */
/*****************************************************************************/



void g_save (unsigned flags);
/* Copy primary register to hold register. */

void g_restore (unsigned flags);
/* Copy hold register to primary. */

void g_test (unsigned flags);
/* Test the value in the primary and set the condition codes */

void g_push (unsigned flags, unsigned long val);
/* Push the primary register or a constant value onto the stack */

void g_swap (unsigned flags);
/* Swap the primary register and the top of the stack. flags give the type
** of *both* values (must have same size).
*/

void g_call (unsigned Flags, const char* Label, unsigned ArgSize);
/* Call the specified subroutine name */

void g_jump (unsigned Label);
/* Jump to specified internal label number */

void g_truejump (unsigned flags, unsigned label);
/* Jump to label if zero flag clear */

void g_falsejump (unsigned flags, unsigned label);
/* Jump to label if zero flag set */

void g_branch (unsigned Label);
/* Branch unconditionally to Label if the CPU has the BRA instruction.
** Otherwise, jump to Label.
** Use this function, instead of g_jump(), only where it is certain that
** the label cannot be farther away from the branch than -128/+127 bytes.
*/

void g_lateadjustSP (unsigned label);
/* Adjust stack based on non-immediate data */

void g_drop (unsigned Space);
/* Drop space allocated on the stack */

void g_space (int space);
/* Create or drop space on the stack */

void g_cstackcheck (void);
/* Check for a C stack overflow */

void g_stackcheck (void);
/* Check for a stack overflow */

void g_add (unsigned flags, unsigned long val);
void g_sub (unsigned flags, unsigned long val);
void g_rsub (unsigned flags, unsigned long val);
void g_mul (unsigned flags, unsigned long val);
void g_div (unsigned flags, unsigned long val);
void g_mod (unsigned flags, unsigned long val);
void g_or (unsigned flags, unsigned long val);
void g_xor (unsigned flags, unsigned long val);
void g_and (unsigned flags, unsigned long val);
void g_asr (unsigned flags, unsigned long val);
void g_asl (unsigned flags, unsigned long val);
void g_neg (unsigned flags);
void g_bneg (unsigned flags);
void g_com (unsigned flags);
void g_inc (unsigned flags, unsigned long n);
void g_dec (unsigned flags, unsigned long n);
void g_eq (unsigned flags, unsigned long val);
void g_ne (unsigned flags, unsigned long val);
void g_lt (unsigned flags, unsigned long val);
void g_le (unsigned flags, unsigned long val);
void g_gt (unsigned flags, unsigned long val);
void g_ge (unsigned flags, unsigned long val);

void g_res (unsigned n);
/* Reserve static storage, n bytes */

void g_defdata (unsigned flags, uintptr_t val, long offs);
/* Define data with the size given in flags */

void g_defbytes (const void* bytes, unsigned count);
/* Output a row of bytes as a constant */

void g_zerobytes (unsigned Count);
/* Output Count bytes of data initialized with zero */

void g_initauto (unsigned Label, unsigned Size);
/* Initialize a local variable at stack offset zero from static data */

void g_initstatic (unsigned InitLabel, unsigned VarLabel, unsigned Size);
/* Initialize a static local variable from static initialization data */



/*****************************************************************************/
/*                                Bit-fields                                 */
/*****************************************************************************/

void g_testbitfield (unsigned Flags, unsigned BitOffs, unsigned BitWidth);
/* Test bit-field in primary. */

void g_extractbitfield (unsigned Flags, unsigned FullWidthFlags, int IsSigned,
                        unsigned BitOffs, unsigned BitWidth);
/* Extract bits from bit-field in primary. */

/*****************************************************************************/
/*                             Switch statement                              */
/*****************************************************************************/



void g_switch (Collection* Nodes, unsigned DefaultLabel, unsigned Depth);
/* Generate code for a switch statement */



/*****************************************************************************/
/*                       User supplied assembler code                        */
/*****************************************************************************/



void g_asmcode (struct StrBuf* B);
/* Output one line of assembler code. */



/*****************************************************************************/
/*                   oocc: the native 65816 code generator                   */
/*****************************************************************************/



/* oocc (codegen816.c; spec/abi-65816.md): each g_* function above that
** generates code calls the n816_* one of the same name. What isn't built yet
** stops the compile with an error, through n816_todo.
*/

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



/* End of codegen.h */

#endif
