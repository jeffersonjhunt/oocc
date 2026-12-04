/*****************************************************************************/
/*                                                                           */
/*                               codegen816.c                                */
/*                                                                           */
/*          oocc: the native 65816 code generator (spec/abi-65816.md)        */
/*                                                                           */
/*****************************************************************************/



/* oocc, an altered version of cc65 (zlib licence, LICENSE).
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
** the 16-bit operators, compares, pointers, globals and statics. A char with
** CF_FORCECHAR may have junk in A's high byte, as the 6502's X is undefined
** then: every operation extends it first. Long arithmetic is C1(c)'s; what
** isn't built stops with n816_todo.
**
** The pseudo-registers: r0 and r1 are each operation's scratch (a binary
** operation's right operand is in r0), r2 the runtime helpers', and r3 the
** hold register of g_save and g_restore.
*/



#include <stdio.h>
#include <string.h>

/* common */
#include "check.h"
#include "version.h"

/* cc65 */
#include "asmcode.h"
#include "asmlabel.h"
#include "codegen.h"
#include "codegen816.h"
#include "codeseg.h"
#include "error.h"
#include "function.h"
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



static unsigned SROffs (int Offs, unsigned Extra)
/* The stack-relative operand of cc65's offset Offs, plus Extra bytes */
{
    int D = Offs - StackPtr + 1 + (int) Extra;
    if (D < 1 || D > 255) {
        n816_todo ("a local more than 255 bytes from the stack pointer");
        return 1;
    }
    return (unsigned) D;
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
    AddTextLine ("; File generated by cc65 v %s, native 65816 (spec/abi-65816.md)",
                 GetVersionAsString ());
    AddTextLine (";");
    AddTextLine ("\t.fopt\t\tcompiler,\"cc65 v %s\"", GetVersionAsString ());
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
}



void n816_enter (unsigned Flags attribute ((unused)),
                 unsigned ArgSize attribute ((unused)))
/* The function's entry: the first argument, if it came in A (and X), is
** pushed, so that it has a slot at cc65's offset 0 (function.c's offsets).
*/
{
    const FuncDesc* D = CurrentFunc->Desc;
    if ((D->Flags & FD_VARIADIC) != 0) {
        n816_todo ("a variadic function");
    }
    if (N816_FirstInRegister (D)) {
        if (N816_ArgSlot (D->SymTab->SymHead->Type) == 4) {
            AddCodeLine ("phx");
        }
        AddCodeLine ("pha");
    }
}



void n816_leave (void)
/* The function's exit: drop the locals and the first argument's slot, keeping
** the result in A (and X), and return.
*/
{
    const FuncDesc* D = CurrentFunc->Desc;
    unsigned ToDrop = (unsigned) -StackPtr;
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
        /* A data address: bank 0, 16 bits (section 2). A function's address
        ** is 24 bits, C1(d)'s: ld65 reports it out of range here.
        */
        AddCodeLine ("lda #%s", GetLabelName (Flags, Val, Offs));
    }
}



void n816_getlocal (unsigned Flags, int Offs)
/* Load a local (an auto variable or an argument) into the primary */
{
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:
            AddCodeLine ("lda %u,s", SROffs (Offs, 0));
            ExtendChar (Flags);
            break;
        case CF_INT:
            AddCodeLine ("lda %u,s", SROffs (Offs, 0));
            break;
        case CF_LONG:
            AddCodeLine ("lda %u,s", SROffs (Offs, 2));
            AddCodeLine ("tax");
            AddCodeLine ("lda %u,s", SROffs (Offs, 0));
            if (Flags & CF_TEST) {
                AddCodeLine ("ora %u,s", SROffs (Offs, 2));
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
            AddCodeLine ("sta %u,s", SROffs (Offs, 0));
            AddCodeLine ("rep #$20");
            KeepChar (Flags);
            break;
        case CF_INT:
            AddCodeLine ("sta %u,s", SROffs (Offs, 0));
            break;
        case CF_LONG:
            AddCodeLine ("sta %u,s", SROffs (Offs, 0));
            AddCodeLine ("tay");
            AddCodeLine ("txa");
            AddCodeLine ("sta %u,s", SROffs (Offs, 2));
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



static const char* AbsName (unsigned Flags, uintptr_t Label, long Offs)
/* A global's or static's operand, forced absolute ("a:"): a numeric address
** below $100 would otherwise assemble as direct page, which is D-relative.
*/
{
    static char Buf[256];
    snprintf (Buf, sizeof (Buf), "a:%s", GetLabelName (Flags, Label, Offs));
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



static int IsLong (unsigned Flags, const char* What)
/* Long arithmetic is C1(c)'s: report it and return true */
{
    if ((Flags & CF_TYPEMASK) == CF_LONG) {
        n816_todo (What);
        return 1;
    }
    return 0;
}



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



void n816_add (unsigned Flags, unsigned long Val)
/* Primary = TOS + Primary, or Primary + Val for a constant */
{
    if (!IsLong (Flags, "a long addition")) {
        const char* Op = Operands (Flags, Val);
        AddCodeLine ("clc");
        AddCodeLine ("adc %s", Op);
    }
}



void n816_sub (unsigned Flags, unsigned long Val)
/* Primary = TOS - Primary, or Primary - Val for a constant */
{
    if (!IsLong (Flags, "a long subtraction")) {
        const char* Op = Operands (Flags, Val);
        AddCodeLine ("sec");
        AddCodeLine ("sbc %s", Op);
    }
}



static void Logic (unsigned Flags, unsigned long Val, const char* Insn)
/* Primary = TOS op Primary, or Primary op Val: and, or, eor */
{
    if (!IsLong (Flags, "a long bitwise operation")) {
        const char* Op = Operands (Flags, Val);
        AddCodeLine ("%s %s", Insn, Op);
    }
}

void n816_and (unsigned Flags, unsigned long Val) { Logic (Flags, Val, "and"); }
void n816_or  (unsigned Flags, unsigned long Val) { Logic (Flags, Val, "ora"); }
void n816_xor (unsigned Flags, unsigned long Val) { Logic (Flags, Val, "eor"); }



static int Log2 (unsigned long Val)
/* k if Val is 2^k (k > 0), else -1 */
{
    int K;
    for (K = 1; K < 16; ++K) {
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
    if (IsLong (Flags, "a long shift")) {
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
    int K = Log2 (Val);
    if (IsLong (Flags, "a long multiplication")) {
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
    int K = Log2 (Val);
    if (IsLong (Flags, "a long division")) {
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
    if (!IsLong (Flags, "a long modulo")) {
        Helper (Flags, Val, (Flags & CF_UNSIGNED)? "n816_umod16" : "n816_smod16");
    }
}



void n816_neg (unsigned Flags)
/* Primary = -Primary */
{
    if (!IsLong (Flags, "a long negation")) {
        Extend (Flags);
        AddCodeLine ("eor #$FFFF");
        AddCodeLine ("inc a");
    }
}



void n816_com (unsigned Flags)
/* Primary = ~Primary */
{
    if (!IsLong (Flags, "a long complement")) {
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
    if (IsLong (Flags, "a long logical not")) {
        return;
    }
    Extend (Flags);
    AddCodeLine ("cmp #$0000");
    AddCodeLine ("beq %s", LocalLabelName (LTrue));
    Bool (LTrue);
}



typedef enum { REL_EQ, REL_NE, REL_LT, REL_LE, REL_GT, REL_GE } rel_t;

static void Compare (unsigned Flags, unsigned long Val, rel_t Rel)
/* Primary = (TOS rel Primary), or (Primary rel Val), as 0 or 1 */
{
    unsigned LTrue = GetLocalLabel ();
    unsigned LFalse = GetLocalLabel ();
    const char* Op;
    if (IsLong (Flags, "a long comparison")) {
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
    if (!IsLong (Flags, "a long comparison")) {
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
    if (!IsLong (Flags, "a long increment")) {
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
    if (!IsLong (Flags, "a long decrement")) {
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
    (void) IsLong (Flags, "a long converted to int on the stack");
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
            AddCodeLine ("ldx %s+2", L);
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
            AddCodeLine ("stx %s+2", L);
            break;
        default:
            n816_todo ("a global of this type");
            break;
    }
}



void n816_getind (unsigned Flags, unsigned Offs)
/* Load the object at the address in the primary, plus Offs */
{
    AddCodeLine ("sta r0");
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:
            AddCodeLine ("ldy #$%04X", Offs);
            AddCodeLine ("lda (r0),y");
            ExtendChar (Flags);
            break;
        case CF_INT:
            AddCodeLine ("ldy #$%04X", Offs);
            AddCodeLine ("lda (r0),y");
            break;
        case CF_LONG:
            AddCodeLine ("ldy #$%04X", Offs + 2);
            AddCodeLine ("lda (r0),y");
            AddCodeLine ("tax");
            AddCodeLine ("ldy #$%04X", Offs);
            AddCodeLine ("lda (r0),y");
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



void n816_putind (unsigned Flags, unsigned Offs)
/* Store the primary at the address on the top of the stack, plus Offs; pop
** the address. The primary is kept.
*/
{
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
}



static unsigned AddrOffs (int Offs)
/* The distance from S of a local at cc65's offset Offs: its address is S plus
** this, any size (no 255 limit: it is added, not an operand).
*/
{
    return (unsigned) (Offs - StackPtr + 1) & 0xFFFF;
}



void n816_leasp (int Offs)
/* The primary = the address of a local (the stack is in bank 0) */
{
    AddCodeLine ("tsc");
    AddCodeLine ("clc");
    AddCodeLine ("adc #$%04X", AddrOffs (Offs));
}



void n816_addaddr_local (int Offs)
/* Primary += the address of a local */
{
    AddCodeLine ("sta r0");
    n816_leasp (Offs);
    AddCodeLine ("clc");
    AddCodeLine ("adc r0");
}



void n816_addaddr_static (unsigned Flags, uintptr_t Label, long Offs)
/* Primary += the address of a global or static */
{
    AddCodeLine ("clc");
    AddCodeLine ("adc #%s", GetLabelName (Flags, Label, Offs));
}



void n816_addlocal (unsigned Flags, int Offs)
/* Primary += a local's value */
{
    if (IsLong (Flags, "a long addition")) {
        return;
    }
    if ((Flags & CF_TYPEMASK) == CF_CHAR) {
        AddCodeLine ("sta r0");
        n816_getlocal (Flags & ~CF_TEST, Offs);
        AddCodeLine ("clc");
        AddCodeLine ("adc r0");
    } else {
        AddCodeLine ("clc");
        AddCodeLine ("adc %u,s", SROffs (Offs, 0));
    }
}



void n816_addstatic (unsigned Flags, uintptr_t Label, long Offs)
/* Primary += a global's or static's value */
{
    if (IsLong (Flags, "a long addition")) {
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
/* With the variable's value in A and the right operand in r0 (or Val), do
** the addition or subtraction, leaving the result in A.
*/
{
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



void n816_addeqlocal (unsigned Flags, int Offs, unsigned long Val, int Sub)
/* A local += (or -=) the primary or Val; the result in the primary */
{
    if (IsLong (Flags, "a long += or -=")) {
        return;
    }
    if ((Flags & CF_CONST) == 0) {
        Extend (Flags);
        AddCodeLine ("sta r0");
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
    if (IsLong (Flags, "a long += or -=")) {
        return;
    }
    if ((Flags & CF_CONST) == 0) {
        Extend (Flags);
        AddCodeLine ("sta r0");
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
    if (IsLong (Flags, "a long += or -= through a pointer")) {
        return;
    }
    AddCodeLine ("sta r1");
    AddCodeLine ("ldy #$%04X", Offs);
    AddCodeLine ("lda (r1),y");
    OpEq (Flags | CF_CONST, Val, Sub);
    if ((Flags & CF_TYPEMASK) == CF_CHAR) {
        AddCodeLine ("sep #$20");
        AddCodeLine ("sta (r1),y");
        AddCodeLine ("rep #$20");
        ExtendChar (Flags);
    } else {
        AddCodeLine ("sta (r1),y");
    }
}



static void CopyBytes (const char* Src, const char* Dst, unsigned Size)
/* Copy Size bytes from Src (absolute) to Dst ("(r0)" or an absolute) */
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
    if (strcmp (Dst, "(r0)") == 0) {
        AddCodeLine ("sta (r0),y");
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
    AddCodeLine ("pla");
    AddCodeLine ("sta r1");
    AddCodeLine ("pla");
    AddCodeLine ("sta r0");
    StackPtr += 4;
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
    AddCodeLine ("lda (r1),y");
    AddCodeLine ("sta (r0),y");
    AddCodeLine ("dey");
    AddCodeLine ("bpl %s", LocalLabelName (L));
    AddCodeLine ("rep #$20");
    AddCodeLine ("lda r0");
}
