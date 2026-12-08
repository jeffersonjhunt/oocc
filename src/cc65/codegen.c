/*****************************************************************************/
/*                                                                           */
/*                                 codegen.c                                 */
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



#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

/* common */
#include "addrsize.h"
#include "attrib.h"
#include "check.h"
#include "cpu.h"
#include "shift.h"
#include "strbuf.h"
#include "xmalloc.h"
#include "xsprintf.h"
#include "version.h"

/* cc65 */
#include "asmcode.h"
#include "asmlabel.h"
#include "casenode.h"
#include "codeent.h"
#include "codeseg.h"
#include "dataseg.h"
#include "error.h"
#include "global.h"
#include "segments.h"
#include "stackptr.h"
#include "stdfunc.h"
#include "textseg.h"
#include "util.h"
#include "codegen.h"
#include "codegen816.h"

/* oocc: the code is the native 65816 back end's (codegen816.c). This file keeps
** the functions the front end shares (labels, segments, data, type flags) and
** calls the native ones for the rest; cc65's 6502 bodies went with the 6502
** back end (plans/clean-fork.md, unit 3).
*/

/* This is a terrible hack that tries to combat the ever reoccuring issue with
   Mingw and PRIXPTR - the macro should have been defined like this for us in
   the first place.
   NOTE: "I64x" works in the github actions now, so if your local mingw64 fails,
         you probably have to update.
*/
#if defined(__MINGW64__)
#undef PRIXPTR
#define PRIXPTR "I64x"
#endif

/*****************************************************************************/
/*                                  Helpers                                  */
/*****************************************************************************/



static void typeerror (unsigned type)
/* Print an error message about an invalid operand type */
{
    /* Special handling for floats here: */
    if ((type & CF_TYPEMASK) == CF_FLOAT) {
        Fatal ("Floating point type is currently unsupported");
    } else {
        Internal ("Invalid type in CF flags: %04X, type = %u", type, type & CF_TYPEMASK);
    }
}



const char* GetLabelName (unsigned Flags, uintptr_t Label, long Offs)
{
    static char Buf [256];              /* Label name */

    /* Create the correct label name */
    switch (Flags & CF_ADDRMASK) {

        case CF_IMM:
            /* Immediate constant values */
            xsprintf (Buf, sizeof (Buf), "$%04X", (unsigned)((Offs) & 0xFFFF));
            break;

        case CF_STATIC:
            /* Local static memory cell */
            if (Offs) {
                xsprintf (Buf, sizeof (Buf), "%s%+ld", LocalDataLabelName (Label), Offs);
            } else {
                xsprintf (Buf, sizeof (Buf), "%s", LocalDataLabelName (Label));
            }
            break;

        case CF_EXTERNAL:
            /* External label */
            if (Offs) {
                xsprintf (Buf, sizeof (Buf), "_%s%+ld", (char*) Label, Offs);
            } else {
                xsprintf (Buf, sizeof (Buf), "_%s", (char*) Label);
            }
            break;

        case CF_LITERAL:
            /* Literal */
            /* Static memory cell */
            if (Offs) {
                xsprintf (Buf, sizeof (Buf), "%s%+ld", PooledLiteralLabelName (Label), Offs);
            } else {
                xsprintf (Buf, sizeof (Buf), "%s", PooledLiteralLabelName (Label));
            }
            break;

        case CF_ABSOLUTE:
            /* Absolute address */
            xsprintf (Buf, sizeof (Buf), "$%04X", (unsigned)((Label+Offs) & 0xFFFF));
            break;

        case CF_REGVAR:
            /* Variable in register bank */
            xsprintf (Buf, sizeof (Buf), "regbank+%u", (unsigned)((Label+Offs) & 0xFFFF));
            break;

        case CF_CODE:
            /* Code label location */
            if (Offs) {
                xsprintf (Buf, sizeof (Buf), "%s%+ld", LocalLabelName (Label), Offs);
            } else {
                xsprintf (Buf, sizeof (Buf), "%s", LocalLabelName (Label));
            }
            break;

        default:
            Internal ("Invalid address flags: %04X", Flags);
    }

    /* Return a pointer to the static buffer */
    return Buf;
}



/*****************************************************************************/
/*                            Pre- and postamble                             */
/*****************************************************************************/



void g_preamble (void)
/* Generate the assembler code preamble */
{
    n816_preamble ();
}



void g_fileinfo (const char* Name, unsigned long Size, unsigned long MTime)
/* If debug info is enabled, place a file info into the source */
{
    if (DebugInfo) {
        /* We have to place this into the global text segment, so it will
        ** appear before all .dbg line statements.
        */
        TS_AddLine (GS->Text, "\t.dbg\t\tfile, \"%s\", %lu, %lu", Name, Size, MTime);
    }
}



/*****************************************************************************/
/*                              Segment support                              */
/*****************************************************************************/



void g_userodata (void)
/* Switch to the read only data segment */
{
    UseDataSeg (SEG_RODATA);
}



void g_usedata (void)
/* Switch to the data segment */
{
    UseDataSeg (SEG_DATA);
}



void g_usebss (void)
/* Switch to the bss segment */
{
    UseDataSeg (SEG_BSS);
}



void g_segname (segment_t Seg)
/* Emit the name of a segment if necessary */
{
    unsigned char AddrSize;
    const char* Name;

    /* Emit a segment directive for the data style segments */
    DataSeg* S;
    switch (Seg) {
        case SEG_RODATA: S = CS->ROData; break;
        case SEG_DATA:   S = CS->Data;   break;
        case SEG_BSS:    S = CS->BSS;    break;
        default:         S = 0;          break;
    }
    if (S) {
        Name = GetSegName (Seg);
        AddrSize = GetSegAddrSize (Name);
        if (AddrSize != ADDR_SIZE_INVALID) {
            DS_AddLine (S, ".segment\t\"%s\": %s", Name, AddrSizeToStr (AddrSize));
        } else {
            DS_AddLine (S, ".segment\t\"%s\"", Name);
        }
    }
}



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



unsigned sizeofarg (unsigned flags)
/* Return the size of a function argument type that is encoded in flags */
{
    switch (flags & CF_TYPEMASK) {

        case CF_CHAR:
            return (flags & CF_FORCECHAR)? 1 : 2;

        case CF_INT:
            return 2;

        case CF_LONG:
            return 4;

        case CF_FLOAT:
            return 4;

        default:
            typeerror (flags);
            /* NOTREACHED */
            return 2;
    }
}



int pop (unsigned flags)
/* Pop an argument of the given size */
{
    return StackPtr += sizeofarg (flags);
}



int push (unsigned flags)
/* Push an argument of the given size */
{
    return StackPtr -= sizeofarg (flags);
}



/*****************************************************************************/
/*                      Functions handling local labels                      */
/*****************************************************************************/



void g_defcodelabel (unsigned label)
/* Define a local code label */
{
    CS_AddLabel (CS->Code, LocalLabelName (label));
}



void g_defdatalabel (unsigned label)
/* Define a local data label */
{
    AddDataLine ("%s:", LocalDataLabelName (label));
}



/*****************************************************************************/
/*                     Functions handling global labels                      */
/*****************************************************************************/



void g_defgloblabel (const char* Name)
/* Define a global label with the given name */
{
    /* Global labels are always data labels */
    AddDataLine ("_%s:", Name);
}



void g_defliterallabel (unsigned label)
/* Define a literal data label */
{
    /* Literal labels are always data labels */
    AddDataLine ("%s:", PooledLiteralLabelName (label));
}



void g_aliasliterallabel (unsigned label, unsigned baselabel, long offs)
/* Define label as an alias for baselabel+offs */
{
    /* We need an intermediate buffer here since LocalLabelName uses a
    ** static buffer which changes with each call.
    */
    StrBuf L = AUTO_STRBUF_INITIALIZER;
    SB_AppendStr (&L, PooledLiteralLabelName (label));
    SB_Terminate (&L);
    AddDataLine ("%s\t:=\t%s+%ld",
                 SB_GetConstBuf (&L),
                 PooledLiteralLabelName (baselabel),
                 offs);
    SB_Done (&L);
}



void g_defexport (const char* Name, int ZP)
/* Export the given label */
{
    if (ZP) {
        AddTextLine ("\t.exportzp\t_%s", Name);
    } else {
        AddTextLine ("\t.export\t\t_%s", Name);
    }
}



void g_defimport (const char* Name, int ZP)
/* Import the given label */
{
    if (ZP) {
        AddTextLine ("\t.importzp\t_%s", Name);
    } else {
        AddTextLine ("\t.import\t\t_%s", Name);
    }
}



void g_importstartup (void)
/* Forced import of the startup module */
{
    AddTextLine ("\t.forceimport\t__STARTUP__");
}



void g_importmainargs (void)
/* Forced import of a special symbol that handles arguments to main. This will
   happen only when the compiler sees a main function that takes arguments. */
{
    /* oocc: natively too (the lean start, plans/lean-start.md): see
    ** g_mainnoargs
    */
    AddTextLine ("\t.forceimport\tinitmainargs");
}



void g_mainnoargs (void)
/* oocc: natively, main() without parameters is exported as __oocc_main too
** (the lean start, plans/lean-start.md). OODOS's crt0 calls __oocc_main: a
** main(void) program meets it itself, so the library's argv start-up, which
** exports __oocc_main and initmainargs, is linked only for a main() that
** takes parameters (whose import of initmainargs, or a main() that doesn't
** say, pulls it in). run816's and the OO-2's crt0 call main itself.
*/
{
    AddTextLine ("\t.export\t\t__oocc_main := _main");
}



/*****************************************************************************/
/*                          Function entry and exit                          */
/*****************************************************************************/



void g_enter (unsigned flags, unsigned argsize)
/* Function prologue */
{
    n816_enter (flags, argsize);
}



void g_leave (int DoCleanup attribute ((unused)))
/* Function epilogue */
{
    n816_leave ();
}



/*****************************************************************************/
/*                            Register variables                             */
/*****************************************************************************/



void g_swap_regvars (int StackOffs attribute ((unused)), int RegOffs attribute ((unused)),
                     unsigned Bytes attribute ((unused)))
/* Swap a register variable with a location on the stack */
{
    n816_todo ("register variables");
}



void g_save_regvars (int RegOffs attribute ((unused)), unsigned Bytes attribute ((unused)))
/* Save register variables */
{
    n816_todo ("register variables");
}



void g_restore_regvars (int StackOffs attribute ((unused)), int RegOffs attribute ((unused)),
                        unsigned Bytes attribute ((unused)))
/* Restore register variables */
{
    n816_todo ("register variables");
}



/*****************************************************************************/
/*                           Fetching memory cells                           */
/*****************************************************************************/



void g_getimmed (unsigned Flags, uintptr_t Val, long Offs)
/* Load a constant into the primary register */
{
    n816_getimmed (Flags, Val, Offs);
}



void g_getstatic (unsigned flags, uintptr_t label, long offs)
/* Fetch an static memory cell into the primary register */
{
    n816_getstatic (flags, label, offs);
}



void g_getlocal (unsigned Flags, int Offs)
/* Fetch specified local object (local var). */
{
    n816_getlocal (Flags, Offs);
}



void g_getind (unsigned Flags, unsigned Offs)
/* Fetch the specified object type indirect through the primary register
** into the primary register
*/
{
    n816_getind (Flags, Offs);
}



void g_leasp (unsigned Flags attribute ((unused)), int Offs)
/* Fetch the address of the specified symbol into the primary register */
{
    n816_leasp (Flags, Offs);
}



void g_leavariadic (int Offs attribute ((unused)))
/* Fetch the address of a parameter in a variadic function into the primary
** register
*/
{
    n816_todo ("a variadic function");
}



/*****************************************************************************/
/*                             Store into memory                             */
/*****************************************************************************/



void g_putstatic (unsigned flags, uintptr_t label, long offs)
/* Store the primary register into the specified static memory cell */
{
    n816_putstatic (flags, label, offs);
}



void g_putlocal (unsigned Flags, int Offs, long Val)
/* Put data into local object. */
{
    n816_putlocal (Flags, Offs, Val);
}



void g_putind (unsigned Flags, unsigned Offs)
/* Store the specified object type in the primary register at the address
** on the top of the stack
*/
{
    n816_putind (Flags, Offs);
}



/*****************************************************************************/
/*                    type conversion and similiar stuff                     */
/*****************************************************************************/



void g_toslong (unsigned flags)
/* Make sure, the value on TOS is a long. Convert if necessary */
{
    n816_toslong (flags);
}



void g_tosint (unsigned flags)
/* Make sure, the value on TOS is an int. Convert if necessary */
{
    n816_tosint (flags);
}



static void g_regchar (unsigned to)
/* Treat the value in the primary register as a char with specified signedness
** and convert it to an int (whose representation is irrelevent of signedness).
*/
{
    /* Since char is the smallest type supported here, we never need any info
    ** about the original type to "promote from it". However, we have to make
    ** sure the entire AX contains the correct char value as an int, since we
    ** will almost always use the char value as an int in AX directly in code
    ** generation (unless CF_FORCECHAR is specified). That is to say, we don't
    ** need the original "from" flags for the first conversion to char, but do
    ** need the original "to" flags as the new "from" flags for the conversion
    ** to int.
    */
    g_regint (to | CF_FORCECHAR);
}



void g_regint (unsigned from)
/* Convert the value in the primary register to an int (whose representation
** is irrelevent of signedness).
*/
{
    n816_regint (from);
}



void g_reglong (unsigned from)
/* Convert the value in the primary register to a long (whose representation
** is irrelevent of signedness).
*/
{
    n816_reglong (from);
}



static unsigned g_intpromotion (unsigned flags)
/* Return new flags for integral promotions for types smaller than int. */
{
    /* https://port70.net/~nsz/c/c89/c89-draft.html#3.2.1.1
    ** A char, a short int, or an int bit-field, or their signed or unsigned varieties, or an
    ** object that has enumeration type, may be used in an expression wherever an int or
    ** unsigned int may be used. If an int can represent all values of the original type, the value
    ** is converted to an int; otherwise it is converted to an unsigned int.
    ** These are called the integral promotions.
    */

    if ((flags & CF_TYPEMASK) == CF_CHAR) {
        /* int can represent all unsigned chars, so unsigned char is promoted to int. */
        flags &= ~CF_TYPEMASK;
        flags &= ~CF_UNSIGNED;
        flags |= CF_INT;
        return flags;
    } else if ((flags & CF_TYPEMASK) == CF_SHORT) {
        /* int cannot represent all unsigned shorts, so unsigned short is promoted to
        ** unsigned int.
        */
        flags &= ~CF_TYPEMASK;
        flags |= CF_INT;
        return flags;
    } else {
        /* Otherwise, the type is not smaller than int, so leave it alone. */
        return flags;
    }
}



unsigned g_typeadjust (unsigned lhs, unsigned rhs)
/* Adjust the integer operands before doing a binary operation. lhs is a flags
** value, that corresponds to the value on TOS, rhs corresponds to the value
** in (e)ax. The return value is the flags value for the resulting type.
*/
{
    /* Get the type spec from the flags */
    unsigned ltype = lhs & CF_TYPEMASK;
    unsigned rtype = rhs & CF_TYPEMASK;

    /* Check if a conversion is needed */
    if (ltype == CF_LONG && rtype != CF_LONG && (rhs & CF_CONST) == 0) {
        /* We must promote the primary register to long */
        g_reglong (rhs);
    } else if (ltype != CF_LONG && (lhs & CF_CONST) == 0 && rtype == CF_LONG) {
        /* We must promote the lhs to long */
        if (lhs & CF_PRIMARY) {
            g_reglong (lhs);
        } else {
            g_toslong (lhs);
        }
    }

    /* Result is const if both operands are const. */
    unsigned const_flag = (lhs & CF_CONST) & (rhs & CF_CONST);

    /* https://port70.net/~nsz/c/c89/c89-draft.html#3.2.1.5
    ** Many binary operators that expect operands of arithmetic type cause conversions and yield
    ** result types in a similar way. The purpose is to yield a common type, which is also the type
    ** of the result. This pattern is called the usual arithmetic conversions.
    */

    /* Note that this logic is largely duplicated by ArithmeticConvert. */

    /* Before we apply the integral promotions, we check if both types are the same character type.
    ** If so, we return that type, rather than int, which would be returned by the standard
    ** rules.  This is only a performance optimization allowing the use of unsigned and/or char
    ** operations; it does not affect correctness, as the flags are only used for code generation,
    ** and not to determine types of other expressions containing this one.  For codgen, CF_CHAR
    ** means the operands are char and the result is int (unless CF_FORCECHAR is also set, in
    ** which case the result is char).  This special case part is not duplicated by
    ** ArithmeticConvert.
    */
    if ((lhs & CF_TYPEMASK) == CF_CHAR && (rhs & CF_TYPEMASK) == CF_CHAR &&
        (lhs & CF_UNSIGNED) == (rhs & CF_UNSIGNED)) {
        /* Signedness flags are the same, so just use one of them. */
        const unsigned unsigned_flag = lhs & CF_UNSIGNED;
        return const_flag | unsigned_flag | CF_CHAR;
    }

    /* Apply integral promotions for types char/short. */
    lhs = g_intpromotion (lhs);
    rhs = g_intpromotion (rhs);
    ltype = lhs & CF_TYPEMASK;
    rtype = rhs & CF_TYPEMASK;

    /* If either operand has type unsigned long int, the other operand is converted to
    ** unsigned long int.
    */
    if ((ltype == CF_LONG && (lhs & CF_UNSIGNED)) ||
        (rtype == CF_LONG && (rhs & CF_UNSIGNED))) {
        return const_flag | CF_UNSIGNED | CF_LONG;
    }

    /* Otherwise, if one operand has type long int and the other has type unsigned int,
    ** if a long int can represent all values of an unsigned int, the operand of type unsigned int
    ** is converted to long int ; if a long int cannot represent all the values of an unsigned int,
    ** both operands are converted to unsigned long int.
    */
    if ((ltype == CF_LONG && rtype == CF_INT && (rhs & CF_UNSIGNED)) ||
        (rtype == CF_LONG && ltype == CF_INT && (lhs & CF_UNSIGNED))) {
        /* long can represent all unsigneds, so we are in the first sub-case. */
        return const_flag | CF_LONG;
    }

    /* Otherwise, if either operand has type long int, the other operand is converted to long int.
    */
    if (ltype == CF_LONG || rtype == CF_LONG) {
        return const_flag | CF_LONG;
    }

    /* Otherwise, if either operand has type unsigned int, the other operand is converted to
    ** unsigned int.
    */
    if ((ltype == CF_INT && (lhs & CF_UNSIGNED)) ||
        (rtype == CF_INT && (rhs & CF_UNSIGNED))) {
        return const_flag | CF_UNSIGNED | CF_INT;
    }

    /* Otherwise, both operands have type int. */
    CHECK (ltype == CF_INT);
    CHECK (!(lhs & CF_UNSIGNED));
    CHECK (rtype == CF_INT);
    CHECK (!(rhs & CF_UNSIGNED));
    return const_flag | CF_INT;
}



unsigned g_typecast (unsigned to, unsigned from)
/* Cast the value in the primary register to the specified operand size and
** signedness. Return the result flags.
*/
{
    /* Check if a conversion is needed */
    if ((from & CF_CONST) == 0) {
        switch (to & CF_TYPEMASK) {

            case CF_LONG:
                /* We must promote the primary register to long in EAX */
                g_reglong (from);
                break;

            case CF_INT:
                /* We must promote the primary register to int in AX */
                g_regint (from);
                break;

            case CF_CHAR:
                /* We must truncate the primary register to char and then
                ** sign-extend it to signed int in AX.
                */
                g_regchar (to);
                break;

            default:
                /* Since we are switching on "to", report an error on it */
                typeerror (to);
        }
    }

    /* Do not need any other action. If the "to" type is int, and the primary
    ** register is long, it will be automagically truncated. If the right hand
    ** side is const, it is not located in the primary register and handled by
    ** the expression parser code.
    */

    /* Result is const if the right hand side was const */
    to |= (from & CF_CONST);

    /* The resulting type is "to" (that's why you called this function :-) */
    return to;
}



void g_scale (unsigned flags, long val)
/* Scale the value in the primary register by the given value. If val is positive,
** scale up, is val is negative, scale down. This function is used to scale
** the operands or results of pointer arithmetic by the size of the type, the
** pointer points to.
*/
{
    /* Value may not be zero */
    if (val == 0) {
        Internal ("Data type has no size");
    } else if (val > 0) {

        /* Use a multiplication instead */
        if (val != 1) {
            g_mul (flags | CF_CONST, val);
        }

    } else {

        /* Scale down */
        val = -val;

        /* Use a division instead */
        if (val != 1) {
            g_div (flags | CF_CONST, val);
        }
    }
}



/*****************************************************************************/
/*              Adds and subs of variables fix a fixed address               */
/*****************************************************************************/



void g_addlocal (unsigned flags, int offs)
/* Add a local variable to ax */
{
    n816_addlocal (flags, offs);
}



void g_addstatic (unsigned flags, uintptr_t label, long offs)
/* Add a static variable to ax */
{
    n816_addstatic (flags, label, offs);
}



/*****************************************************************************/
/*                           Special op= functions                           */
/*****************************************************************************/



void g_addeqstatic (unsigned flags, uintptr_t label, long offs,
                    unsigned long val)
/* Emit += for a static variable */
{
    n816_addeqstatic (flags, label, offs, val, 0);
}



void g_addeqlocal (unsigned flags, int Offs, unsigned long val)
/* Emit += for a local variable */
{
    n816_addeqlocal (flags, Offs, val, 0);
}



void g_addeqind (unsigned flags, unsigned offs, unsigned long val)
/* Emit += for the location with address in ax */
{
    n816_addeqind (flags, offs, val, 0);
}



void g_subeqstatic (unsigned flags, uintptr_t label, long offs,
                    unsigned long val)
/* Emit -= for a static variable */
{
    n816_addeqstatic (flags, label, offs, val, 1);
}



void g_subeqlocal (unsigned flags, int Offs, unsigned long val)
/* Emit -= for a local variable */
{
    n816_addeqlocal (flags, Offs, val, 1);
}



void g_subeqind (unsigned flags, unsigned offs, unsigned long val)
/* Emit -= for the location with address in ax */
{
    n816_addeqind (flags, offs, val, 1);
}



/*****************************************************************************/
/*                 Add a variable address to the value in ax                 */
/*****************************************************************************/



void g_addaddr_local (unsigned flags attribute ((unused)), int offs)
/* Add the address of a local variable to ax */
{
    n816_addaddr_local (flags, offs);
}



void g_addaddr_static (unsigned flags, uintptr_t label, long offs)
/* Add the address of a static variable to ax */
{
    n816_addaddr_static (flags, label, offs);
}



/*****************************************************************************/
/*                                                                           */
/*****************************************************************************/



void g_save (unsigned flags)
/* Copy primary register to hold register. */
{
    n816_save (flags);
}



void g_restore (unsigned flags)
/* Copy hold register to primary. */
{
    n816_restore (flags);
}



void g_cmp (unsigned flags, unsigned long val)
/* Immediate compare. The primary register will not be changed, Z flag
** will be set.
*/
{
    n816_cmp (flags, val);
}



void g_test (unsigned flags)
/* Test the value in the primary and set the condition codes */
{
    n816_test (flags);
}



void g_push (unsigned flags, unsigned long val)
/* Push the primary register or a constant value onto the stack */
{
    n816_push (flags, val);
}



void g_swap (unsigned flags)
/* Swap the primary register and the top of the stack. flags give the type
** of *both* values (must have same size).
*/
{
    n816_swap (flags);
}



void g_call (unsigned Flags, const char* Label, unsigned ArgSize)
/* Call the specified subroutine name */
{
    n816_call (Flags, Label, ArgSize);
}



void g_callind (unsigned Flags attribute ((unused)), unsigned ArgSize attribute ((unused)),
               int Offs attribute ((unused)))
/* Call subroutine indirect */
{
    n816_todo ("a call through a pointer");
}



void g_jump (unsigned Label)
/* Jump to specified internal label number */
{
    AddCodeLine ("jmp %s", LocalLabelName (Label));
}



void g_truejump (unsigned flags attribute ((unused)), unsigned label)
/* Jump to label if zero flag clear */
{
    n816_truejump (label);
}



void g_falsejump (unsigned flags attribute ((unused)), unsigned label)
/* Jump to label if zero flag set */
{
    n816_falsejump (label);
}



void g_branch (unsigned Label)
/* Branch unconditionally to Label if the CPU has the BRA instruction.
** Otherwise, jump to Label.
** Use this function, instead of g_jump(), only where it is certain that
** the label cannot be farther away from the branch than -128/+127 bytes.
*/
{
    n816_branch (Label);
}



void g_lateadjustSP (unsigned label)
/* Adjust stack based on non-immediate data */
{
    n816_lateadjustSP (label);
}

void g_drop (unsigned Space)
/* Drop space allocated on the stack */
{
    n816_drop (Space);
}



void g_space (int Space)
/* Create or drop space on the stack */
{
    n816_space (Space);
}



void g_cstackcheck (void)
/* Check for a C stack overflow */
{
    n816_todo ("stack checking");
}



void g_stackcheck (void)
/* Check for a stack overflow */
{
    n816_todo ("stack checking");
}



void g_add (unsigned flags, unsigned long val)
/* Primary = TOS + Primary */
{
    n816_add (flags, val);
}



void g_sub (unsigned flags, unsigned long val)
/* Primary = TOS - Primary */
{
    n816_sub (flags, val);
}



void g_rsub (unsigned flags attribute ((unused)), unsigned long val attribute ((unused)))
/* Primary = Primary - TOS */
{
    n816_todo ("a subtraction");
}



void g_mul (unsigned flags, unsigned long val)
/* Primary = TOS * Primary */
{
    n816_mul (flags, val);
}



void g_div (unsigned flags, unsigned long val)
/* Primary = TOS / Primary */
{
    n816_div (flags, val);
}



void g_mod (unsigned flags, unsigned long val)
/* Primary = TOS % Primary */
{
    n816_mod (flags, val);
}



void g_or (unsigned flags, unsigned long val)
/* Primary = TOS | Primary */
{
    n816_or (flags, val);
}



void g_xor (unsigned flags, unsigned long val)
/* Primary = TOS ^ Primary */
{
    n816_xor (flags, val);
}



void g_and (unsigned Flags, unsigned long Val)
/* Primary = TOS & Primary */
{
    n816_and (Flags, Val);
}



void g_asr (unsigned flags, unsigned long val)
/* Primary = TOS >> Primary */
{
    n816_asr (flags, val);
}



void g_asl (unsigned flags, unsigned long val)
/* Primary = TOS << Primary */
{
    n816_asl (flags, val);
}



void g_neg (unsigned Flags)
/* Primary = -Primary */
{
    n816_neg (Flags);
}



void g_bneg (unsigned flags)
/* Primary = !Primary */
{
    n816_bneg (flags);
}



void g_com (unsigned Flags)
/* Primary = ~Primary */
{
    n816_com (Flags);
}



void g_inc (unsigned flags, unsigned long val)
/* Increment the primary register by a given number */
{
    n816_inc (flags, val);
}



void g_dec (unsigned flags, unsigned long val)
/* Decrement the primary register by a given number */
{
    n816_dec (flags, val);
}



/*
** Following are the conditional operators. They compare the TOS against
** the primary and put a literal 1 in the primary if the condition is
** true, otherwise they clear the primary register
*/



void g_eq (unsigned flags, unsigned long val)
/* Test for equal */
{
    n816_eq (flags, val);
}



void g_ne (unsigned flags, unsigned long val)
/* Test for not equal */
{
    n816_ne (flags, val);
}



void g_lt (unsigned flags, unsigned long val)
/* Test for less than */
{
    n816_lt (flags, val);
}



void g_le (unsigned flags, unsigned long val)
/* Test for less than or equal to */
{
    n816_le (flags, val);
}



void g_gt (unsigned flags, unsigned long val)
/* Test for greater than */
{
    n816_gt (flags, val);
}



void g_ge (unsigned flags, unsigned long val)
/* Test for greater than or equal to */
{
    n816_ge (flags, val);
}



/*****************************************************************************/
/*                         Allocating static storage                         */
/*****************************************************************************/



void g_res (unsigned n)
/* Reserve static storage, n bytes */
{
    AddDataLine ("\t.res\t%u,$00", n);
}



void g_defdata (unsigned flags, uintptr_t val, long offs)
/* Define data with the size given in flags */
{
    if (flags & CF_CONST) {

        /* Numeric constant */
        switch (flags & CF_TYPEMASK) {

            case CF_CHAR:
                AddDataLine ("\t.byte\t$%02"PRIXPTR, val & 0xFF);
                break;

            case CF_INT:
                AddDataLine ("\t.word\t$%04"PRIXPTR, val & 0xFFFF);
                break;

            case CF_LONG:
                AddDataLine ("\t.dword\t$%08"PRIXPTR, val & 0xFFFFFFFF);
                break;

            default:
                typeerror (flags);
                break;

        }

    } else {

        /* Create the correct label name */
        const char* Label = GetLabelName (flags, val, offs);

        if ((flags & CF_TYPEMASK) == CF_LONG &&
            (flags & CF_OBJBANK) != 0 && offs != 0) {
            /* oocc (the upstream fixes, the second review's N2): an offset
            ** outside the object keeps the object's bank, as the address
            ** loaded at run time does (codegen816.c's n816_getimmed)
            */
            AddDataLine ("\t.word\t.loword(%s)", Label);
            AddDataLine ("\t.byte\t^(%s)", GetLabelName (flags, val, 0));
            AddDataLine ("\t.byte\t$00");
        } else if ((flags & CF_TYPEMASK) == CF_LONG) {
            /* oocc: 24 bits and a zero byte (a function pointer, or an
            ** address in a long)
            */
            AddDataLine ("\t.faraddr\t%s", Label);
            AddDataLine ("\t.byte\t$00");
        } else {
            /* Labels are always 16 bit */
            AddDataLine ("\t.addr\t%s", Label);
        }

    }
}



void g_defbytes (const void* Bytes, unsigned Count)
/* Output a row of bytes as a constant */
{
    unsigned Chunk;
    char Buf [128];
    char* B;

    /* Cast the buffer pointer */
    const unsigned char* Data = (const unsigned char*) Bytes;

    /* Output the stuff */
    while (Count) {

        /* How many go into this line? */
        if ((Chunk = Count) > 16) {
            Chunk = 16;
        }
        Count -= Chunk;

        /* Output one line */
        strcpy (Buf, "\t.byte\t");
        B = Buf + 7;
        do {
            B += sprintf (B, "$%02X", *Data++);
            if (--Chunk) {
                *B++ = ',';
            }
        } while (Chunk);

        /* Output the line */
        AddDataLine ("%s", Buf);
    }
}



void g_zerobytes (unsigned Count)
/* Output Count bytes of data initialized with zero */
{
    if (Count > 0) {
        AddDataLine ("\t.res\t%u,$00", Count);
    }
}



void g_initregister (unsigned Label attribute ((unused)), unsigned Reg attribute ((unused)),
                     unsigned Size attribute ((unused)))
/* Initialize a register variable from static initialization data */
{
    n816_todo ("a register variable");
}



void g_initauto (unsigned Label, unsigned Size)
/* Initialize a local variable at stack offset zero from static data */
{
    n816_initauto (Label, Size);
}



void g_initstatic (unsigned InitLabel, unsigned VarLabel, unsigned Size)
/* Initialize a static local variable from static initialization data */
{
    n816_initstatic (InitLabel, VarLabel, Size);
}



/*****************************************************************************/
/*                                Bit-fields                                 */
/*****************************************************************************/



void g_testbitfield (ATTR_UNUSED(unsigned Flags), unsigned BitOffs, unsigned BitWidth)
/* Test bit-field in primary. */
{
    /* oocc: Z from the field's bits, masked in place (A and X) */
    unsigned long Mask = (BitWidth >= 32? 0xFFFFFFFFUL : (1UL << BitWidth) - 1UL) << BitOffs;
    unsigned Lo = (unsigned) (Mask & 0xFFFF);
    unsigned Hi = (unsigned) ((Mask >> 16) & 0xFFFF);
    if (Hi == 0) {
        AddCodeLine ("and #$%04X", Lo);
    } else if (Lo == 0) {
        AddCodeLine ("txa");
        AddCodeLine ("and #$%04X", Hi);
    } else {
        AddCodeLine ("and #$%04X", Lo);
        AddCodeLine ("sta r0");
        AddCodeLine ("txa");
        AddCodeLine ("and #$%04X", Hi);
        AddCodeLine ("ora r0");
    }
}



void g_extractbitfield (unsigned Flags, unsigned FullWidthFlags, int IsSigned,
                        unsigned BitOffs, unsigned BitWidth)
/* Extract bits from bit-field in primary. */
{
    /* oocc: shift the field down, mask it, and for a signed field
    ** extend its sign by (x ^ m) - m, m being its sign bit.
    */
    unsigned FullBits = sizeofarg (FullWidthFlags) * CHAR_BITS;
    g_asr (Flags | CF_CONST, BitOffs);
    if (BitWidth < FullBits) {
        g_and (FullWidthFlags | CF_CONST, (1UL << BitWidth) - 1UL);
        if (IsSigned) {
            g_xor (FullWidthFlags | CF_CONST, 1UL << (BitWidth - 1U));
            g_dec (FullWidthFlags | CF_CONST, 1UL << (BitWidth - 1U));
        }
    }
}



/*****************************************************************************/
/*                             Switch statement                              */
/*****************************************************************************/



void g_switch (Collection* Nodes, unsigned DefaultLabel, unsigned Depth)
/* Generate code for a switch statement */
{
    n816_switch (Nodes, DefaultLabel, Depth);
}



/*****************************************************************************/
/*                       User supplied assembler code                        */
/*****************************************************************************/



void g_asmcode (struct StrBuf* B)
/* Output one line of assembler code. */
{
    int len = (int) SB_GetLen(B);
    const char *buf = SB_GetConstBuf(B);
    unsigned I;

    /* remove whitespace at end of line */
    /* NOTE: This masks problems in ParseInsn(), which in some cases seems to
             rely on no whitespace being present at the end of a line in generated
             code (see issue #1252). However, it generally seems to be a good
             idea to remove trailing whitespace from (inline) assembly, so we
             do it anyway. */
    while (len) {
       switch (buf[len - 1]) {
       case '\n':
       case ' ':
       case '\t':
           --len;
           continue;
       }
       break;
    }

    /* oocc: the code split counts an inline asm line at the longest
    ** instruction (plans/code-split.md), so the entries it makes are marked
    */
    I = CS_GetEntryCount (CS->Code);
    AddCodeLine ("%.*s", len, buf);
    while (I < CS_GetEntryCount (CS->Code)) {
        CS_GetEntry (CS->Code, I++)->Flags |= CEF_ASMLINE;
    }
}
