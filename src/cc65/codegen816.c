/*****************************************************************************/
/*                                                                           */
/*                               codegen816.c                                */
/*                                                                           */
/*          oocc: the native 65816 code generator (spec/abi-65816.md)        */
/*                                                                           */
/*****************************************************************************/



/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
**
** Native mode, 16-bit A and index, everything at a call boundary as section 1
** of spec/abi-65816.md says. The primary register is A for 8 and 16 bits (a
** char held extended to 16 bits by its type), A (low word) and X (high word)
** for 32. The stack is the hardware stack: a local at cc65's offset Offs is at
** (Offs - StackPtr + 1),s, StackPtr being cc65's count of the bytes pushed
** since the function's entry (0 or below). A push is the size cc65 gives it:
** a char pushed as a char (CF_FORCECHAR) is one byte, any other char two.
**
** C1(a) built a function's entry and exit, constants, locals and calls; C1(b)
** the 16-bit operators, compares, pointers, globals and statics; C1(c) the
** 32-bit ones (the "Long" functions at the end). A char with CF_FORCECHAR may
** have junk in A's high byte, as the 6502's X is undefined then: every
** operation extends it first. What isn't built stops with n816_todo.
**
** The pseudo-registers: r0 and r1 are each operation's scratch (a binary
** operation's right operand is in r0), r2 the runtime helpers', and r3 the
** hold register of g_save and g_restore.
**
** C4(b): the large data model (spec/abi-65816.md section 9, DataModelLarge).
** A data pointer is a long to the front end (CF_PTR, CG_TypeOf), so its loads,
** stores, pushes, compares and arithmetic are the long templates; what differs
** is here: an address is A (low 16) and X (bank: a static's ^sym, a local's
** 0), and a pointer is dereferenced by long addressing, [r0],y or [r1],y with
** all 24 bits stored there, since DBR is the data bank, not bank 0. Statics by
** name stay a:, through DBR; a numeric address (CF_ABSOLUTE) is f:, its bank
** the address's own.
*/



#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* common */
#include "chartype.h"
#include "check.h"
#include "version.h"

/* cc65 */
#include "asmcode.h"
#include "asmlabel.h"
#include "casenode.h"
#include "codegen.h"
#include "codegen816.h"
#include "codeent.h"
#include "codeopt816.h"
#include "codeseg.h"
#include "error.h"
#include "function.h"
#include "segments.h"
#include "global.h"
#include "stackptr.h"
#include "symentry.h"
#include "symtab.h"
#include "textseg.h"



/* In codegen.c */
const char* GetLabelName (unsigned Flags, uintptr_t Label, long Offs);



/*****************************************************************************/
/*                                  Helpers                                  */
/*****************************************************************************/



void n816_todo (const char* What)
/* Report that the native back end can't compile What yet (an error) */
{
    Error ("The native 65816 back end can't compile %s yet (oocc C1)", What);
}



unsigned N816_ArgSlot (const Type* T)
/* The bytes an argument of type T takes on the stack: 2 or 4 (section 3) */
{
    unsigned Size = SizeOf (T);
    if (Size <= 2) {
        return 2;
    } else if (Size <= 4) {
        return 4;
    }
    n816_todo ("an argument of more than 4 bytes");
    return 4;
}



int N816_FirstInRegister (const FuncDesc* D)
/* True if D's first argument comes in A (and X) rather than on the stack */
{
    return D->ParamCount > 0 && (D->Flags & FD_VARIADIC) == 0;
}



static unsigned PushSize (unsigned Flags)
/* The bytes a push of this type takes: cc65's sizes, a char pushed as a char
** being one byte.
*/
{
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:   return (Flags & CF_FORCECHAR)? 1 : 2;
        case CF_INT:    return 2;
        case CF_LONG:   return 4;
        default:        n816_todo ("this type"); return 2;
    }
}



/* Argument frames whose size isn't known yet (a variadic call, a call without
** a prototype): made before the arguments are parsed, with the size a
** placeholder, __va<Id>, in every operand that reaches past the frame (cc65's
** offsets at or above Base); n816_argframe_end puts the size in once the
** arguments are known. Nested calls nest frames.
*/
typedef struct ArgFrame { int Base; unsigned Id; } ArgFrame;
#define MAX_ARGFRAMES 32
static ArgFrame ArgFrames[MAX_ARGFRAMES];
static unsigned ArgFrameCount;
static unsigned ArgFrameNextId;

/* oocc (H2, plans/rvalue-addr.md): the function's temporaries, a frame of
** this kind opened at its entry, always ArgFrames[0] in a function: made
** below the first argument's slot with its size a placeholder, and that size
** put in at its exit (n816_leave), when every temporary is known. With none,
** the frame's code is taken out again, and the function is as it was.
*/
static unsigned TmpSize;        /* The bytes of temporaries made so far */
static void TmpRegionOpen (void);
static unsigned TmpRegionClose (void);



static const char* StackOperandPast (unsigned D, int Offs, int Past0)
/* D, and the placeholder of each open frame below cc65's offset Offs; of the
** function's frame of temporaries (ArgFrames[0]) if Past0 is 1, not if 0, and
** if -1 as Offs says (J1: AddrOffs)
*/
{
    static char Bufs[4][128];
    static unsigned Next;
    char* B = Bufs[Next++ & 3];
    unsigned I;
    int Len = sprintf (B, "%u", D);
    for (I = 0; I < ArgFrameCount; ++I) {
        int Past = (I == 0 && Past0 >= 0)? Past0 : Offs >= ArgFrames[I].Base;
        if (Past && Len < 110) {
            Len += sprintf (B + Len, "+__va%u", ArgFrames[I].Id);
        }
    }
    return B;
}



static const char* StackOperand (unsigned D, int Offs)
/* D, and the placeholder of each open frame below cc65's offset Offs */
{
    return StackOperandPast (D, Offs, -1);
}



static const char* SROffs (int Offs, unsigned Extra)
/* The stack-relative operand of cc65's offset Offs, plus Extra bytes */
{
    int D = Offs - StackPtr + 1 + (int) Extra;
    if (D < 1 || D > 255) {
        n816_todo ("a local more than 255 bytes from the stack pointer");
        D = 1;
    }
    return StackOperand ((unsigned) D, Offs);
}



static void ExtendChar (unsigned Flags)
/* Extend the char in A's low byte to 16 bits by its type */
{
    AddCodeLine ("and #$00FF");
    if ((Flags & CF_UNSIGNED) == 0) {
        AddCodeLine ("eor #$0080");
        AddCodeLine ("sec");
        AddCodeLine ("sbc #$0080");
    }
}



static void KeepChar (unsigned Flags)
/* After a char's 8-bit store: the primary, if kept, is the char as stored,
** extended (the 16-bit value in A may have carried past 8 bits).
*/
{
    if ((Flags & CF_NOKEEP) == 0) {
        ExtendChar (Flags);
    }
}



static void MoveS (int Bytes)
/* Move S by Bytes (down if negative), keeping A and X */
{
    unsigned N = (unsigned) (Bytes < 0? -Bytes : Bytes);
    if (N == 0) {
        return;
    }
    if (N <= 6 && (N & 1) == 0) {
        /* One PHY or PLY a word: Y is scratch */
        for (; N > 0; N -= 2) {
            AddCodeLine (Bytes < 0? "phy" : "ply");
        }
    } else {
        AddCodeLine ("tay");
        AddCodeLine ("tsc");
        if (Bytes < 0) {
            AddCodeLine ("sec");
            AddCodeLine ("sbc #$%04X", N);
        } else {
            AddCodeLine ("clc");
            AddCodeLine ("adc #$%04X", N);
        }
        AddCodeLine ("tcs");
        AddCodeLine ("tya");
    }
}



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



void n816_preamble (void)
/* The assembler file's preamble */
{
    AddTextLine (";");
    AddTextLine ("; File generated by cc65 (oocc) %s, native 65816 (spec/abi-65816.md)",
                 GetVersionAsString ());
    AddTextLine (";");
    AddTextLine ("\t.fopt\t\tcompiler,\"cc65 (oocc) %s\"", GetVersionAsString ());
    AddTextLine ("\t.setcpu\t\t\"65816\"");
    /* Smart mode follows REP and SEP, so immediates get their size; every
    ** function starts and ends with 16-bit registers (section 1).
    */
    AddTextLine ("\t.smart\t\ton");
    AddTextLine ("\t.a16");
    AddTextLine ("\t.i16");
    AddTextLine ("\t.autoimport\ton");
    AddTextLine ("\t.case\t\ton");
    AddTextLine ("\t.debuginfo\t%s", (DebugInfo != 0)? "on" : "off");
    AddTextLine ("\t.macpack\tlongbranch");
    /* The pseudo-registers, offsets from D (section 5) */
    AddTextLine ("r0\t= $00");
    AddTextLine ("r1\t= $04");
    AddTextLine ("r2\t= $08");
    AddTextLine ("r3\t= $0C");
    /* The callee-saved ones, for -O's PromoteSlots (plans/r0-loop.md): only
    ** where it may run, so that other output is as it was
    */
    if (IS_Get (&Optimize) && StepOn816 ("PromoteSlots")) {
        AddTextLine ("r4\t= $10");
        AddTextLine ("r5\t= $14");
        AddTextLine ("r6\t= $18");
        AddTextLine ("r7\t= $1C");
        N816HighRegs = 1;
    }
    /* The model guard (section 9.1): only the model's crt0 exports this, so a
    ** mix of models fails to link. Forced: ca65 drops an import nothing uses.
    */
    AddTextLine ("\t.forceimport\t__oocc_model_%s", DataModelLarge? "large" : "small");
}



void n816_enter (unsigned Flags attribute ((unused)),
                 unsigned ArgSize attribute ((unused)))
/* The function's entry: the first argument, if it came in A (and X), is
** pushed, so that it has a slot at cc65's offset 0 (function.c's offsets).
*/
{
    const FuncDesc* D = CurrentFunc->Desc;
    if (N816_FirstInRegister (D)) {
        if (N816_ArgSlot (D->SymTab->SymHead->Type) == 4) {
            AddCodeLine ("phx");
        }
        AddCodeLine ("pha");
    }
    TmpRegionOpen ();
}



void n816_leave (void)
/* The function's exit: drop the locals and the first argument's slot, keeping
** the result in A (and X), and return.
*/
{
    const FuncDesc* D = CurrentFunc->Desc;
    unsigned ToDrop = (unsigned) -StackPtr + TmpRegionClose ();
    if (N816_FirstInRegister (D)) {
        ToDrop += N816_ArgSlot (D->SymTab->SymHead->Type);
    }
    MoveS ((int) ToDrop);
    AddCodeLine ("rtl");
}



void n816_getimmed (unsigned Flags, uintptr_t Val, long Offs)
/* Load a constant into the primary register */
{
    if ((Flags & CF_CONST) != 0) {
        switch (Flags & CF_TYPEMASK) {
            case CF_CHAR:
                /* Held extended to 16 bits */
                if ((Flags & CF_UNSIGNED) != 0) {
                    Val &= 0xFF;
                } else {
                    Val = (uintptr_t) (long) (signed char) Val;
                }
                AddCodeLine ("lda #$%04X", (unsigned) (Val & 0xFFFF));
                break;
            case CF_INT:
                AddCodeLine ("lda #$%04X", (unsigned) (Val & 0xFFFF));
                break;
            case CF_LONG:
                AddCodeLine ("ldx #$%04X", (unsigned) ((Val >> 16) & 0xFFFF));
                AddCodeLine ("lda #$%04X", (unsigned) (Val & 0xFFFF));
                break;
            default:
                n816_todo ("a constant of this type");
                break;
        }
    } else {
        const char* L = GetLabelName (Flags, Val, Offs);
        if ((Flags & CF_TYPEMASK) == CF_LONG) {
            /* 24 bits: a function's address (or an address made a long):
            ** A the low 16, X the bank (section 4). With CF_OBJBANK, an
            ** offset that pointer arithmetic folded outside the object, the
            ** bank is the object's, ^sym without the offset (the upstream
            ** fixes, review F1), as a variable index's is: an object never
            ** crosses a bank (spec/abi-65816.md 9.3). Otherwise, an offset
            ** within the object or an integer's (an address made a long with
            ** a number added), the 24-bit sum's. GetLabelName's buffer is
            ** static: each name is used before the next.
            */
            if ((Flags & CF_OBJBANK) != 0 && Offs != 0) {
                AddCodeLine ("ldx #^(%s)", GetLabelName (Flags, Val, 0));
            } else {
                AddCodeLine ("ldx #^(%s)", L);
            }
            AddCodeLine ("lda #.loword(%s)", GetLabelName (Flags, Val, Offs));
        } else if (Offs < 0 || (Flags & CF_OBJBANK) != 0) {
            /* A data address with an offset outside its object (undefined
            ** in C, but what a wrapped constant index folds to: expr.c's
            ** WrapAddrOffs): its low 16 bits, as a variable index reaches.
            ** ld65 refuses an immediate word below 0 or past $FFFF; within
            ** them .loword changes nothing.
            */
            AddCodeLine ("lda #.loword(%s)", L);
        } else {
            /* A data address: bank 0, 16 bits (section 2) */
            AddCodeLine ("lda #%s", L);
        }
    }
}



void n816_getlocal (unsigned Flags, int Offs)
/* Load a local (an auto variable or an argument) into the primary */
{
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:
            AddCodeLine ("lda %s,s", SROffs (Offs, 0));
            ExtendChar (Flags);
            break;
        case CF_INT:
            AddCodeLine ("lda %s,s", SROffs (Offs, 0));
            break;
        case CF_LONG:
            AddCodeLine ("lda %s,s", SROffs (Offs, 2));
            AddCodeLine ("tax");
            AddCodeLine ("lda %s,s", SROffs (Offs, 0));
            if (Flags & CF_TEST) {
                AddCodeLine ("ora %s,s", SROffs (Offs, 2));
            }
            break;
        default:
            n816_todo ("a local of this type");
            break;
    }
}



void n816_putlocal (unsigned Flags, int Offs, long Val)
/* Store the primary (or a constant) into a local, keeping the primary */
{
    if ((Flags & CF_CONST) != 0) {
        n816_getimmed (Flags, (uintptr_t) Val, 0);
    }
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:
            AddCodeLine ("sep #$20");
            AddCodeLine ("sta %s,s", SROffs (Offs, 0));
            AddCodeLine ("rep #$20");
            KeepChar (Flags);
            break;
        case CF_INT:
            AddCodeLine ("sta %s,s", SROffs (Offs, 0));
            break;
        case CF_LONG:
            AddCodeLine ("sta %s,s", SROffs (Offs, 0));
            AddCodeLine ("tay");
            AddCodeLine ("txa");
            AddCodeLine ("sta %s,s", SROffs (Offs, 2));
            AddCodeLine ("tya");
            break;
        default:
            n816_todo ("a local of this type");
            break;
    }
}



void n816_push (unsigned Flags, unsigned long Val)
/* Push the primary, or a constant, and count it in StackPtr */
{
    unsigned Size = PushSize (Flags);
    if ((Flags & CF_CONST) != 0 && Size != 1) {
        if (Size == 4) {
            AddCodeLine ("pea $%04X", (unsigned) ((Val >> 16) & 0xFFFF));
        }
        AddCodeLine ("pea $%04X", (unsigned) (Val & 0xFFFF));
    } else {
        if ((Flags & CF_CONST) != 0) {
            n816_getimmed (Flags, Val, 0);
        }
        switch (Size) {
            case 1:
                AddCodeLine ("sep #$20");
                AddCodeLine ("pha");
                AddCodeLine ("rep #$20");
                break;
            case 4:
                AddCodeLine ("phx");
                /* FALLTHROUGH */
            default:
                AddCodeLine ("pha");
                break;
        }
    }
    StackPtr -= (int) Size;
}



void n816_pullfirst (unsigned Slot)
/* Pull a call's first argument, stored at the top of its argument frame, into
** A (and X) before the JSL (expr.c's FunctionArgList816).
*/
{
    AddCodeLine ("pla");
    if (Slot == 4) {
        AddCodeLine ("plx");
    }
    StackPtr += (int) Slot;
}



void n816_call (unsigned Flags attribute ((unused)), const char* Label,
                unsigned ArgSize)
/* Call a function by JSL; the first argument is in A (and X), ArgSize bytes of
** the others on the stack, which the caller pops after the call (section 3).
*/
{
    AddCodeLine ("jsl f:_%s", Label);
    MoveS ((int) ArgSize);
    StackPtr += (int) ArgSize;
}



void n816_space (int Space)
/* Make (or drop, if negative) space on the stack, keeping A and X */
{
    MoveS (-Space);
}



void n816_drop (unsigned Space)
/* Drop space on the stack, keeping A and X */
{
    MoveS ((int) Space);
}



/*****************************************************************************/
/*                       C1(b): operands and operators                       */
/*****************************************************************************/



static int IsFarAbs (unsigned Flags)
/* True for a numeric address in the large data model: reached by f: (long),
** as its bank is its own, not DBR's (spec/abi-65816.md 9.4)
*/
{
    return DataModelLarge && (Flags & CF_ADDRMASK) == CF_ABSOLUTE;
}



static const char* AbsName (unsigned Flags, uintptr_t Label, long Offs)
/* A global's or static's operand, forced absolute ("a:"): a numeric address
** below $100 would otherwise assemble as direct page, which is D-relative.
** In the large data model a numeric address is long ("f:", IsFarAbs): only
** LDA, STA and the ALU insns take it, never LDX, STX, INC or DEC.
*/
{
    static char Buf[256];
    if (IsFarAbs (Flags)) {
        snprintf (Buf, sizeof (Buf), "f:$%06lX", (unsigned long) (Label + Offs) & 0xFFFFFFUL);
    } else {
        snprintf (Buf, sizeof (Buf), "a:%s", GetLabelName (Flags, Label, Offs));
    }
    return Buf;
}



static int IsForcedChar (unsigned Flags)
/* True if the primary is a char that may have junk in A's high byte */
{
    return (Flags & (CF_TYPEMASK | CF_FORCECHAR)) == (CF_CHAR | CF_FORCECHAR);
}



static void Extend (unsigned Flags)
/* Make a forced char in A a proper 16-bit value */
{
    if (IsForcedChar (Flags)) {
        ExtendChar (Flags);
    }
}



static int IsL (unsigned Flags)
/* True for a long operation */
{
    return (Flags & CF_TYPEMASK) == CF_LONG;
}



static int PtrLow (unsigned Flags)
/* C4(e): a data pointer's arithmetic on its low word only (CF_PTRLOW, the
** large data model): the integer operand is 16 bits, and the bank is kept
*/
{
    return DataModelLarge && IsL (Flags) && (Flags & CF_PTRLOW) != 0;
}



static void PtrLowConst (unsigned long Val, int Sub)
/* C4(e): A (a pointer's low word) += Val, or -=; X, the bank, kept. CLC or
** SEC as any add or subtraction has it, so C after is the ADC's or SBC's, not
** one left from before (codeopt816.c's steps see C made here, not live).
*/
{
    unsigned V = (unsigned) (Val & 0xFFFF);
    if (V == 0) {
        return;
    }
    AddCodeLine (Sub? "sec" : "clc");
    AddCodeLine (Sub? "sbc #$%04X" : "adc #$%04X", V);
}



typedef enum { REL_EQ, REL_NE, REL_LT, REL_LE, REL_GT, REL_GE } rel_t;

/* The 32-bit operations, at the end */
static void LongArith (unsigned Flags, unsigned long Val, const char* First, const char* Insn);
static void LongShift (unsigned Flags, unsigned long Val, int Left);
static void LongHelper (unsigned Flags, unsigned long Val, const char* Name);
static void LongNeg (void);
static void LongCom (void);
static void LongBneg (void);
static void LongCompare (unsigned Flags, unsigned long Val, rel_t Rel);
static void LongIncDec (unsigned long Val, int Dec);
static void LongOpEq (unsigned Flags, unsigned long Val, int Sub);
static void Bool (unsigned LTrue);



static unsigned ConstWord (unsigned Flags, unsigned long Val)
/* A constant operand as the 16-bit value it has as an int */
{
    if ((Flags & CF_TYPEMASK) == CF_CHAR) {
        if (Flags & CF_UNSIGNED) {
            return (unsigned) (Val & 0xFF);
        }
        return (unsigned) ((long) (signed char) Val) & 0xFFFF;
    }
    return (unsigned) (Val & 0xFFFF);
}



static void PopTOS (unsigned Flags)
/* Pull the top of the stack, pushed with these flags, into A (and X), as a
** proper 16-bit value, and count it off StackPtr.
*/
{
    unsigned Size = PushSize (Flags);
    switch (Size) {
        case 1:
            AddCodeLine ("sep #$20");
            AddCodeLine ("pla");
            AddCodeLine ("rep #$20");
            ExtendChar (Flags);
            break;
        case 4:
            AddCodeLine ("pla");
            AddCodeLine ("plx");
            break;
        default:
            AddCodeLine ("pla");
            break;
    }
    StackPtr += (int) Size;
}



static const char* Operands (unsigned Flags, unsigned long Val)
/* Set up a 16-bit binary operation: the left operand in A, and return the
** right one as an operand: "#$nnnn" for a constant, else "r0". Without
** CF_CONST the left is on the stack, the right in the primary; with it, the
** left is in the primary.
*/
{
    static char Buf[16];
    Extend (Flags);
    if (Flags & CF_CONST) {
        sprintf (Buf, "#$%04X", ConstWord (Flags, Val));
        return Buf;
    }
    AddCodeLine ("sta r0");
    PopTOS (Flags);
    return "r0";
}



static int HighWordZero (void)
/* True if X is known to be 0 here: the last insn emitted is LDX #$0000 (as
** n816_reglong makes an unsigned value long) and no label waits for the next
** one, so no other path reaches here.
*/
{
    unsigned Count = CS_GetEntryCount (CS->Code);
    const CodeEntry* E;
    if (Count == 0 || CS_HavePendingLabel (CS->Code)) {
        return 0;
    }
    E = CS_GetEntry (CS->Code, Count - 1);
    return E->OPC == OP65_LDX && CE_IsKnownImm (E, 0);
}



static int OnStack (unsigned Flags, const char* First, const char* Insn)
/* Primary = TOS Insn Primary for a commutative Insn (adc, and, ora, eor),
** the top of the stack used where it is and then dropped (C3(b)): it was
** pulled into A with the primary in r0. Only for an int or a long pushed as
** one; returns 0, having done nothing, otherwise.
*/
{
    unsigned Size;
    if (Flags & CF_CONST) {
        return 0;
    }
    Size = PushSize (Flags);
    if (IsL (Flags)? Size != 4 : Size != 2) {
        return 0;
    }
    /* No Extend: a forced char, the one it acts on, is pushed as one byte,
    ** and turned away above
    */
    if (Size == 4 && First == 0 && HighWordZero ()) {
        /* C3(e): the primary's high word is 0 (a byte or an unsigned int made
        ** long), so the result's is the operand's own, or 0 for an AND
        */
        AddCodeLine ("%s 1,s", Insn);
        if (strcmp (Insn, "and") == 0) {
            AddCodeLine ("ply");
            AddCodeLine ("ply");        /* X, 0, kept */
        } else {
            AddCodeLine ("plx");
            AddCodeLine ("plx");        /* the operand's high word into X */
        }
        StackPtr += 4;
        return 1;
    }
    if (First) {
        AddCodeLine ("%s", First);
    }
    AddCodeLine ("%s 1,s", Insn);
    if (Size == 4) {
        /* TAY, TXA, TAX and TYA leave C, the carry between the words */
        AddCodeLine ("tay");
        AddCodeLine ("txa");
        AddCodeLine ("%s 3,s", Insn);
        AddCodeLine ("tax");
        AddCodeLine ("tya");
        AddCodeLine ("ply");
    }
    AddCodeLine ("ply");            /* the operand dropped; A and X kept */
    StackPtr += (int) Size;
    return 1;
}



void n816_add (unsigned Flags, unsigned long Val)
/* Primary = TOS + Primary, or Primary + Val for a constant */
{
    if (PtrLow (Flags)) {
        /* C4(e): Val, or the 16-bit index in A, added to the pointer's low
        ** word; the pointer's bank is X, or the pushed one's high word
        */
        if (Flags & CF_CONST) {
            PtrLowConst (Val, 0);
        } else {
            AddCodeLine ("clc");
            AddCodeLine ("adc 1,s");
            AddCodeLine ("ply");
            AddCodeLine ("plx");
            StackPtr += 4;
        }
        return;
    }
    if (OnStack (Flags, "clc", "adc")) {
        return;
    }
    if (IsL (Flags)) {
        LongArith (Flags, Val, "clc", "adc");
    } else {
        const char* Op = Operands (Flags, Val);
        AddCodeLine ("clc");
        AddCodeLine ("adc %s", Op);
    }
}



void n816_sub (unsigned Flags, unsigned long Val)
/* Primary = TOS - Primary, or Primary - Val for a constant */
{
    if (PtrLow (Flags)) {
        /* C4(e): Val, or the 16-bit index in A, from the pointer's low word */
        if (Flags & CF_CONST) {
            PtrLowConst (Val, 1);
        } else {
            AddCodeLine ("sta r0");
            AddCodeLine ("pla");
            AddCodeLine ("sec");
            AddCodeLine ("sbc r0");
            AddCodeLine ("plx");
            StackPtr += 4;
        }
        return;
    }
    if (IsL (Flags)) {
        LongArith (Flags, Val, "sec", "sbc");
    } else {
        const char* Op = Operands (Flags, Val);
        AddCodeLine ("sec");
        AddCodeLine ("sbc %s", Op);
    }
}



static void LongLogicConst (unsigned long Val, const char* Insn)
/* A/X = A/X Insn Val (and, ora, eor), each word only as it needs (C3(b)):
** a word ANDed with $FFFF or ORed or XORed with 0 is left as it is, one
** ANDed with 0 is 0, and one ORed with $FFFF is $FFFF.
*/
{
    unsigned Lo = (unsigned) (Val & 0xFFFF);
    unsigned Hi = (unsigned) ((Val >> 16) & 0xFFFF);
    int And = strcmp (Insn, "and") == 0;
    int Ora = strcmp (Insn, "ora") == 0;

    if (And && Lo == 0) {
        AddCodeLine ("lda #$0000");
    } else if (Ora && Lo == 0xFFFF) {
        AddCodeLine ("lda #$FFFF");
    } else if (And? Lo != 0xFFFF : Lo != 0) {
        AddCodeLine ("%s #$%04X", Insn, Lo);
    }
    if (And && Hi == 0) {
        AddCodeLine ("ldx #$0000");
    } else if (Ora && Hi == 0xFFFF) {
        AddCodeLine ("ldx #$FFFF");
    } else if (And? Hi != 0xFFFF : Hi != 0) {
        AddCodeLine ("tay");
        AddCodeLine ("txa");
        AddCodeLine ("%s #$%04X", Insn, Hi);
        AddCodeLine ("tax");
        AddCodeLine ("tya");
    }
}



static void Logic (unsigned Flags, unsigned long Val, const char* Insn)
/* Primary = TOS op Primary, or Primary op Val: and, or, eor */
{
    if (OnStack (Flags, 0, Insn)) {
        return;
    }
    if (IsL (Flags) && (Flags & CF_CONST)) {
        LongLogicConst (Val, Insn);
    } else if (IsL (Flags)) {
        LongArith (Flags, Val, 0, Insn);
    } else {
        const char* Op = Operands (Flags, Val);
        AddCodeLine ("%s %s", Insn, Op);
    }
}

void n816_and (unsigned Flags, unsigned long Val) { Logic (Flags, Val, "and"); }
void n816_or  (unsigned Flags, unsigned long Val) { Logic (Flags, Val, "ora"); }
void n816_xor (unsigned Flags, unsigned long Val) { Logic (Flags, Val, "eor"); }



static int Log2 (unsigned long Val, unsigned Flags)
/* k if Val is 2^k, 0 < k < the operation's width (16 or 32), else -1 */
{
    int K;
    int Bits = IsL (Flags)? 32 : 16;
    for (K = 1; K < Bits; ++K) {
        if (Val == (1UL << K)) {
            return K;
        }
    }
    return -1;
}



static void ShiftConst (const char* Insn, unsigned Count, int Arith)
/* Shift A by a constant count; an arithmetic right shift keeps the sign */
{
    if (Count > 15) {
        Count = Arith? 15 : 16;
    }
    while (Count--) {
        if (Arith) {
            AddCodeLine ("cmp #$8000");     /* C = the sign */
        }
        AddCodeLine ("%s a", Insn);
    }
}



static void Shift (unsigned Flags, unsigned long Val, int Left)
/* Primary = TOS shifted by Primary, or Primary shifted by Val */
{
    int Arith = !Left && (Flags & CF_UNSIGNED) == 0;
    const char* Insn = Left? "asl" : (Arith? "ror" : "lsr");
    if (IsL (Flags)) {
        LongShift (Flags, Val, Left);
        return;
    }
    Extend (Flags);
    if (Flags & CF_CONST) {
        ShiftConst (Insn, (unsigned) Val, Arith);
    } else {
        unsigned L = GetLocalLabel (), Done = GetLocalLabel ();
        (void) Operands (Flags, Val);           /* the count in r0 */
        AddCodeLine ("ldy r0");
        AddCodeLine ("beq %s", LocalLabelName (Done));
        g_defcodelabel (L);
        if (Arith) {
            AddCodeLine ("cmp #$8000");
        }
        AddCodeLine ("%s a", Insn);
        AddCodeLine ("dey");
        AddCodeLine ("bne %s", LocalLabelName (L));
        g_defcodelabel (Done);
    }
}

void n816_asl (unsigned Flags, unsigned long Val) { Shift (Flags, Val, 1); }
void n816_asr (unsigned Flags, unsigned long Val) { Shift (Flags, Val, 0); }



static void Helper (unsigned Flags, unsigned long Val, const char* Name)
/* Primary = a runtime helper's result, the left operand in A and the right in
** r0 (test/oocc/run816/rt816.s)
*/
{
    if (Flags & CF_CONST) {
        Extend (Flags);
        AddCodeLine ("ldy #$%04X", ConstWord (Flags, Val));
        AddCodeLine ("sty r0");
    } else {
        (void) Operands (Flags, Val);
    }
    AddCodeLine ("jsl f:%s", Name);
}



void n816_mul (unsigned Flags, unsigned long Val)
/* Primary = TOS * Primary, or Primary * Val */
{
    int K = Log2 (Val, Flags);
    if (IsL (Flags)) {
        if ((Flags & CF_CONST) && K > 0) {
            LongShift (Flags, (unsigned long) K, 1);
        } else {
            LongHelper (Flags, Val, "n816_mul32");
        }
        return;
    }
    if ((Flags & CF_CONST) && K > 0) {
        Extend (Flags);
        ShiftConst ("asl", (unsigned) K, 0);
    } else {
        Helper (Flags, Val, "n816_mul16");
    }
}



void n816_div (unsigned Flags, unsigned long Val)
/* Primary = TOS / Primary, or Primary / Val; C's division, toward zero */
{
    int K = Log2 (Val, Flags);
    if (IsL (Flags)) {
        if ((Flags & CF_CONST) && K > 0 && (Flags & CF_UNSIGNED)) {
            LongShift (Flags, (unsigned long) K, 0);
        } else {
            LongHelper (Flags, Val, (Flags & CF_UNSIGNED)? "n816_udiv32" : "n816_sdiv32");
        }
        return;
    }
    if ((Flags & CF_CONST) && K > 0) {
        Extend (Flags);
        if ((Flags & CF_UNSIGNED) == 0) {
            /* A negative dividend is biased by 2^K - 1 to round toward 0 */
            unsigned L = GetLocalLabel ();
            AddCodeLine ("cmp #$8000");
            AddCodeLine ("bcc %s", LocalLabelName (L));
            AddCodeLine ("adc #$%04X", (1U << K) - 2);    /* C is set: +1 */
            g_defcodelabel (L);
        }
        ShiftConst ((Flags & CF_UNSIGNED)? "lsr" : "ror", (unsigned) K,
                    (Flags & CF_UNSIGNED) == 0);
    } else {
        Helper (Flags, Val, (Flags & CF_UNSIGNED)? "n816_udiv16" : "n816_sdiv16");
    }
}



void n816_mod (unsigned Flags, unsigned long Val)
/* Primary = TOS % Primary, or Primary % Val */
{
    if (IsL (Flags)) {
        LongHelper (Flags, Val, (Flags & CF_UNSIGNED)? "n816_umod32" : "n816_smod32");
    } else {
        Helper (Flags, Val, (Flags & CF_UNSIGNED)? "n816_umod16" : "n816_smod16");
    }
}



void n816_neg (unsigned Flags)
/* Primary = -Primary */
{
    if (IsL (Flags)) {
        LongNeg ();
    } else {
        Extend (Flags);
        AddCodeLine ("eor #$FFFF");
        AddCodeLine ("inc a");
    }
}



void n816_com (unsigned Flags)
/* Primary = ~Primary */
{
    if (IsL (Flags)) {
        LongCom ();
    } else {
        Extend (Flags);
        AddCodeLine ("eor #$FFFF");
    }
}



static void Bool (unsigned LTrue)
/* Falling in here is false: A = 0; at LTrue, A = 1. Z follows A. */
{
    unsigned Done = GetLocalLabel ();
    AddCodeLine ("lda #$0000");
    AddCodeLine ("bra %s", LocalLabelName (Done));
    g_defcodelabel (LTrue);
    AddCodeLine ("lda #$0001");
    g_defcodelabel (Done);
}



void n816_bneg (unsigned Flags)
/* Primary = !Primary */
{
    unsigned LTrue = GetLocalLabel ();
    if (IsL (Flags)) {
        LongBneg ();
        return;
    }
    Extend (Flags);
    AddCodeLine ("cmp #$0000");
    AddCodeLine ("beq %s", LocalLabelName (LTrue));
    Bool (LTrue);
}



static void Compare (unsigned Flags, unsigned long Val, rel_t Rel)
/* Primary = (TOS rel Primary), or (Primary rel Val), as 0 or 1 */
{
    unsigned LTrue = GetLocalLabel ();
    unsigned LFalse = GetLocalLabel ();
    const char* Op;
    if (IsL (Flags)) {
        LongCompare (Flags, Val, Rel);
        return;
    }
    Op = Operands (Flags, Val);
    if (Rel == REL_EQ || Rel == REL_NE || (Flags & CF_UNSIGNED) != 0) {
        AddCodeLine ("cmp %s", Op);
        switch (Rel) {
            case REL_EQ: AddCodeLine ("beq %s", LocalLabelName (LTrue)); break;
            case REL_NE: AddCodeLine ("bne %s", LocalLabelName (LTrue)); break;
            case REL_LT: AddCodeLine ("bcc %s", LocalLabelName (LTrue)); break;
            case REL_GE: AddCodeLine ("bcs %s", LocalLabelName (LTrue)); break;
            case REL_GT:
                AddCodeLine ("beq %s", LocalLabelName (LFalse));
                AddCodeLine ("bcs %s", LocalLabelName (LTrue));
                break;
            case REL_LE:
                AddCodeLine ("beq %s", LocalLabelName (LTrue));
                AddCodeLine ("bcc %s", LocalLabelName (LTrue));
                break;
        }
    } else {
        /* Signed: N xor V after the subtraction is "less" */
        unsigned NoV = GetLocalLabel ();
        int TrueIfEq   = (Rel == REL_LE || Rel == REL_GE);
        int TrueIfLess = (Rel == REL_LT || Rel == REL_LE);
        AddCodeLine ("sec");
        AddCodeLine ("sbc %s", Op);
        AddCodeLine ("beq %s", LocalLabelName (TrueIfEq? LTrue : LFalse));
        AddCodeLine ("bvc %s", LocalLabelName (NoV));
        AddCodeLine ("eor #$8000");
        g_defcodelabel (NoV);
        AddCodeLine ("bmi %s", LocalLabelName (TrueIfLess? LTrue : LFalse));
        if (!TrueIfLess) {
            AddCodeLine ("bra %s", LocalLabelName (LTrue));
        }
    }
    g_defcodelabel (LFalse);
    Bool (LTrue);
}

void n816_eq (unsigned Flags, unsigned long Val) { Compare (Flags, Val, REL_EQ); }
void n816_ne (unsigned Flags, unsigned long Val) { Compare (Flags, Val, REL_NE); }
void n816_lt (unsigned Flags, unsigned long Val) { Compare (Flags, Val, REL_LT); }
void n816_le (unsigned Flags, unsigned long Val) { Compare (Flags, Val, REL_LE); }
void n816_gt (unsigned Flags, unsigned long Val) { Compare (Flags, Val, REL_GT); }
void n816_ge (unsigned Flags, unsigned long Val) { Compare (Flags, Val, REL_GE); }



void n816_cmp (unsigned Flags, unsigned long Val)
/* Compare the primary with Val, setting Z; the primary is kept */
{
    if (IsL (Flags)) {
        n816_todo ("a long immediate compare");
    } else {
        Extend (Flags);
        AddCodeLine ("cmp #$%04X", ConstWord (Flags, Val));
    }
}



void n816_test (unsigned Flags)
/* Set Z (and N) from the primary */
{
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:
            Extend (Flags);
            AddCodeLine ("cmp #$0000");
            break;
        case CF_INT:
            AddCodeLine ("cmp #$0000");
            break;
        case CF_LONG:
            AddCodeLine ("stx r0");
            AddCodeLine ("ora r0");
            break;
        default:
            n816_todo ("a test of this type");
            break;
    }
}



void n816_truejump (unsigned Label)
{
    AddCodeLine ("jne %s", LocalLabelName (Label));
}

void n816_falsejump (unsigned Label)
{
    AddCodeLine ("jeq %s", LocalLabelName (Label));
}

void n816_branch (unsigned Label)
{
    AddCodeLine ("bra %s", LocalLabelName (Label));
}



void n816_inc (unsigned Flags, unsigned long Val)
/* Primary += Val */
{
    if (PtrLow (Flags)) {
        PtrLowConst (Val, 0);
    } else if (IsL (Flags)) {
        LongIncDec (Val, 0);
    } else {
        Extend (Flags);
        if (ConstWord (CF_INT, Val) == 1) {
            AddCodeLine ("inc a");
        } else {
            AddCodeLine ("clc");
            AddCodeLine ("adc #$%04X", ConstWord (CF_INT, Val));
        }
    }
}



void n816_dec (unsigned Flags, unsigned long Val)
/* Primary -= Val */
{
    if (PtrLow (Flags)) {
        PtrLowConst (Val, 1);
    } else if (IsL (Flags)) {
        LongIncDec (Val, 1);
    } else {
        Extend (Flags);
        if (ConstWord (CF_INT, Val) == 1) {
            AddCodeLine ("dec a");
        } else {
            AddCodeLine ("sec");
            AddCodeLine ("sbc #$%04X", ConstWord (CF_INT, Val));
        }
    }
}



void n816_regint (unsigned From)
/* Make the primary an int: a forced char is extended; a long's low word is
** already in A.
*/
{
    Extend (From);
}



void n816_tosint (unsigned Flags)
/* Make the top of the stack an int */
{
    if (IsL (Flags)) {
        /* The high word goes: the low word is moved up over it */
        AddCodeLine ("tay");
        AddCodeLine ("pla");
        AddCodeLine ("sta 1,s");
        AddCodeLine ("tya");
        StackPtr += 2;
    }
}



void n816_save (unsigned Flags)
/* Copy the primary to the hold register, r3 */
{
    AddCodeLine ("sta r3");
    if ((Flags & CF_TYPEMASK) == CF_LONG) {
        AddCodeLine ("stx r3+2");
    }
}



void n816_restore (unsigned Flags)
/* Copy the hold register, r3, to the primary */
{
    if ((Flags & CF_TYPEMASK) == CF_LONG) {
        AddCodeLine ("ldx r3+2");
    }
    AddCodeLine ("lda r3");
}



void n816_swap (unsigned Flags)
/* Swap the primary and the top of the stack (both of these flags) */
{
    switch (PushSize (Flags)) {
        case 2:
            AddCodeLine ("tay");
            AddCodeLine ("pla");
            AddCodeLine ("phy");
            break;
        case 4:
            AddCodeLine ("sta r0");
            AddCodeLine ("stx r0+2");
            AddCodeLine ("pla");
            AddCodeLine ("plx");
            AddCodeLine ("ldy r0+2");
            AddCodeLine ("phy");
            AddCodeLine ("ldy r0");
            AddCodeLine ("phy");
            break;
        default:
            n816_todo ("a swap of chars pushed as chars");
            break;
    }
}



/*****************************************************************************/
/*                     C1(b): memory: statics and pointers                   */
/*****************************************************************************/



void n816_getstatic (unsigned Flags, uintptr_t Label, long Offs)
/* Load a global or static into the primary (absolute: DBR is 0) */
{
    const char* L = AbsName (Flags, Label, Offs);
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:
            AddCodeLine ("lda %s", L);
            ExtendChar (Flags);
            break;
        case CF_INT:
            AddCodeLine ("lda %s", L);
            break;
        case CF_LONG:
            if (IsFarAbs (Flags)) {
                AddCodeLine ("lda %s+2", L);
                AddCodeLine ("tax");
            } else {
                AddCodeLine ("ldx %s+2", L);
            }
            AddCodeLine ("lda %s", L);
            if (Flags & CF_TEST) {
                AddCodeLine ("ora %s+2", L);
            }
            break;
        default:
            n816_todo ("a global of this type");
            break;
    }
}



void n816_putstatic (unsigned Flags, uintptr_t Label, long Offs)
/* Store the primary into a global or static, keeping the primary */
{
    const char* L = AbsName (Flags, Label, Offs);
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:
            AddCodeLine ("sep #$20");
            AddCodeLine ("sta %s", L);
            AddCodeLine ("rep #$20");
            KeepChar (Flags);
            break;
        case CF_INT:
            AddCodeLine ("sta %s", L);
            break;
        case CF_LONG:
            AddCodeLine ("sta %s", L);
            if (IsFarAbs (Flags)) {
                AddCodeLine ("pha");
                AddCodeLine ("txa");
                AddCodeLine ("sta %s+2", L);
                AddCodeLine ("pla");
            } else {
                AddCodeLine ("stx %s+2", L);
            }
            break;
        default:
            n816_todo ("a global of this type");
            break;
    }
}



static void FarLoad (unsigned Offs)
/* C4(e): A = the word at r0's 24-bit pointer plus Offs: [r0] for Offs 0
** (no LDY: 3 cycles less), else [r0],y
*/
{
    if (Offs == 0) {
        AddCodeLine ("lda [r0]");
    } else {
        AddCodeLine ("ldy #$%04X", Offs);
        AddCodeLine ("lda [r0],y");
    }
}



static void FarGetind (unsigned Flags, unsigned Offs)
/* n816_getind in the large data model: the pointer (A/X) into r0, the object
** read by [r0],y ([r0] at offset 0)
*/
{
    AddCodeLine ("sta r0");
    AddCodeLine ("stx r0+2");
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:
            FarLoad (Offs);
            ExtendChar (Flags);
            break;
        case CF_INT:
            FarLoad (Offs);
            break;
        case CF_LONG:
            FarLoad ((Offs + 2) & 0xFFFF);
            AddCodeLine ("tax");
            FarLoad (Offs);
            if (Flags & CF_TEST) {
                AddCodeLine ("stx r1");
                AddCodeLine ("ora r1");
            }
            break;
        default:
            n816_todo ("an access of this type through a pointer");
            break;
    }
}



void n816_getind (unsigned Flags, unsigned Offs)
/* Load the object at the address in the primary, plus Offs: indexed by Y
** from Offs (C3(b)), as the data is in bank 0 with DBR 0 (it was stored to
** r0 and read by (r0),y, twice the cycles)
*/
{
    if (DataModelLarge && (Flags & CF_DATABANK) == 0) {
        FarGetind (Flags, Offs);
        return;
    }
    /* C4(e): in the large data model with CF_DATABANK, the address is in the
    ** data bank, so its low 16 bits in Y reach it through DBR as here
    */
    AddCodeLine ("tay");
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:
            AddCodeLine ("lda a:$%04X,y", Offs);
            ExtendChar (Flags);
            break;
        case CF_INT:
            AddCodeLine ("lda a:$%04X,y", Offs);
            break;
        case CF_LONG:
            AddCodeLine ("ldx a:$%04X,y", (Offs + 2) & 0xFFFF);
            AddCodeLine ("lda a:$%04X,y", Offs);
            if (Flags & CF_TEST) {
                AddCodeLine ("stx r1");
                AddCodeLine ("ora r1");
            }
            break;
        default:
            n816_todo ("an access of this type through a pointer");
            break;
    }
}



static void FarPutind (unsigned Flags, unsigned Offs)
/* n816_putind in the large data model: the address (4 bytes) pulled into r0,
** the primary stored by [r0],y ([r0] at offset 0) and kept
*/
{
    AddCodeLine ("tay");
    AddCodeLine ("pla");
    AddCodeLine ("sta r0");
    AddCodeLine ("pla");
    AddCodeLine ("sta r0+2");
    AddCodeLine ("tya");
    /* C4(e): [r0] at offset 0, no LDY */
    if (Offs != 0) {
        AddCodeLine ("ldy #$%04X", Offs);
    }
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:
            AddCodeLine ("sep #$20");
            AddCodeLine (Offs? "sta [r0],y" : "sta [r0]");
            AddCodeLine ("rep #$20");
            KeepChar (Flags);
            break;
        case CF_INT:
            AddCodeLine (Offs? "sta [r0],y" : "sta [r0]");
            break;
        case CF_LONG:
            AddCodeLine (Offs? "sta [r0],y" : "sta [r0]");
            AddCodeLine ("pha");
            AddCodeLine ("txa");
            AddCodeLine ("ldy #$%04X", (Offs + 2) & 0xFFFF);
            AddCodeLine ("sta [r0],y");
            AddCodeLine ("pla");
            break;
        default:
            n816_todo ("a store of this type through a pointer");
            break;
    }
    StackPtr += 4;
}



void n816_putind (unsigned Flags, unsigned Offs)
/* Store the primary at the address on the top of the stack, plus Offs; pop
** the address. The primary is kept.
*/
{
    if (DataModelLarge && (Flags & CF_DATABANK) == 0) {
        FarPutind (Flags, Offs);
        return;
    }
    /* C4(e): in the large data model with CF_DATABANK, the address pushed is
    ** in the data bank, so its low word at 1,s reaches it through DBR as here
    ** ((n,s),y takes its bank from DBR); its high word is dropped below
    */
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:
            AddCodeLine ("ldy #$%04X", Offs);
            AddCodeLine ("sep #$20");
            AddCodeLine ("sta (1,s),y");
            AddCodeLine ("rep #$20");
            KeepChar (Flags);
            break;
        case CF_INT:
            AddCodeLine ("ldy #$%04X", Offs);
            AddCodeLine ("sta (1,s),y");
            break;
        case CF_LONG:
            AddCodeLine ("ldy #$%04X", Offs);
            AddCodeLine ("sta (1,s),y");
            AddCodeLine ("pha");
            AddCodeLine ("txa");
            AddCodeLine ("ldy #$%04X", Offs + 2);
            AddCodeLine ("sta (3,s),y");
            AddCodeLine ("pla");
            break;
        default:
            n816_todo ("a store of this type through a pointer");
            break;
    }
    AddCodeLine ("ply");
    StackPtr += 2;
    if (DataModelLarge) {
        AddCodeLine ("ply");
        StackPtr += 2;
    }
}



static const char* AddrOffs (unsigned Flags, int Offs)
/* The distance from S of a local at cc65's offset Offs: its address is S plus
** this, any size (no 255 limit: it is added, not an operand). Past the
** function's frame of temporaries if it is an argument's, as CF_STACKARG or
** CF_STACKLOCAL says (J1: a local's address with a constant folded in may be
** any offset, its end 0, the first argument's); with neither, as Offs says.
*/
{
    int Past0 = (Flags & CF_STACKARG) != 0? 1 : (Flags & CF_STACKLOCAL) != 0? 0 : -1;
    return StackOperandPast ((unsigned) (Offs - StackPtr + 1) & 0xFFFF, Offs, Past0);
}



static unsigned AddrOffsHigh (int Offs)
/* The high word of the distance from S of cc65's offset Offs, as a long: 0
** for a local, but the front end folds a constant added to a local's address
** made a long into Offs ((long) &x + 0x20000L)
*/
{
    return (unsigned) (((long) Offs - StackPtr + 1) >> 16) & 0xFFFF;
}



static int InFrame (int Offs)
/* True if cc65's offset Offs is within the current function's frame: a
** local's (from StackPtr) or an argument's (below ParamSize and the return
** address: function.c's offsets). Out of it, Offs has a constant folded into
** it ((long) &x + 0x8000L), and S plus it may carry into the bank.
*/
{
    return CurrentFunc != 0 && Offs >= StackPtr &&
           Offs < (int) CurrentFunc->Desc->ParamSize + 3;
}



void n816_leasp (unsigned Flags, int Offs)
/* The primary = the address of a local (the stack is in bank 0; in the large
** data model the bank, 0, is in X, or what a constant folded into Offs makes
** of it)
*/
{
    unsigned Hi = AddrOffsHigh (Offs);
    AddCodeLine ("tsc");
    AddCodeLine ("clc");
    AddCodeLine ("adc #%s", AddrOffs (Flags, Offs));
    if (DataModelLarge) {
        if (InFrame (Offs)) {
            /* S and a local's or an argument's offset: within bank 0, no
            ** carry
            */
            AddCodeLine ("ldx #$0000");
        } else {
            AddCodeLine ("tay");
            AddCodeLine ("lda #$%04X", Hi);
            AddCodeLine ("adc #$0000");
            AddCodeLine ("tax");
            AddCodeLine ("tya");
        }
    }
}



void n816_addaddr_local (unsigned Flags, int Offs)
/* Primary += the address of a local (in the large data model the primary is
** a long, and the address is S plus Offs as a long: AddrOffsHigh)
*/
{
    if (PtrLow (Flags)) {
        /* C4(e): a 16-bit index into a local object, in bank 0 (9.3) */
        AddCodeLine ("sta r0");
        AddCodeLine ("tsc");
        AddCodeLine ("clc");
        AddCodeLine ("adc #%s", AddrOffs (Flags, Offs));
        AddCodeLine ("clc");
        AddCodeLine ("adc r0");
        AddCodeLine ("ldx #$0000");
        return;
    }
    if (DataModelLarge) {
        AddCodeLine ("sta r0");
        AddCodeLine ("stx r0+2");
        AddCodeLine ("tsc");
        AddCodeLine ("clc");
        AddCodeLine ("adc #%s", AddrOffs (Flags, Offs));
        AddCodeLine ("tay");
        AddCodeLine ("lda #$%04X", AddrOffsHigh (Offs));
        AddCodeLine ("adc r0+2");
        AddCodeLine ("tax");
        AddCodeLine ("tya");
        AddCodeLine ("clc");
        AddCodeLine ("adc r0");
        AddCodeLine ("tay");
        AddCodeLine ("txa");
        AddCodeLine ("adc #$0000");
        AddCodeLine ("tax");
        AddCodeLine ("tya");
        return;
    }
    AddCodeLine ("sta r0");
    AddCodeLine ("tsc");
    AddCodeLine ("clc");
    AddCodeLine ("adc #%s", AddrOffs (Flags, Offs));
    AddCodeLine ("clc");
    AddCodeLine ("adc r0");
}



void n816_addaddr_static (unsigned Flags, uintptr_t Label, long Offs)
/* Primary += the address of a global or static (in the large data model the
** primary is a long, and the address's bank is the data bank, ^sym)
*/
{
    const char* L = GetLabelName (Flags, Label, Offs);
    if (DataModelLarge && (Flags & CF_DATABANK)) {
        /* C4(e): an int offset, in 16 bits, into a static object (expr.c's
        ** subscript of a static by name): its address's low word added, the
        ** bank the object's, ^sym without the offset (an object never
        ** crosses a bank: spec/abi-65816.md 9.3). X is set first, so that
        ** clc, adc, tay stay together for TableIndex (codeopt816.c).
        ** GetLabelName's buffer is static: each name is used before the next.
        */
        AddCodeLine ("ldx #^(%s)", GetLabelName (Flags, Label, 0));
        AddCodeLine ("clc");
        AddCodeLine ("adc #.loword(%s)", GetLabelName (Flags, Label, Offs));
        return;
    }
    if (DataModelLarge) {
        AddCodeLine ("clc");
        AddCodeLine ("adc #.loword(%s)", L);
        AddCodeLine ("tay");
        AddCodeLine ("txa");
        AddCodeLine ("adc #^(%s)", L);
        AddCodeLine ("tax");
        AddCodeLine ("tya");
        return;
    }
    AddCodeLine ("clc");
    /* an offset outside the object: its low 16 bits, as n816_getimmed */
    AddCodeLine (Offs < 0 || (Flags & CF_OBJBANK) != 0? "adc #.loword(%s)" : "adc #%s", L);
}



void n816_addlocal (unsigned Flags, int Offs)
/* Primary += a local's value */
{
    if (IsL (Flags)) {
        /* expr.c adds only a char variable this way */
        n816_todo ("a long variable added in place");
        return;
    }
    if ((Flags & CF_TYPEMASK) == CF_CHAR) {
        AddCodeLine ("sta r0");
        n816_getlocal (Flags & ~CF_TEST, Offs);
        AddCodeLine ("clc");
        AddCodeLine ("adc r0");
    } else {
        AddCodeLine ("clc");
        AddCodeLine ("adc %s,s", SROffs (Offs, 0));
    }
}



void n816_addstatic (unsigned Flags, uintptr_t Label, long Offs)
/* Primary += a global's or static's value */
{
    if (IsL (Flags)) {
        /* expr.c adds only a char variable this way */
        n816_todo ("a long variable added in place");
        return;
    }
    if ((Flags & CF_TYPEMASK) == CF_CHAR) {
        AddCodeLine ("sta r0");
        n816_getstatic (Flags & ~CF_TEST, Label, Offs);
        AddCodeLine ("clc");
        AddCodeLine ("adc r0");
    } else {
        AddCodeLine ("clc");
        AddCodeLine ("adc %s", AbsName (Flags, Label, Offs));
    }
}



static void OpEq (unsigned Flags, unsigned long Val, int Sub)
/* With the variable's value in A (and X) and the right operand in r0 (or
** Val), do the addition or subtraction, leaving the result in A (and X).
*/
{
    if (IsL (Flags)) {
        LongOpEq (Flags, Val, Sub);
        return;
    }
    if (Sub) {
        AddCodeLine ("sec");
        if (Flags & CF_CONST) {
            AddCodeLine ("sbc #$%04X", ConstWord (Flags, Val));
        } else {
            AddCodeLine ("sbc r0");
        }
    } else {
        AddCodeLine ("clc");
        if (Flags & CF_CONST) {
            AddCodeLine ("adc #$%04X", ConstWord (Flags, Val));
        } else {
            AddCodeLine ("adc r0");
        }
    }
}



static int LongStep (unsigned Flags, unsigned long Val, int Sub,
                     const char* Lo, const char* Hi)
/* C3(e): a long variable, its words' operands Lo and Hi, stepped by 1 (n--,
** i++: DoInc and DoDec) when the result isn't wanted, the old value having
** been tested already if it was: the high word is changed only on a borrow
** from or carry into it. Returns 0, having done nothing, for any other
** operation (a compound assignment's is never CF_NOKEEP). A and X are left
** undefined.
*/
{
    unsigned L;
    if (!IsL (Flags) || Val != 1 ||
        (Flags & (CF_CONST | CF_NOKEEP | CF_TEST)) != (CF_CONST | CF_NOKEEP)) {
        return 0;
    }
    L = GetLocalLabel ();
    AddCodeLine ("lda %s", Lo);
    if (Sub) {
        /* The low word 0 before is the borrow; then it is 0 again in A */
        AddCodeLine ("bne %s", LocalLabelName (L));
        AddCodeLine ("lda %s", Hi);
        AddCodeLine ("dec a");
        AddCodeLine ("sta %s", Hi);
        AddCodeLine ("lda #$0000");
        g_defcodelabel (L);
        AddCodeLine ("dec a");
        AddCodeLine ("sta %s", Lo);
    } else {
        /* The low word 0 after is the carry */
        AddCodeLine ("inc a");
        AddCodeLine ("sta %s", Lo);
        AddCodeLine ("bne %s", LocalLabelName (L));
        AddCodeLine ("lda %s", Hi);
        AddCodeLine ("inc a");
        AddCodeLine ("sta %s", Hi);
        g_defcodelabel (L);
    }
    return 1;
}



static int PtrLowOpEq (unsigned Flags, unsigned long Val, int Sub,
                       const char* Lo, const char* Hi, int HiByA)
/* C4(e): a pointer variable, its words' operands Lo and Hi, += (or -=) Val,
** or the 16-bit integer in A, on its low word (CF_PTRLOW), the bank left as
** it is; the result in A and X unless CF_NOKEEP (X loaded from Hi: through A
** if HiByA, for a stack slot, which LDX can't take). Returns 0, having done
** nothing, for an operation that isn't one, or one that is tested.
*/
{
    if (!PtrLow (Flags) || (Flags & CF_TEST) != 0) {
        return 0;
    }
    if ((Flags & CF_CONST) == 0) {
        AddCodeLine ("sta r0");
    }
    if ((Flags & CF_CONST) == 0 || (Val & 0xFFFF) != 0) {
        AddCodeLine ("lda %s", Lo);
        if (Flags & CF_CONST) {
            PtrLowConst (Val, Sub);
        } else {
            AddCodeLine (Sub? "sec" : "clc");
            AddCodeLine (Sub? "sbc r0" : "adc r0");
        }
        AddCodeLine ("sta %s", Lo);
    } else if ((Flags & CF_NOKEEP) == 0) {
        AddCodeLine ("lda %s", Lo);
    }
    if ((Flags & CF_NOKEEP) == 0) {
        if (HiByA) {
            AddCodeLine ("tay");
            AddCodeLine ("lda %s", Hi);
            AddCodeLine ("tax");
            AddCodeLine ("tya");
        } else {
            AddCodeLine ("ldx %s", Hi);
        }
    }
    return 1;
}



void n816_addeqlocal (unsigned Flags, int Offs, unsigned long Val, int Sub)
/* A local += (or -=) the primary or Val; the result in the primary */
{
    if (IsL (Flags)) {
        char Lo[128], Hi[128];
        snprintf (Lo, sizeof (Lo), "%s,s", SROffs (Offs, 0));
        snprintf (Hi, sizeof (Hi), "%s,s", SROffs (Offs, 2));
        if (PtrLowOpEq (Flags, Val, Sub, Lo, Hi, 1)) {
            return;
        }
        if (LongStep (Flags, Val, Sub, Lo, Hi)) {
            return;
        }
    }
    if ((Flags & CF_CONST) == 0) {
        Extend (Flags);
        AddCodeLine ("sta r0");
        if (IsL (Flags)) {
            AddCodeLine ("stx r0+2");
        }
    }
    n816_getlocal ((Flags & ~(CF_TEST | CF_CONST)), Offs);
    OpEq (Flags, Val, Sub);
    n816_putlocal (Flags & ~CF_CONST, Offs, 0);
    Extend (Flags | CF_FORCECHAR);
}



void n816_addeqstatic (unsigned Flags, uintptr_t Label, long Offs,
                       unsigned long Val, int Sub)
/* A global or static += (or -=) the primary or Val; the result in the primary */
{
    char Lo[300], Hi[304];
    snprintf (Lo, sizeof (Lo), "%s", AbsName (Flags, Label, Offs));
    snprintf (Hi, sizeof (Hi), "%s+2", Lo);
    if (!IsFarAbs (Flags) && PtrLowOpEq (Flags, Val, Sub, Lo, Hi, 0)) {
        /* (a numeric address, f:, takes the long form below: LDX has no
        ** long mode, and expr.c gives it no CF_PTRLOW)
        */
        return;
    }
    if (LongStep (Flags, Val, Sub, Lo, Hi)) {
        return;
    }
    if ((Flags & CF_CONST) == 0) {
        Extend (Flags);
        AddCodeLine ("sta r0");
        if (IsL (Flags)) {
            AddCodeLine ("stx r0+2");
        }
    }
    n816_getstatic ((Flags & ~(CF_TEST | CF_CONST)), Label, Offs);
    OpEq (Flags, Val, Sub);
    n816_putstatic (Flags & ~CF_CONST, Label, Offs);
    Extend (Flags | CF_FORCECHAR);
}



void n816_addeqind (unsigned Flags, unsigned Offs, unsigned long Val, int Sub)
/* The object at the address in the primary, plus Offs, += (or -=) Val; the
** result in the primary.
*/
{
    /* In the large data model the pointer is 24 bits, r1 to r1+2, and the
    ** object reached by [r1],y; but by (r1),y through DBR with CF_DATABANK
    ** (C4(e)), as the object is in the data bank
    */
    int Far = DataModelLarge && (Flags & CF_DATABANK) == 0;
    const char* R = Far? "[r1],y" : "(r1),y";
    AddCodeLine ("sta r1");
    if (Far) {
        AddCodeLine ("stx r1+2");
    }
    if (PtrLow (Flags) && (Flags & CF_TEST) == 0) {
        /* C4(e): a pointer stepped on its low word (always by a constant
        ** here: DoInc and DoDec)
        */
        AddCodeLine ("ldy #$%04X", Offs);
        AddCodeLine ("lda %s", R);
        PtrLowConst (Val, Sub);
        AddCodeLine ("sta %s", R);
        if ((Flags & CF_NOKEEP) == 0) {
            AddCodeLine ("pha");
            AddCodeLine ("ldy #$%04X", Offs + 2);
            AddCodeLine ("lda %s", R);
            AddCodeLine ("tax");
            AddCodeLine ("pla");
        }
        return;
    }
    if (IsL (Flags)) {
        AddCodeLine ("ldy #$%04X", Offs + 2);
        AddCodeLine ("lda %s", R);
        AddCodeLine ("tax");
        AddCodeLine ("ldy #$%04X", Offs);
        AddCodeLine ("lda %s", R);
        LongOpEq (Flags | CF_CONST, Val, Sub);
        AddCodeLine ("ldy #$%04X", Offs);
        AddCodeLine ("sta %s", R);
        AddCodeLine ("pha");
        AddCodeLine ("txa");
        AddCodeLine ("ldy #$%04X", Offs + 2);
        AddCodeLine ("sta %s", R);
        AddCodeLine ("pla");
        return;
    }
    AddCodeLine ("ldy #$%04X", Offs);
    AddCodeLine ("lda %s", R);
    OpEq (Flags | CF_CONST, Val, Sub);
    if ((Flags & CF_TYPEMASK) == CF_CHAR) {
        AddCodeLine ("sep #$20");
        AddCodeLine ("sta %s", R);
        AddCodeLine ("rep #$20");
        ExtendChar (Flags);
    } else {
        AddCodeLine ("sta %s", R);
    }
}



static void CopyBytes (const char* Src, const char* Dst, unsigned Size)
/* Copy Size bytes from Src (absolute) to Dst ("(r0)", "[r0]" or an absolute) */
{
    unsigned L = GetLocalLabel ();
    if (Size == 0) {
        return;
    }
    if (Size > 0x8000) {
        n816_todo ("an initialised object of more than 32 KB");
        return;
    }
    AddCodeLine ("ldy #$%04X", Size - 1);
    AddCodeLine ("sep #$20");
    g_defcodelabel (L);
    AddCodeLine ("lda %s,y", Src);
    if (strcmp (Dst, "(r0)") == 0 || strcmp (Dst, "[r0]") == 0) {
        AddCodeLine ("sta %s,y", Dst);
    } else {
        AddCodeLine ("sta %s,y", Dst);
    }
    AddCodeLine ("dey");
    AddCodeLine ("bpl %s", LocalLabelName (L));
    AddCodeLine ("rep #$20");
}



void n816_initauto (unsigned Label, unsigned Size)
/* Copy a local's initial value, at the top of the stack, from static data */
{
    AddCodeLine ("tsc");
    AddCodeLine ("inc a");
    AddCodeLine ("sta r0");
    if (DataModelLarge) {
        /* The stack is in bank 0, DBR the data bank: long addressing */
        AddCodeLine ("stz r0+2");
        CopyBytes (AbsName (CF_STATIC, Label, 0), "[r0]", Size);
        return;
    }
    CopyBytes (AbsName (CF_STATIC, Label, 0), "(r0)", Size);
}



void n816_initstatic (unsigned InitLabel, unsigned VarLabel, unsigned Size)
/* Copy a static's initial value from static data */
{
    char Src[64];
    strcpy (Src, AbsName (CF_STATIC, InitLabel, 0));
    CopyBytes (Src, AbsName (CF_STATIC, VarLabel, 0), Size);
}



void n816_lateadjustSP (unsigned Label)
/* S += the word at a data label (a goto forward out of a block), keeping A */
{
    AddCodeLine ("tay");
    AddCodeLine ("tsc");
    AddCodeLine ("clc");
    AddCodeLine ("adc %s", LocalDataLabelName (Label));
    AddCodeLine ("tcs");
    AddCodeLine ("tya");
}



void n816_copy (unsigned Size)
/* Copy Size bytes to the address under the top of the stack from the one at
** the top, popping both; the destination's address is left in the primary
** (as memcpy's result).
*/
{
    unsigned L = GetLocalLabel ();
    /* In the large data model each address is 4 bytes, the copy by long
    ** addressing, and the result's bank in X
    */
    AddCodeLine ("pla");
    AddCodeLine ("sta r1");
    if (DataModelLarge) {
        AddCodeLine ("pla");
        AddCodeLine ("sta r1+2");
    }
    AddCodeLine ("pla");
    AddCodeLine ("sta r0");
    StackPtr += 4;
    if (DataModelLarge) {
        AddCodeLine ("pla");
        AddCodeLine ("sta r0+2");
        StackPtr += 4;
    }
    if (Size == 0) {
        return;
    }
    if (Size > 0x8000) {
        n816_todo ("a copy of more than 32 KB");
        return;
    }
    AddCodeLine ("ldy #$%04X", Size - 1);
    AddCodeLine ("sep #$20");
    g_defcodelabel (L);
    AddCodeLine (DataModelLarge? "lda [r1],y" : "lda (r1),y");
    AddCodeLine (DataModelLarge? "sta [r0],y" : "sta (r0),y");
    AddCodeLine ("dey");
    AddCodeLine ("bpl %s", LocalLabelName (L));
    AddCodeLine ("rep #$20");
    AddCodeLine ("lda r0");
    if (DataModelLarge) {
        AddCodeLine ("ldx r0+2");
    }
}



/*****************************************************************************/
/*                         C1(c): 32-bit operations                          */
/*****************************************************************************/



/* A long is A (low word) and X (high word). Pushed, it is the high word then
** the low (PHX, PHA): the low word at 1,s, the high at 3,s. Each operation is
** two 16-bit ones, low word first, the carry passing between them: only TAX,
** TAY, TXA and TYA, which leave C alone, come between.
*/



static const char* LongOperands (unsigned Flags, unsigned long Val, char* Hi)
/* Set up a 32-bit binary operation: the left operand in A/X, and return the
** right one's low word as an operand, its high word's in Hi: "#$nnnn" for a
** constant, else r0 and r0+2. Without CF_CONST the left is on the stack, the
** right in the primary (a shift's count: only A); with it, the left is in the
** primary.
*/
{
    static char Lo[16];
    if (Flags & CF_CONST) {
        sprintf (Lo, "#$%04X", (unsigned) (Val & 0xFFFF));
        sprintf (Hi, "#$%04X", (unsigned) ((Val >> 16) & 0xFFFF));
        return Lo;
    }
    AddCodeLine ("sta r0");
    AddCodeLine ("stx r0+2");
    AddCodeLine ("pla");
    AddCodeLine ("plx");
    StackPtr += 4;
    strcpy (Hi, "r0+2");
    return "r0";
}



static void LongPair (const char* First, const char* Insn, const char* Lo, const char* Hi)
/* A/X = A/X Insn Lo/Hi, word by word; First ("clc", "sec" or none) before
** the low word.
*/
{
    if (First) {
        AddCodeLine ("%s", First);
    }
    AddCodeLine ("%s %s", Insn, Lo);
    AddCodeLine ("tay");
    AddCodeLine ("txa");
    AddCodeLine ("%s %s", Insn, Hi);
    AddCodeLine ("tax");
    AddCodeLine ("tya");
}



static void LongArith (unsigned Flags, unsigned long Val, const char* First,
                       const char* Insn)
/* Primary = TOS op Primary, or Primary op Val: adc, sbc, and, ora, eor */
{
    char Hi[16];
    const char* Lo = LongOperands (Flags, Val, Hi);
    LongPair (First, Insn, Lo, Hi);
}



static void LongShift1 (int Left, int Arith)
/* Shift r1 (the value) by one bit */
{
    if (Left) {
        AddCodeLine ("asl r1");
        AddCodeLine ("rol r1+2");
    } else {
        if (Arith) {
            AddCodeLine ("lda r1+2");
            AddCodeLine ("cmp #$8000");     /* C = the sign */
            AddCodeLine ("ror r1+2");
        } else {
            AddCodeLine ("lsr r1+2");
        }
        AddCodeLine ("ror r1");
    }
}



static void LongShift (unsigned Flags, unsigned long Val, int Left)
/* Primary = TOS shifted by Primary, or Primary shifted by Val */
{
    int Arith = !Left && (Flags & CF_UNSIGNED) == 0;
    if (Flags & CF_CONST) {
        unsigned Count = (unsigned) Val;
        if (Count > 31) {
            Count = Arith? 31 : 32;
        }
        if (Count >= 16) {
            /* A word move first */
            if (Left) {
                AddCodeLine ("tax");
                AddCodeLine ("lda #$0000");
            } else if (Arith) {
                unsigned Pos = GetLocalLabel ();
                AddCodeLine ("txa");
                AddCodeLine ("ldx #$0000");
                AddCodeLine ("cmp #$8000");
                AddCodeLine ("bcc %s", LocalLabelName (Pos));
                AddCodeLine ("ldx #$FFFF");
                g_defcodelabel (Pos);
            } else {
                AddCodeLine ("txa");
                AddCodeLine ("ldx #$0000");
            }
            Count -= 16;
            if (Count == 16) {
                /* 32: all gone */
                AddCodeLine (Left? "ldx #$0000" : "lda #$0000");
                Count = 0;
            }
        }
        if (Count >= 8) {
            /* A byte move through r1 (C3(b)): its bytes 0-3 only, r2 untouched */
            if (Left) {
                AddCodeLine ("stz r1");
                AddCodeLine ("sta r1+1");       /* bytes 1-2: the low word */
                AddCodeLine ("sep #$20");
                AddCodeLine ("txa");
                AddCodeLine ("sta r1+3");       /* byte 3: the high word's low byte */
                AddCodeLine ("rep #$20");
                AddCodeLine ("lda r1");
                AddCodeLine ("ldx r1+2");
            } else {
                AddCodeLine ("sta r1");
                AddCodeLine ("stx r1+2");
                AddCodeLine ("lda r1+3");
                AddCodeLine ("and #$00FF");     /* byte 3 alone */
                if (Arith) {
                    unsigned Pos = GetLocalLabel ();
                    AddCodeLine ("cmp #$0080");
                    AddCodeLine ("bcc %s", LocalLabelName (Pos));
                    AddCodeLine ("ora #$FF00");     /* the sign, above it */
                    g_defcodelabel (Pos);
                }
                AddCodeLine ("tax");
                AddCodeLine ("lda r1+1");       /* bytes 1-2 */
            }
            Count -= 8;
        }
        if (Count > 0) {
            AddCodeLine ("sta r1");
            AddCodeLine ("stx r1+2");
            while (Count--) {
                LongShift1 (Left, Arith);
            }
            AddCodeLine ("lda r1");
            AddCodeLine ("ldx r1+2");
        }
    } else {
        unsigned L = GetLocalLabel (), Done = GetLocalLabel ();
        /* The count, an int, in A; the long on the stack */
        AddCodeLine ("sta r0");
        AddCodeLine ("pla");
        AddCodeLine ("plx");
        StackPtr += 4;
        AddCodeLine ("sta r1");
        AddCodeLine ("stx r1+2");
        AddCodeLine ("ldy r0");
        AddCodeLine ("beq %s", LocalLabelName (Done));
        g_defcodelabel (L);
        LongShift1 (Left, Arith);
        AddCodeLine ("dey");
        AddCodeLine ("bne %s", LocalLabelName (L));
        g_defcodelabel (Done);
        AddCodeLine ("lda r1");
        AddCodeLine ("ldx r1+2");
    }
}



static void LongHelper (unsigned Flags, unsigned long Val, const char* Name)
/* Primary = a runtime helper's result: the left operand in A/X, the right
** in r0 (test/oocc/run816/rt816.s)
*/
{
    if (Flags & CF_CONST) {
        AddCodeLine ("ldy #$%04X", (unsigned) (Val & 0xFFFF));
        AddCodeLine ("sty r0");
        AddCodeLine ("ldy #$%04X", (unsigned) ((Val >> 16) & 0xFFFF));
        AddCodeLine ("sty r0+2");
    } else {
        char Hi[16];
        (void) LongOperands (Flags, Val, Hi);
    }
    AddCodeLine ("jsl f:%s", Name);
}



static void LongNeg (void)
/* A/X = -A/X */
{
    AddCodeLine ("eor #$FFFF");
    AddCodeLine ("clc");
    AddCodeLine ("adc #$0001");
    AddCodeLine ("tay");
    AddCodeLine ("txa");
    AddCodeLine ("eor #$FFFF");
    AddCodeLine ("adc #$0000");
    AddCodeLine ("tax");
    AddCodeLine ("tya");
}



static void LongCom (void)
/* A/X = ~A/X */
{
    AddCodeLine ("eor #$FFFF");
    AddCodeLine ("tay");
    AddCodeLine ("txa");
    AddCodeLine ("eor #$FFFF");
    AddCodeLine ("tax");
    AddCodeLine ("tya");
}



static void LongBneg (void)
/* A = !A/X, an int */
{
    unsigned LTrue = GetLocalLabel ();
    AddCodeLine ("stx r0");
    AddCodeLine ("ora r0");
    AddCodeLine ("beq %s", LocalLabelName (LTrue));
    Bool (LTrue);
}



static void LongCompare (unsigned Flags, unsigned long Val, rel_t Rel)
/* A = (TOS rel Primary), or (Primary rel Val), as 0 or 1: the high words
** decide, signed or not; the low words, always unsigned, when they are equal.
*/
{
    unsigned LTrue = GetLocalLabel ();
    unsigned LFalse = GetLocalLabel ();
    unsigned LLow = GetLocalLabel ();
    char Hi[16];
    const char* Lo = LongOperands (Flags, Val, Hi);

    if (Rel == REL_EQ || Rel == REL_NE) {
        AddCodeLine ("cmp %s", Lo);
        AddCodeLine ("bne %s", LocalLabelName (Rel == REL_EQ? LFalse : LTrue));
        AddCodeLine ("cpx %s", Hi);
        AddCodeLine ("%s %s", Rel == REL_EQ? "beq" : "bne", LocalLabelName (LTrue));
    } else {
        int TrueIfLess = (Rel == REL_LT || Rel == REL_LE);
        if (Flags & CF_UNSIGNED) {
            AddCodeLine ("cpx %s", Hi);
            AddCodeLine ("beq %s", LocalLabelName (LLow));
            AddCodeLine ("%s %s", TrueIfLess? "bcc" : "bcs", LocalLabelName (LTrue));
            AddCodeLine ("bra %s", LocalLabelName (LFalse));
        } else {
            unsigned NoV = GetLocalLabel ();
            AddCodeLine ("sta r1");                 /* the left's low word */
            AddCodeLine ("txa");
            AddCodeLine ("sec");
            AddCodeLine ("sbc %s", Hi);
            AddCodeLine ("beq %s", LocalLabelName (LLow));
            AddCodeLine ("bvc %s", LocalLabelName (NoV));
            AddCodeLine ("eor #$8000");
            g_defcodelabel (NoV);
            AddCodeLine ("bmi %s", LocalLabelName (TrueIfLess? LTrue : LFalse));
            AddCodeLine ("bra %s", LocalLabelName (TrueIfLess? LFalse : LTrue));
            g_defcodelabel (LLow);
            AddCodeLine ("lda r1");
            LLow = 0;
        }
        if (LLow) {
            g_defcodelabel (LLow);
        }
        /* The high words are equal: the low words, unsigned */
        AddCodeLine ("cmp %s", Lo);
        switch (Rel) {
            case REL_LT: AddCodeLine ("bcc %s", LocalLabelName (LTrue)); break;
            case REL_GE: AddCodeLine ("bcs %s", LocalLabelName (LTrue)); break;
            case REL_GT:
                AddCodeLine ("beq %s", LocalLabelName (LFalse));
                AddCodeLine ("bcs %s", LocalLabelName (LTrue));
                break;
            case REL_LE:
                AddCodeLine ("beq %s", LocalLabelName (LTrue));
                AddCodeLine ("bcc %s", LocalLabelName (LTrue));
                break;
            default:
                break;
        }
    }
    g_defcodelabel (LFalse);
    Bool (LTrue);
}



static void LongIncDec (unsigned long Val, int Dec)
/* A/X += Val, or -= */
{
    char Lo[16], Hi[16];
    sprintf (Lo, "#$%04X", (unsigned) (Val & 0xFFFF));
    sprintf (Hi, "#$%04X", (unsigned) ((Val >> 16) & 0xFFFF));
    LongPair (Dec? "sec" : "clc", Dec? "sbc" : "adc", Lo, Hi);
}




static void LongOpEq (unsigned Flags, unsigned long Val, int Sub)
/* With the variable's value in A/X and the right operand in r0 (or Val), do
** the addition or subtraction, leaving the result in A/X.
*/
{
    if (Flags & CF_CONST) {
        LongIncDec (Val, Sub);
    } else {
        LongPair (Sub? "sec" : "clc", Sub? "sbc" : "adc", "r0", "r0+2");
    }
}



void n816_reglong (unsigned From)
/* Make the primary a long: X = 0, or the sign of A */
{
    if (IsL (From)) {
        return;
    }
    Extend (From);
    AddCodeLine ("ldx #$0000");
    if ((From & CF_UNSIGNED) == 0) {
        unsigned Pos = GetLocalLabel ();
        AddCodeLine ("cmp #$8000");
        AddCodeLine ("bcc %s", LocalLabelName (Pos));
        AddCodeLine ("ldx #$FFFF");
        g_defcodelabel (Pos);
    }
}



void n816_toslong (unsigned Flags)
/* Make the int at the top of the stack a long, keeping the primary */
{
    if (IsL (Flags)) {
        return;
    }
    /* The operand on the stack is 2 bytes, a char held extended, as the 6502's
    ** g_toslong takes it too: the front end (g_typeadjust after a compound
    ** assignment's push) may mark a char forced though it pushed it whole.
    */
    AddCodeLine ("sta r1");
    AddCodeLine ("stx r1+2");
    AddCodeLine ("pla");
    StackPtr += 2;
    AddCodeLine ("tay");                        /* the low word */
    if (Flags & CF_UNSIGNED) {
        AddCodeLine ("lda #$0000");
    } else {
        /* The sign of the low word, spread: C = 1 gives $FFFF */
        AddCodeLine ("asl a");
        AddCodeLine ("lda #$0000");
        AddCodeLine ("adc #$FFFF");
        AddCodeLine ("eor #$FFFF");
    }
    AddCodeLine ("pha");
    AddCodeLine ("phy");
    AddCodeLine ("lda r1");
    AddCodeLine ("ldx r1+2");
    StackPtr -= 4;
}



/*****************************************************************************/
/*                       C1(d): calls through a pointer                      */
/*****************************************************************************/



void n816_callind (unsigned PullSlot, unsigned ArgSize)
/* Call the function whose address is in A/X through r0 and __callr0 (section
** 7): the address into r0, then the first argument, PullSlot bytes at the
** top of the stack (0: none), into A (and X); ArgSize bytes of the others stay
** on the stack, popped after the call.
*/
{
    AddCodeLine ("sta r0");
    AddCodeLine ("stx r0+2");
    if (PullSlot) {
        n816_pullfirst (PullSlot);
    }
    AddCodeLine ("jsl f:__callr0");
    MoveS ((int) ArgSize);
    StackPtr += (int) ArgSize;
}



/*****************************************************************************/
/*                              C1(d): switch                                */
/*****************************************************************************/



static void SwitchCases (Collection* Nodes, unsigned Depth, unsigned Size,
                         unsigned long Prefix)
/* Compare the selector with each case in the tree (one level a byte, the
** most significant first) and jump to the case's label if equal.
*/
{
    unsigned I;
    for (I = 0; I < CollCount (Nodes); ++I) {
        CaseNode* N = CollAtUnchecked (Nodes, I);
        unsigned long V = (Prefix << 8) | CN_GetValue (N);
        if (Depth > 1) {
            SwitchCases (N->Nodes, Depth - 1, Size, V);
        } else if (Size == 4) {
            unsigned Next = GetLocalLabel ();
            AddCodeLine ("cmp #$%04X", (unsigned) (V & 0xFFFF));
            AddCodeLine ("bne %s", LocalLabelName (Next));
            AddCodeLine ("cpx #$%04X", (unsigned) ((V >> 16) & 0xFFFF));
            AddCodeLine ("jeq %s", LocalLabelName (CN_GetLabel (N)));
            g_defcodelabel (Next);
        } else {
            AddCodeLine ("cmp #$%04X", (unsigned) (V & 0xFFFF));
            AddCodeLine ("jeq %s", LocalLabelName (CN_GetLabel (N)));
        }
    }
}



void n816_switch (Collection* Nodes, unsigned DefaultLabel, unsigned Depth)
/* A switch: the selector in A (and X), Depth its size in bytes; each case
** compared in turn, then the default. A char's high byte is masked off, as
** its cases are byte values.
*/
{
    if (Depth != 1 && Depth != 2 && Depth != 4) {
        n816_todo ("a switch on this type");
        return;
    }
    if (Depth == 1) {
        AddCodeLine ("and #$00FF");
    }
    SwitchCases (Nodes, Depth, Depth, 0);
    AddCodeLine ("jmp %s", LocalLabelName (DefaultLabel));
}



/*****************************************************************************/
/*           C1(e): argument frames of a size known only afterwards          */
/*****************************************************************************/



unsigned n816_argframe_begin (void)
/* Make a frame whose size is a placeholder; returns its Id */
{
    ArgFrame* F;
    if (ArgFrameCount >= MAX_ARGFRAMES) {
        Internal ("Calls nested too deeply in arguments");
    }
    F = &ArgFrames[ArgFrameCount++];
    F->Base = StackPtr;
    F->Id = ++ArgFrameNextId;
    AddCodeLine ("tsc");
    AddCodeLine ("sec");
    AddCodeLine ("sbc #__va%u", F->Id);
    AddCodeLine ("tcs");
    return F->Id;
}



void n816_argframe_put (unsigned Flags, unsigned At)
/* Store the primary (an int or a long) into the innermost frame's slot At
** bytes from its bottom; the primary isn't kept.
*/
{
    const ArgFrame* F = &ArgFrames[ArgFrameCount - 1];
    int D = F->Base - StackPtr + 1 + (int) At;
    if (D < 1 || D + ((Flags & CF_TYPEMASK) == CF_LONG? 2 : 0) > 255) {
        n816_todo ("an argument more than 255 bytes from the stack pointer");
        return;
    }
    AddCodeLine ("sta %d,s", D);
    if ((Flags & CF_TYPEMASK) == CF_LONG) {
        AddCodeLine ("txa");
        AddCodeLine ("sta %d,s", D + 2);
    }
}



static int IsSymChar (char C)
/* True if C may be part of an assembler symbol's name */
{
    return IsAlNum (C) || C == '_' || C == '@';
}



static int IsSimpleTerm (const char* P, size_t Len)
/* True if the Len characters at P are one term ReplacePlaceholder may fold:
** decimal digits, a symbol's name, or a "$" and hex digits
*/
{
    size_t I;
    if (Len == 0) {
        return 0;
    }
    if (*P == '$') {
        if (Len == 1) {
            return 0;
        }
        for (I = 1; I < Len; ++I) {
            if (!IsXDigit (P[I])) {
                return 0;
            }
        }
        return 1;
    }
    for (I = 0; I < Len; ++I) {
        if (!IsSymChar (P[I])) {
            return 0;
        }
    }
    return 1;
}



static int ReplacePlaceholder (CodeEntry* E, const char* Name, unsigned Size)
/* Put Size for Name in E's operand. A sum of simple terms ("n+__va1+__va2",
** "__va1", an asm statement's "$05+__va1") is folded: its decimal terms and
** Size summed, first, and the others kept after it, as the code generator
** and the optimizer read a stack operand. Any other operand (an asm
** statement's "$08+__va1+2-2", "<($03+__va1+1)", "$08+__va1-$06+__va1": K1,
** K2) has every Name, bounded by characters no symbol has, replaced by Size
** where it stands, and an argument's "$08+__va1" by the one number it is
** ("$0A"), so that "-%o" subtracts all of it. Returns true if E's operand
** had it.
*/
{
    const char* A = E->Arg;
    char Buf[128];
    char Rest[128];
    unsigned long N = 0;
    size_t NameLen = strlen (Name);
    size_t Len;
    int Found = 0;
    int Simple = 1;
    const char* P;
    Rest[0] = '\0';
    if (A == 0 || strstr (A, Name) == 0) {
        return 0;
    }
    for (P = A; Simple && *P; ) {
        const char* End = strchr (P, '+');
        Len = End? (size_t) (End - P) : strlen (P);
        Simple = IsSimpleTerm (P, Len);
        P = End? End + 1 : P + Len;
        if (End && *P == '\0') {
            Simple = 0;
        }
    }
    if (!Simple) {
        Len = 0;
        P = A;
        while (*P && Len + 24 < sizeof (Buf)) {
            const char* H = P + 1;
            while (*P == '$' && IsXDigit (*H)) {
                ++H;
            }
            if (H > P + 1 && *H == '+' && strncmp (H + 1, Name, NameLen) == 0 &&
                (P == A || !IsSymChar (P[-1])) && !IsSymChar (H[1 + NameLen])) {
                /* asmstmt.c's "$08+__vaN", the offset of an argument: one
                ** number, as "-%o" and "%o*2" mean it
                */
                unsigned long V = strtoul (P + 1, 0, 16) + Size;
                Len += sprintf (Buf + Len, (V > 0xFF)? "$%04lX" : "$%02lX", V);
                P = H + 1 + NameLen;
                Found = 1;
            } else if (strncmp (P, Name, NameLen) == 0 &&
                (P == A || !IsSymChar (P[-1])) && !IsSymChar (P[NameLen])) {
                Len += sprintf (Buf + Len, "%u", Size);
                P += NameLen;
                Found = 1;
            } else {
                Buf[Len++] = *P++;
            }
        }
        if (*P) {
            Internal ("An operand too long for its frame's size: %s", A);
        }
        if (!Found) {
            return 0;
        }
        Buf[Len] = '\0';
        CE_SetArg (E, Buf);
        return 1;
    }
    for (P = A; *P; ) {
        const char* End = strchr (P, '+');
        Len = End? (size_t) (End - P) : strlen (P);
        if (Len == NameLen && strncmp (P, Name, Len) == 0) {
            N += Size;
            Found = 1;
        } else if (IsDigit (*P)) {
            N += strtoul (P, 0, 10);
        } else if (strlen (Rest) + Len + 2 < sizeof (Rest)) {
            strcat (Rest, "+");
            strncat (Rest, P, Len);
        }
        P = End? End + 1 : P + Len;
    }
    if (!Found) {
        return 0;
    }
    if (E->AM == AM65_SR && Rest[0] == '\0' && N > 255) {
        n816_todo ("a local more than 255 bytes from the stack pointer");
    }
    snprintf (Buf, sizeof (Buf), "%lu%s", N, Rest);
    CE_SetArg (E, Buf);
    return 1;
}



void n816_argframe_end (unsigned Size)
/* The innermost frame's size is now known: put it into every operand that has
** its placeholder, and count the frame in StackPtr from here on, as a frame of
** known size is.
*/
{
    const ArgFrame* F = &ArgFrames[--ArgFrameCount];
    char Name[32];
    unsigned I;
    sprintf (Name, "__va%u", F->Id);
    for (I = 0; I < CS_GetEntryCount (CS->Code); ++I) {
        ReplacePlaceholder (CS_GetEntry (CS->Code, I), Name, Size);
    }
    StackPtr -= (int) Size;
}



static void TmpRegionOpen (void)
/* The function's frame of temporaries: S moved down by a placeholder, below
** the first argument's slot (cc65's offsets from 0 up are past it). Any frame
** of an earlier function left open by an error is forgotten.
*/
{
    ArgFrame* F = &ArgFrames[0];
    ArgFrameCount = 1;
    TmpSize = 0;
    F->Base = 0;
    F->Id = ++ArgFrameNextId;
    AddCodeLine ("tsc");
    AddCodeLine ("sec");
    AddCodeLine ("sbc #__va%u", F->Id);
    AddCodeLine ("tcs");
}



static unsigned TmpRegionClose (void)
/* At the function's exit: the size of its temporaries put into every operand
** that reaches past them, and returned; with none, the code that made the
** frame is taken out.
*/
{
    char Name[32];
    unsigned I;
    unsigned Count = CS_GetEntryCount (CS->Code);
    if (ArgFrameCount != 1) {
        Internal ("Argument frames left open at the function's end: %u", ArgFrameCount);
    }
    ArgFrameCount = 0;
    sprintf (Name, "__va%u", ArgFrames[0].Id);
    for (I = 0; I < Count; ++I) {
        CodeEntry* E = CS_GetEntry (CS->Code, I);
        if (TmpSize == 0 && I >= 2 && I + 1 < Count && E->OPC == OP65_SBC &&
            E->Arg != 0 && strcmp (E->Arg, Name) == 0) {
            /* tsc, sec, sbc #__vaN, tcs: not needed */
            CHECK (CS_GetEntry (CS->Code, I - 1)->OPC == OP65_SEC);
            CS_DelEntries (CS->Code, I - 2, 4);
            Count -= 4;
            I -= 3;
            continue;
        }
        if (TmpSize > 0) {
            ReplacePlaceholder (E, Name, TmpSize);
        } else if (E->Arg != 0 && strstr (E->Arg, Name) != 0) {
            /* Every "+__vaN" taken out: the operand as it would have been
            ** (an asm statement's "$05+__vaN" stays "$05"; K2: each of two,
            ** "$08+__vaN-$06+__vaN")
            */
            char Buf[128];
            const char* A = E->Arg;
            const char* P;
            size_t NameLen = strlen (Name);
            size_t Len = 0;
            CHECK (strlen (A) < sizeof (Buf));
            for (P = A; *P; ) {
                if (*P == '+' && strncmp (P + 1, Name, NameLen) == 0 &&
                    !IsSymChar (P[1 + NameLen])) {
                    P += 1 + NameLen;
                } else {
                    Buf[Len++] = *P++;
                }
            }
            Buf[Len] = '\0';
            CE_SetArg (E, Buf);
        }
    }
    return TmpSize;
}



const char* n816_tmpname (void)
/* The placeholder of the function's frame of temporaries, for an asm
** statement's offset of a local past it (asmstmt.c's %o)
*/
{
    static char Name[32];
    sprintf (Name, "__va%u", ArgFrames[0].Id);
    return Name;
}



void n816_tmpaddr (unsigned Flags)
/* oocc (H2): the primary, a struct of 1, 2 or 4 bytes carried in A (and X)
** as a value of the type Flags gives, is put into a new temporary in the
** function's frame of them; the primary is then its address (the stack is in
** bank 0: in the large data model X is 0, spec/abi-65816.md 9.3). It lives
** until the function returns, which is past the end of the full expression
** that made it.
*/
{
    unsigned Size = (Flags & CF_TYPEMASK) == CF_LONG? 4 : 2;
    int      D    = ArgFrames[0].Base - StackPtr + 1 + (int) TmpSize;
    char     Lo[160];
    char     Hi[160];
    int      LoLen, HiLen;
    unsigned I;
    if (ArgFrameCount < 1) {
        Internal ("No frame of temporaries");
    }
    if (D < 1 || D + (int) Size - 2 > 255) {
        n816_todo ("a temporary more than 255 bytes from the stack pointer");
        return;
    }
    /* Past every argument frame made since: their placeholders */
    LoLen = sprintf (Lo, "%d", D);
    HiLen = sprintf (Hi, "%d", D + 2);
    for (I = 1; I < ArgFrameCount && LoLen < 140; ++I) {
        LoLen += sprintf (Lo + LoLen, "+__va%u", ArgFrames[I].Id);
        HiLen += sprintf (Hi + HiLen, "+__va%u", ArgFrames[I].Id);
    }
    AddCodeLine ("sta %s,s", Lo);
    if (Size == 4) {
        AddCodeLine ("txa");
        AddCodeLine ("sta %s,s", Hi);
    }
    AddCodeLine ("tsc");
    AddCodeLine ("clc");
    AddCodeLine ("adc #%s", Lo);
    if (DataModelLarge) {
        AddCodeLine ("ldx #$0000");
    }
    TmpSize += Size;
}
