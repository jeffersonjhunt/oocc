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
/* oocc: the flags are 32 bits, more than an unsigned holds natively (16):
** every variable, parameter and result that carries them is a CGFlags, and
** each constant a uint32_t, so that ~ of one keeps the high bits (oocc#2)
*/
typedef uint32_t CGFlags;

#define CF_NONE         UINT32_C(0x0000)  /* No special flags */

/* Values for the actual type */
#define CF_CHAR         UINT32_C(0x0007)  /* Operation on characters */
#define CF_INT          UINT32_C(0x0003)  /* Operation on ints */
#define CF_SHORT        CF_INT  /* Alias */
/* oocc: a data pointer's type: an int, or natively in the large data model a
** long (spec/abi-65816.md 9.2). Not a constant: no case label may use it.
*/
#define CF_PTR          (DataModelLarge? CF_LONG : CF_INT)
#define CF_LONG         UINT32_C(0x0001)  /* Operation on longs */
#define CF_LLONG        UINT32_C(0x0005)  /* oocc#123: operation on long longs, in rq */
#define CF_FLOAT        UINT32_C(0x0010)  /* Operation on a float */

/* Signedness */
#define CF_UNSIGNED     UINT32_C(0x0008)  /* Value is unsigned */

/* Masks for retrieving type information */
#define CF_TYPEMASK     UINT32_C(0x0017)  /* Type information */
#define CF_STYPEMASK    UINT32_C(0x001F)  /* Includes signedness */

#define CF_CONST        UINT32_C(0x0040)  /* Constant value available */
#define CF_TEST         UINT32_C(0x0080)  /* Test value */
#define CF_FIXARGC      UINT32_C(0x0100)  /* Function has fixed arg count */
#define CF_FORCECHAR    UINT32_C(0x0200)  /* Handle chars as chars, not ints */
#define CF_NOKEEP       UINT32_C(0x0400)  /* Value may get destroyed when storing */
/* oocc C4(e): natively in the large data model, the address in the primary
** (an indirect access's, or an address added to by g_addaddr_static) is in
** the data bank, so reached by its low 16 bits through DBR
** (spec/abi-65816.md 9.3, 9.4): exprdesc.h's E_DATA_BANK
*/
#define CF_DATABANK     UINT32_C(0x10000)
/* oocc C4(e): natively in the large data model, a data pointer's arithmetic
** with an integer (p + i, p - i, p++, p += n) on its low word only: the bank
** (X, or the variable's high word) is kept, and the integer, scaled, is 16
** bits (spec/abi-65816.md 9.5's low-16-bit form: the same result for every
** case C defines, as an object never crosses a bank and no object includes a
** bank's last byte, 9.3)
*/
#define CF_PTRLOW       UINT32_C(0x20000)
/* oocc, the upstream fixes (review F1): natively, an object's address with
** an offset outside the object (exprdesc.h's E_OBJ_BANK): loaded as 24 bits
** (g_getimmed) its bank is the object's, ^sym, not ^(sym+offs); as an
** immediate word (g_getimmed, g_addaddr_static) it is .loword's
*/
#define CF_OBJBANK      UINT32_C(0x40000)
/* oocc (J1, plans/rvalue-addr.md): natively, the address of a stack object
** (g_leasp, g_addaddr_local) is an argument's or a local's, as its
** symbol says. The function's frame of temporaries is between the two, and
** cc65's offset alone can't tell them apart: the end of the first local
** declared is offset 0, as the first argument is. With neither, offset 0 and
** up is taken for an argument's.
*/
#define CF_STACKARG     UINT32_C(0x80000)
#define CF_STACKLOCAL   UINT32_C(0x100000)
/* oocc 1.5: in MEDIUM, the address of the object accessed (in the primary, on
** the stack, or a numeric one) is far, 24 bits, as every address is in the
** large data model: the object is __far, reached by long addressing
** (spec/abi-65816.md 9.10). Or, with a pointer type, the pointer is a far
** one. Never set in LARGE.
*/
#define CF_FAR          UINT32_C(0x200000)
/* oocc#148: g_getind's object is volatile-qualified: it marks the loads that
** read it (codeent.h's CEF_VOLATILE), through a far pointer or a near one
** (oocc#152), and no optimizer step removes them
*/
#define CF_VOLATILE     UINT32_C(0x400000)
/* oocc#265: with --far-rodata, a global, static or literal by name that may
** be read-only data, which is then outside the data bank: reached by long
** addressing (f:, as a numeric address is in LARGE), never through DBR
** (spec/abi-65816.md 9.3)
*/
#define CF_FARRO        UINT32_C(0x800000)

/* Type of address */
#define CF_ADDRMASK     UINT32_C(0xF000)  /* Bit mask of address type */
#define CF_IMM          UINT32_C(0x0000)  /* Value is pure rvalue and has no storage */
#define CF_ABSOLUTE     UINT32_C(0x1000)  /* Numeric absolute address */
#define CF_EXTERNAL     UINT32_C(0x2000)  /* External */
#define CF_LITERAL      UINT32_C(0x7000)  /* Literal */
#define CF_PRIMARY      UINT32_C(0x8000)  /* Value is in primary register */
#define CF_EXPR         UINT32_C(0x9000)  /* Value is addressed by primary register */
#define CF_STATIC       UINT32_C(0xA000)  /* Local static */
#define CF_CODE         UINT32_C(0xB000)  /* C code label location */
#define CF_STACK        UINT32_C(0xC000)  /* Function-local auto on stack */



/* Forward */
struct StrBuf;



/*****************************************************************************/
/*                         Files, pre- and postamble                         */
/*****************************************************************************/



void g_preamble (void);
/* Generate the assembler code preamble */

void g_forceimport_ll (int Scan);
/* oocc#216: link printf's (Scan 0) or scanf's (Scan 1) long long conversions,
** once a file
*/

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
/* oocc: main() without parameters exported as __oocc_main too */

void g_constructor (const char* Label);
/* oocc#116: mark the function at the label for the link's constructor table */
/* oocc: natively, main() without parameters exported as __oocc_main too */



/*****************************************************************************/
/*                                   stack                                   */
/*****************************************************************************/



int pop (CGFlags flags);
/* Pop an argument of the given size */

int push (CGFlags flags);
/* Push an argument of the given size */

unsigned sizeofarg (CGFlags flags);
/* Return the size of a function argument type that is encoded in flags */



/*****************************************************************************/
/*                    type conversion and similiar stuff                     */
/*****************************************************************************/



void g_toslong (CGFlags flags);
/* Make sure, the value on TOS is a long. Convert if necessary */

void g_tosint (CGFlags flags);
/* Make sure, the value on TOS is an int. Convert if necessary */

void g_regint (CGFlags from);
/* Convert the value in the primary register to an int (whose representation
** is irrelevent of signedness).
*/

void g_reglong (CGFlags from);

void g_regllong (CGFlags from);
/* oocc#123: make the primary a long long, in rq */

void g_tosllong (CGFlags flags);
/* oocc#123: make the value at the top of the stack a long long */

void g_llstepind (CGFlags Flags, unsigned Offs, UIValT Val, int Sub);
/* oocc#123: the object at the address at the top of the stack += Val (or
** -=), in place, the address popped, rq kept
*/

void g_tmpgetllong (unsigned At);
/* oocc#123: rq = a long long call result in the temporary At */
/* Convert the value in the primary register to a long (whose representation
** is irrelevent of signedness).
*/

CGFlags g_typeadjust (CGFlags lhs, CGFlags rhs);
/* Adjust the integer operands before doing a binary operation. lhs is a flags
** value, that corresponds to the value on TOS, rhs corresponds to the value
**  in (e)ax. The return value is the flags value for the resulting type.
*/

CGFlags g_typecast (CGFlags to, CGFlags from);
/* Cast the value in the primary register to the specified operand size and
** signedness. Return the result flags.
*/

void g_scale (CGFlags flags, IValT val);
/* Scale the value in the primary register by the given value. If val is positive,
** scale up, is val is negative, scale down. This function is used to scale
** the operands or results of pointer arithmetic by the size of the type, the
** pointer points to.
*/



/*****************************************************************************/
/*                          Function entry and exit                          */
/*****************************************************************************/



void g_enter (CGFlags flags, unsigned argsize);
/* Function prologue */

void g_leave (void);
/* Function epilogue */



/*****************************************************************************/
/*                           Fetching memory cells                           */
/*****************************************************************************/



void g_getimmed (CGFlags Flags, UIValT Val, long Offs);
/* Load a constant into the primary register */

void g_getstatic (CGFlags Flags, uintptr_t Label, long Offs);
/* Fetch an static memory cell into the primary register */

void g_getlocal (CGFlags Flags, int Offs);
/* Fetch specified local object (local var). */

void g_getind (CGFlags Flags, unsigned Offs);
/* Fetch the specified object type indirect through the primary register
** into the primary register
*/

void g_leasp (CGFlags Flags, int Offs);
/* Fetch the address of the specified symbol into the primary register */



/*****************************************************************************/
/*                             Store into memory                             */
/*****************************************************************************/



void g_putstatic (CGFlags flags, uintptr_t label, long offs);
/* Store the primary register into the specified static memory cell */

void g_putlocal (CGFlags Flags, int Offs, IValT Val);
/* Put data into local object. */

void g_putind (CGFlags flags, unsigned offs);
/* Store the specified object type in the primary register at the address
** on the top of the stack
*/



/*****************************************************************************/
/*              Adds and subs of variables fix a fixed address               */
/*****************************************************************************/



void g_addlocal (CGFlags flags, int offs);
/* Add a local variable to ax */

void g_addstatic (CGFlags flags, uintptr_t label, long offs);
/* Add a static variable to ax */



/*****************************************************************************/
/*                           Special op= functions                           */
/*****************************************************************************/



void g_addeqstatic (CGFlags flags, uintptr_t label, long offs,
                    UIValT val);
/* Emit += for a static variable */

void g_addeqlocal (CGFlags flags, int offs, UIValT val);
/* Emit += for a local variable */

void g_addeqind (CGFlags flags, unsigned offs, UIValT val);
/* Emit += for the location with address in ax */

void g_subeqstatic (CGFlags flags, uintptr_t label, long offs,
                    UIValT val);
/* Emit -= for a static variable */

void g_subeqlocal (CGFlags flags, int offs, UIValT val);
/* Emit -= for a local variable */

void g_subeqind (CGFlags flags, unsigned offs, UIValT val);
/* Emit -= for the location with address in ax */



/*****************************************************************************/
/*                 Add a variable address to the value in ax                 */
/*****************************************************************************/



void g_addaddr_local (CGFlags flags, int offs);
/* Add the address of a local variable to ax */

void g_addaddr_static (CGFlags flags, uintptr_t label, long offs);
/* Add the address of a static variable to ax */



/*****************************************************************************/
/*                                                                           */
/*****************************************************************************/



void g_save (CGFlags flags);
/* Copy primary register to hold register. */

void g_restore (CGFlags flags);
/* Copy hold register to primary. */

void g_test (CGFlags flags);
/* Test the value in the primary and set the condition codes */

void g_push (CGFlags flags, UIValT val);
/* Push the primary register or a constant value onto the stack */

void g_swap (CGFlags flags);
/* Swap the primary register and the top of the stack. flags give the type
** of *both* values (must have same size).
*/

void g_stksize (unsigned Size);
/* oocc#117: Y is a hidden result's size, for __objc_msgSend_stk */

void g_callsuper (const char* Class);
/* oocc#117: Y is the low word of the record Class, for a Super entry */

void g_call (CGFlags Flags, const char* Label, unsigned ArgSize);
/* Call the specified subroutine name */

void g_jump (unsigned Label);
/* Jump to specified internal label number */

void g_truejump (CGFlags flags, unsigned label);
/* Jump to label if zero flag clear */

void g_falsejump (CGFlags flags, unsigned label);
/* Jump to label if zero flag set */

void g_branch (unsigned Label);
/* Branch unconditionally to Label if the CPU has the BRA instruction.
** Otherwise, jump to Label.
** Use this function, instead of g_jump(), only where it is certain that
** the label cannot be farther away from the branch than -128/+127 bytes.
*/

void g_lateeq (unsigned Label, unsigned Val, unsigned FalseLabel);
/* oocc#248: jump to FalseLabel unless the word at a data label (defined
** later, a goto forward's) is Val; A isn't kept
*/

void g_lateadjustSP (unsigned label);
/* Adjust stack based on non-immediate data */

void g_drop (unsigned Space);
/* Drop space allocated on the stack */

void g_space (int space);
/* Create or drop space on the stack */

void g_add (CGFlags flags, UIValT val);
void g_sub (CGFlags flags, UIValT val);
void g_rsub (CGFlags flags, UIValT val);
void g_mul (CGFlags flags, UIValT val);
void g_div (CGFlags flags, UIValT val);
void g_mod (CGFlags flags, UIValT val);
void g_or (CGFlags flags, UIValT val);
void g_xor (CGFlags flags, UIValT val);
void g_and (CGFlags flags, UIValT val);
void g_asr (CGFlags flags, UIValT val);
void g_asl (CGFlags flags, UIValT val);
void g_neg (CGFlags flags);
void g_bneg (CGFlags flags);
void g_tobool (CGFlags flags);
/* oocc#176: primary = (primary != 0), 0 or 1: a value converted to _Bool */
void g_com (CGFlags flags);
void g_inc (CGFlags flags, UIValT n);
void g_dec (CGFlags flags, UIValT n);
void g_eq (CGFlags flags, UIValT val);
void g_ne (CGFlags flags, UIValT val);
void g_lt (CGFlags flags, UIValT val);
void g_le (CGFlags flags, UIValT val);
void g_gt (CGFlags flags, UIValT val);
void g_ge (CGFlags flags, UIValT val);

void g_res (unsigned n);
/* Reserve static storage, n bytes */

void g_defdata (CGFlags flags, UIValT val, long offs);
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

void g_testbitfield (CGFlags Flags, unsigned BitOffs, unsigned BitWidth);
/* Test bit-field in primary. */

void g_extractbitfield (CGFlags Flags, CGFlags FullWidthFlags, int IsSigned,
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



/* oocc (codegen.c; spec/abi-65816.md): the g_* functions above generate
** native 65816 code; those below are the native generator's own. What isn't
** built yet stops the compile with an error, through g_todo.
*/

void g_todo (const char* What);
/* Report that the native back end can't compile What yet (an error), but not
** in an operand that isn't evaluated (g_unevaluated)
*/

void g_unevaluated (int Enter);
/* An operand that isn't evaluated (sizeof's), whose code is removed, starts
** (Enter non-zero) or ends: what g_todo reports in it is no error
*/

unsigned ArgSlot (const Type* T);
/* The bytes an argument of type T takes on the stack: 2 or 4 (section 3) */

int FirstInRegister (const FuncDesc* D);
/* True if D's first argument comes in A (and X) rather than on the stack */

int HiddenRet (const Type* FuncType);
/* 1.5: true if the function (or the one a pointer points to) returns its
** struct or union result by a hidden address; marks its descriptor
*/

void g_pullfirst (unsigned Slot);
void g_copy (CGFlags Flags, unsigned Size);
void g_copylocal (CGFlags Flags, unsigned Size, int Offs);
/* 1.5: a struct or union argument of another size than 1, 2 or 4 bytes,
** copied from the address in the primary into its slot
*/

/* C1(d) */
void g_callind (unsigned PullSlot, unsigned ArgSize, int RetTmp);
/* C1(e) */
unsigned g_argframe_begin (void);
void g_argframe_put (CGFlags Flags, unsigned At);
void g_argframe_end (unsigned Size);
void g_argframe_copy (CGFlags Flags, unsigned Size, unsigned At);
/* H2 */
void g_tmpaddr (CGFlags Flags);
const char* g_tmpname (void);
/* 1.5: a struct result's space */
unsigned g_tmpspace (unsigned Size);
void g_tmpspaceaddr (unsigned At);
void g_tmpfree (void);
/* oocc#213: a block-scope compound literal's object */
unsigned g_tmplit (unsigned Size);
void g_inittmp (unsigned Label, unsigned At, unsigned Size);
unsigned g_tmplitbegin (void);
void g_puttmp (CGFlags Flags, unsigned Id, unsigned Offs);
void g_tmplitplace (unsigned Id, unsigned At);
/* 1.5: the bytes of data defined so far */
unsigned long g_databytes (void);



/* End of codegen.h */

#endif
