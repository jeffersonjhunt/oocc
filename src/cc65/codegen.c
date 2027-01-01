/*****************************************************************************/
/*                                                                           */
/*                                 codegen.c                                 */
/*                                                                           */
/*          oocc: the native 65816 code generator (spec/abi-65816.md)        */
/*                                                                           */
/* oocc's own, but for the shared functions at its end, which were cc65's    */
/* codegen.c:                                                                */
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
** operation extends it first. What isn't built stops with g_todo.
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



#include <inttypes.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* common */
#include "addrsize.h"
#include "attrib.h"
#include "chartype.h"
#include "check.h"
#include "cpu.h"
#include "shift.h"
#include "strbuf.h"
#include "version.h"
#include "xmalloc.h"
#include "xsprintf.h"

/* cc65 */
#include "asmcode.h"
#include "asmlabel.h"
#include "casenode.h"
#include "codegen.h"
#include "codeent.h"
#include "codeopt.h"
#include "codeseg.h"
#include "dataseg.h"
#include "error.h"
#include "function.h"
#include "segments.h"
#include "global.h"
#include "stackptr.h"
#include "symentry.h"
#include "symtab.h"
#include "textseg.h"
#include "unroll.h"



/* Below, with the shared functions */
const char* GetLabelName (CGFlags Flags, uintptr_t Label, long Offs);



/*****************************************************************************/
/*                                  Helpers                                  */
/*****************************************************************************/



static unsigned Unevaluated;    /* sizeof's operands being compiled, their code to be removed */



void g_unevaluated (int Enter)
/* An operand that isn't evaluated (sizeof's) starts, if Enter is non-zero,
** or ends
*/
{
    if (Enter) {
        ++Unevaluated;
    } else {
        --Unevaluated;
    }
}



void g_todo (const char* What)
/* Report that the native back end can't compile What yet (an error); not in
** an operand that isn't evaluated, whose code is removed: sizeof (*p) in p's
** own initialiser loads p, whose place on the stack isn't set until its
** value is pushed, and refused it as a local out of reach
** (plans/oocc-on-oo2.md, the oocc bug)
*/
{
    if (Unevaluated == 0) {
        Error ("The native 65816 back end can't compile %s yet (oocc C1)", What);
    }
}



unsigned ArgSlot (const Type* T)
/* The bytes an argument of type T takes on the stack (section 3): 2 or 4, or
** a struct or union of another size than 1, 2 or 4 bytes, its size padded to
** an even number
*/
{
    unsigned Size = SizeOf (T);
    if (Size <= 2) {
        return 2;
    } else if (Size <= 4) {
        return 4;
    }
    if (IsClassInt (T) && Size == 8) {
        /* oocc#123: a long long, on the stack only */
        return 8;
    }
    if (!IsPassByRefType (T)) {
        g_todo ("an argument of more than 4 bytes");
        return 4;
    }
    return (Size + 1) & ~1U;
}



int FirstInRegister (const FuncDesc* D)
/* True if D's first argument comes in A (and X) rather than on the stack: not
** for a variadic function, nor one whose struct or union result comes back by
** a hidden address (which is in A instead, HiddenRet), nor when that argument
** is a struct or union copied into the argument area (of another size than 1,
** 2 or 4 bytes)
*/
{
    return D->ParamCount > 0 && (D->Flags & (FD_VARIADIC | FD_HIDDEN_RET)) == 0 &&
           !IsPassByRefType (D->SymTab->SymHead->Type) &&
           !IsRankLongLong (D->SymTab->SymHead->Type);     /* oocc#123: never in A */
}



int HiddenRet (const Type* FuncType)
/* True if the function of type FuncType (or a pointer to one) returns a
** struct or union of another size than 1, 2 or 4 bytes, by a hidden address
** (sections 3 and 4): the caller makes the space and passes its address in A
** (A and X in the large data model), every argument on the stack, and the
** callee returns that address the same way. Marks the function's descriptor,
** for FirstInRegister.
*/
{
    FuncDesc*   D = GetFuncDesc (FuncType);
    const Type* R = GetFuncReturnType (FuncType);
    /* Which sizes come back in A (and X); every other by the hidden address.
    ** 3 bytes by the hidden address waits on the owner's answer (oocc#17):
    ** to return them in A and X instead, add "&& SizeOf (R) != 3" here and
    ** give 3 bytes a replacement type (GetStructReplacementType).
    */
    if (IsClassStruct (R) && !IsIncompleteESUType (R) && IsPassByRefType (R)) {
        D->Flags |= FD_HIDDEN_RET;
        return 1;
    }
    if (IsClassInt (R) && IsRankLongLong (R)) {
        /* oocc#123: a long long result too, as every result over 4 bytes */
        D->Flags |= FD_HIDDEN_RET;
        return 1;
    }
    return 0;
}



static unsigned TypeBytes (CGFlags Flags)
/* oocc#127: the bytes a store of this type writes (UnrollWrite) */
{
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:   return 1;
        case CF_INT:    return 2;
        case CF_LLONG:  return 8;       /* oocc#123 */
        default:        return 4;
    }
}



static unsigned PushSize (CGFlags Flags)
/* The bytes a push of this type takes: cc65's sizes, a char pushed as a char
** being one byte.
*/
{
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:   return (Flags & CF_FORCECHAR)? 1 : 2;
        case CF_INT:    return 2;
        case CF_LONG:   return 4;
        case CF_LLONG:  return 8;       /* oocc#123 */
        default:        g_todo ("this type"); return 2;
    }
}



/* Argument frames whose size isn't known yet (a variadic call, a call without
** a prototype): made before the arguments are parsed, with the size a
** placeholder, __va<Id>, in every operand that reaches past the frame (cc65's
** offsets at or above Base); g_argframe_end puts the size in once the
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
** put in at its exit (g_leave), when every temporary is known. With none,
** the frame's code is taken out again, and the function is as it was.
*/
static unsigned TmpSize;        /* The bytes of temporaries made so far */
/* 1.5: a temporary (g_tmpaddr's struct copy, g_tmpspace's struct result)
** lives only until its full expression ends (g_tmpfree), so each statement's
** are made again from the same place: TmpTop is where the next one goes, and
** TmpSize the most ever used (oocc#8, J4: g_tmpaddr's kept theirs until the
** function returned, each a slot of its own).
*/
static unsigned TmpTop;
/* oocc#213: the block-scope compound literals' objects are in the frame of
** temporaries too (C99 6.5.2.5p6, automatic storage), each a place of its own
** for the whole call: being in the function's frame, each call has its own.
** LitTop is the top of them, which a full expression's end keeps
** (g_tmpfree). A place isn't made again for a later block's literal: a goto
** back into an earlier block, or a do statement's body run again after its
** condition, would evaluate that block's literal while one evaluated later is
** still in use.
*/
static unsigned LitTop;
static unsigned LitNextId;      /* oocc#213: the last placeholder's, __clN */
static void TmpRegionOpen (void);
static unsigned TmpRegionClose (void);

/* oocc#123: the 64-bit operations, below (with the temporaries) */
static int IsLL (CGFlags Flags);
static void LLConst (UIValT Val);
static void LLTest (void);
static void LLLoadSR (int Offs, CGFlags Flags);
static void LLStoreSR (int Offs);
static void LLLoadAbs (CGFlags Flags, uintptr_t Label, long Offs);
static void LLStoreAbs (CGFlags Flags, uintptr_t Label, long Offs);
static void LLLoadInd (CGFlags Flags, unsigned Offs);
static void LLStoreInd (CGFlags Flags, unsigned Offs);
static void LLPush (CGFlags Flags, UIValT Val);
static void LLArith (CGFlags Flags, UIValT Val, const char* First, const char* Insn);
static void LLNeg (void);
static void LLCom (void);
static void LLShift (CGFlags Flags, UIValT Val, int Left);
static int LLLog2 (UIValT Val);
static void LLHelper (CGFlags Flags, UIValT Val, const char* Name);
enum { MD_MUL, MD_DIV, MD_MOD };     /* oocc#293: -muldiv's operations */
static void MD16 (CGFlags Flags, UIValT Val, int Op);
static void MD32 (CGFlags Flags, UIValT Val, int Op);
static void MD64 (CGFlags Flags, UIValT Val, int Op);
static void LLAddEqLocal (CGFlags Flags, int Offs, UIValT Val, int Sub);
static void LLAddEqStatic (CGFlags Flags, uintptr_t Label, long Offs, UIValT Val, int Sub);
static void LLAddEqInd (CGFlags Flags, unsigned Offs, UIValT Val, int Sub);
static void LLTosNarrow (unsigned Size);
static void LLSwap (void);
static void LLSwitch (Collection* Nodes, unsigned Depth, UIValT Prefix);
static void MarkVolatile (CGFlags Flags);
static void FarLoad (CGFlags Flags, unsigned Offs);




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
        g_todo ("a local more than 255 bytes from the stack pointer");
        D = 1;
    }
    return StackOperand ((unsigned) D, Offs);
}



static void ExtendChar (CGFlags Flags)
/* Extend the char in A's low byte to 16 bits by its type */
{
    AddCodeLine ("and #$00FF");
    if ((Flags & CF_UNSIGNED) == 0) {
        AddCodeLine ("eor #$0080");
        AddCodeLine ("sec");
        AddCodeLine ("sbc #$0080");
    }
}



static void KeepChar (CGFlags Flags)
/* After a char's 8-bit store: the primary, if kept, is the char as stored,
** extended (the 16-bit value in A may have carried past 8 bits).
*/
{
    if ((Flags & CF_NOKEEP) == 0) {
        ExtendChar (Flags);
    }
}



/* Frames over 255 bytes (spec/abi-65816.md section 6, oocc#16): n,s reaches
** 255 bytes, so an operand further from S is reached by its address, made by
** TSC, CLC, ADC #n into a scratch pseudo-register, then (r0) and (r0),y in
** the small data model (DBR is 0), [r0] and [r0],y with r0+2 = 0 in the large
** one (the stack is in bank 0; DBR need not be). Only an operand past 255
** takes this way, so a function whose operands all reach by n,s is as it
** was. The register is r0, or r1 where r0 holds an operand already
** (g_addlocal's char, AddEqLocal). An operand whose distance passes 255 only
** when a frame's size is put in (in a variadic call's arguments, or an
** argument past the frame of temporaries) is made long then: FarExpand.
*/
typedef struct FarOp {
    char P[16];                 /* "(r0)" or "[r0]" */
    char PY[16];                /* "(r0),y" or "[r0],y": Y 2 for a long's high word */
} FarOp;



static int SRFar (int Offs, unsigned Extra)
/* True if cc65's offset Offs, plus Extra bytes, is further from S than n,s
** reaches (open frames' placeholders not counted: they only add)
*/
{
    return Offs - StackPtr + 1 + (int) Extra > 255;
}



static void FarPtr (FarOp* F, int Offs, const char* Reg, int KeepA)
/* Reg = the address of cc65's offset Offs, A kept (through Y) if KeepA; F's
** operands then reach it
*/
{
    if (KeepA) {
        AddCodeLine ("tay");
    }
    AddCodeLine ("tsc");
    AddCodeLine ("clc");
    AddCodeLine ("adc #%s", StackOperand ((unsigned) (Offs - StackPtr + 1), Offs));
    AddCodeLine ("sta %s", Reg);
    if (DataModelLarge) {
        AddCodeLine ("stz %s+2", Reg);
    }
    if (KeepA) {
        AddCodeLine ("tya");
    }
    sprintf (F->P, DataModelLarge? "[%s]" : "(%s)", Reg);
    sprintf (F->PY, DataModelLarge? "[%s],y" : "(%s),y", Reg);
}



static void FarGet (CGFlags Flags, const FarOp* F)
/* Load the local F reaches into the primary, as g_getlocal */
{
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:
            AddCodeLine ("lda %s", F->P);
            ExtendChar (Flags);
            break;
        case CF_INT:
            AddCodeLine ("lda %s", F->P);
            break;
        case CF_LONG:
            AddCodeLine ("ldy #$0002");
            AddCodeLine ("lda %s", F->PY);
            AddCodeLine ("tax");
            AddCodeLine ("lda %s", F->P);
            if (Flags & CF_TEST) {
                AddCodeLine ("ora %s", F->PY);
            }
            break;
        default:
            g_todo ("a local of this type");
            break;
    }
}



static void FarPut (CGFlags Flags, const FarOp* F)
/* Store the primary into the local F reaches, keeping it, as g_putlocal */
{
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:
            AddCodeLine ("sep #$20");
            AddCodeLine ("sta %s", F->P);
            AddCodeLine ("rep #$20");
            KeepChar (Flags);
            break;
        case CF_INT:
            AddCodeLine ("sta %s", F->P);
            break;
        case CF_LONG:
            AddCodeLine ("sta %s", F->P);
            AddCodeLine ("pha");
            AddCodeLine ("txa");
            AddCodeLine ("ldy #$0002");
            AddCodeLine ("sta %s", F->PY);
            AddCodeLine ("pla");
            break;
        default:
            g_todo ("a local of this type");
            break;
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



void g_preamble (void)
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
    /* oocc#123: the long long primary, 8 bytes (section 5): defined here,
    ** before any use, so that it assembles as direct page
    */
    AddTextLine ("rq\t= $22");
    /* The callee-saved ones, for -O's PromoteSlots (plans/r0-loop.md): only
    ** where it may run, so that other output is as it was
    */
    if (IS_Get (&Optimize) && StepOn ("PromoteSlots")) {
        AddTextLine ("r4\t= $10");
        AddTextLine ("r5\t= $14");
        AddTextLine ("r6\t= $18");
        AddTextLine ("r7\t= $1C");
        HighRegs = 1;
    }
    /* The model's marker (section 9.1): only the model's crt0 and libraries
    ** export it, so a mix of models fails to link. Forced: ca65 drops an
    ** import nothing uses.
    */
    AddTextLine ("\t.forceimport\t__oocc_model_%s", DataModelLarge? "large" : "medium");
    /* oocc#293: -muldiv's program needs lib/muldiv.lib, the unit's helpers
    ** and the start-up's check of the chipset: forced, so that a module with
    ** no multiply in it still brings the check
    */
    if (MulDiv) {
        AddTextLine ("\t.forceimport\t__oocc_muldiv");
    }
}



void g_enter (CGFlags Flags attribute ((unused)),
              unsigned ArgSize attribute ((unused)))
/* The function's entry: the first argument, if it came in A (and X), is
** pushed, so that it has a slot at cc65's offset 0 (function.c's offsets).
*/
{
    const FuncDesc* D = CurrentFunc->Desc;
    if (FirstInRegister (D)) {
        if (ArgSlot (D->SymTab->SymHead->Type) == 4) {
            AddCodeLine ("phx");
        }
        AddCodeLine ("pha");
    } else if ((D->Flags & FD_HIDDEN_RET) != 0) {
        /* The result's address, at offset 0 as a first argument would be */
        if (DataModelLarge) {
            AddCodeLine ("phx");
        }
        AddCodeLine ("pha");
    }
    TmpRegionOpen ();
}



void g_leave (void)
/* The function's exit: drop the locals and the first argument's slot, keeping
** the result in A (and X), and return.
*/
{
    const FuncDesc* D = CurrentFunc->Desc;
    unsigned ToDrop = (unsigned) -StackPtr + TmpRegionClose ();
    if (FirstInRegister (D)) {
        ToDrop += ArgSlot (D->SymTab->SymHead->Type);
    } else if ((D->Flags & FD_HIDDEN_RET) != 0) {
        ToDrop += DataModelLarge? 4 : 2;
    }
    MoveS ((int) ToDrop);
    AddCodeLine ("rtl");
}



void g_getimmed (CGFlags Flags, UIValT Val, long Offs)
/* Load a constant into the primary register */
{
    if ((Flags & CF_CONST) != 0) {
        switch (Flags & CF_TYPEMASK) {
            case CF_CHAR:
                /* Held extended to 16 bits */
                if ((Flags & CF_UNSIGNED) != 0) {
                    Val &= 0xFF;
                } else {
                    Val = (UIValT) (IValT) (signed char) Val;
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
            case CF_LLONG:
                LLConst (Val);
                break;
            default:
                g_todo ("a constant of this type");
                break;
        }
    } else if (IsLL (Flags)) {
        /* oocc#123: an address is loaded as its pointer's type, then made
        ** a long long (g_regllong)
        */
        g_todo ("an address as a long long");
    } else {
        const char* L = GetLabelName (Flags, (uintptr_t) Val, Offs);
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
                AddCodeLine ("ldx #^(%s)", GetLabelName (Flags, (uintptr_t) Val, 0));
            } else {
                AddCodeLine ("ldx #^(%s)", L);
            }
            AddCodeLine ("lda #.loword(%s)", GetLabelName (Flags, (uintptr_t) Val, Offs));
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



static void GetLocal (CGFlags Flags, int Offs, const char* Reg)
/* Load a local (an auto variable or an argument) into the primary; past n,s's
** reach, through Reg
*/
{
    if (IsLL (Flags)) {
        LLLoadSR (Offs, Flags);
        return;
    }
    if (SRFar (Offs, (Flags & CF_TYPEMASK) == CF_LONG? 2 : 0)) {
        FarOp F;
        FarPtr (&F, Offs, Reg, 0);
        FarGet (Flags, &F);
        return;
    }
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
            g_todo ("a local of this type");
            break;
    }
}



void g_getlocal (CGFlags Flags, int Offs)
/* Load a local (an auto variable or an argument) into the primary */
{
    GetLocal (Flags, Offs, "r0");
}



void g_putlocal (CGFlags Flags, int Offs, IValT Val)
/* Store the primary (or a constant) into a local, keeping the primary */
{
    UnrollWrite (Offs, TypeBytes (Flags));
    if (IsLL (Flags)) {
        if ((Flags & CF_CONST) != 0) {
            LLConst ((UIValT) Val);
        }
        LLStoreSR (Offs);
        return;
    }
    if (SRFar (Offs, (Flags & CF_TYPEMASK) == CF_LONG? 2 : 0)) {
        /* A constant loaded once the address is made; else A kept */
        FarOp F;
        FarPtr (&F, Offs, "r0", (Flags & CF_CONST) == 0);
        if ((Flags & CF_CONST) != 0) {
            g_getimmed (Flags, (UIValT) Val, 0);
        }
        FarPut (Flags, &F);
        return;
    }
    if ((Flags & CF_CONST) != 0) {
        g_getimmed (Flags, (UIValT) Val, 0);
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
            g_todo ("a local of this type");
            break;
    }
}



void g_push (CGFlags Flags, UIValT Val)
/* Push the primary, or a constant, and count it in StackPtr */
{
    unsigned Size = PushSize (Flags);
    if (IsLL (Flags)) {
        LLPush (Flags, Val);
        return;
    }
    if ((Flags & CF_CONST) != 0 && Size != 1) {
        if (Size == 4) {
            AddCodeLine ("pea $%04X", (unsigned) ((Val >> 16) & 0xFFFF));
        }
        AddCodeLine ("pea $%04X", (unsigned) (Val & 0xFFFF));
    } else {
        if ((Flags & CF_CONST) != 0) {
            g_getimmed (Flags, Val, 0);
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



void g_pullfirst (unsigned Slot)
/* Pull a call's first argument, stored at the top of its argument frame, into
** A (and X) before the JSL (expr.c's FunctionArgList).
*/
{
    AddCodeLine ("pla");
    if (Slot == 4) {
        AddCodeLine ("plx");
    }
    StackPtr += (int) Slot;
}



void g_call (CGFlags Flags attribute ((unused)), const char* Label,
             unsigned ArgSize)
/* Call a function by JSL; the first argument is in A (and X), ArgSize bytes of
** the others on the stack, which the caller pops after the call (section 3).
*/
{
    AddCodeLine ("jsl f:_%s", Label);
    MoveS ((int) ArgSize);
    StackPtr += (int) ArgSize;
}



void g_callsuper (const char* Class)
/* oocc#117: before a JSL to a Super entry of the messenger, after the pull
** into A and X (which leave Y alone): Y is the low word of the record of the
** class to search from, the asm symbol Class (spec/abi-65816.md section 14)
*/
{
    AddCodeLine ("ldy #.loword(%s)", Class);
}



void g_stksize (unsigned Size)
/* oocc#117 (R243-6): before a JSL to __objc_msgSend_stk for a result by a
** hidden address, Y is the result's size (spec/abi-65816.md section 14)
*/
{
    AddCodeLine ("ldy #$%04X", Size);
}



void g_space (int Space)
/* Make (or drop, if negative) space on the stack, keeping A and X */
{
    MoveS (-Space);
}



void g_drop (unsigned Space)
/* Drop space on the stack, keeping A and X */
{
    MoveS ((int) Space);
}



/*****************************************************************************/
/*                       C1(b): operands and operators                       */
/*****************************************************************************/



static int IsFar (CGFlags Flags)
/* oocc 1.5: true if the address an access uses is 24 bits, reached by long
** addressing: always in the large data model, and in MEDIUM for a __far
** object (CF_FAR, spec/abi-65816.md 9.10)
*/
{
    return DataModelLarge || (Flags & CF_FAR) != 0;
}



static int IsFarAbs (CGFlags Flags)
/* True for a numeric address in the large data model (or a __far object's
** in MEDIUM), or a name with CF_FARRO (oocc#265, --far-rodata): reached by f:
** (long), as its bank is its own, not DBR's (spec/abi-65816.md 9.4)
*/
{
    return (IsFar (Flags) && (Flags & CF_ADDRMASK) == CF_ABSOLUTE) || (Flags & CF_FARRO) != 0;
}



static CGFlags FarRoData (void)
/* oocc#265: CF_FARRO with --far-rodata, for the compiler's own images and
** words in read-only data (an initialiser's, a goto's late word)
*/
{
    return FarRodata? CF_FARRO : 0;
}



static const char* AbsName (CGFlags Flags, uintptr_t Label, long Offs)
/* A global's or static's operand, forced absolute ("a:"): a numeric address
** below $100 would otherwise assemble as direct page, which is D-relative.
** In the large data model a numeric address is long ("f:", IsFarAbs): only
** LDA, STA and the ALU insns take it, never LDX, STX, INC or DEC.
*/
{
    static char Buf[2 + 256];   /* "a:" and GetLabelName's, whose buffer is 256 */
    if (Flags & CF_FARRO) {
        snprintf (Buf, sizeof (Buf), "f:%s", GetLabelName (Flags, Label, Offs));
    } else if (IsFarAbs (Flags)) {
        snprintf (Buf, sizeof (Buf), "f:$%06lX", (unsigned long) (Label + Offs) & 0xFFFFFFUL);
    } else {
        snprintf (Buf, sizeof (Buf), "a:%s", GetLabelName (Flags, Label, Offs));
    }
    return Buf;
}



static int IsForcedChar (CGFlags Flags)
/* True if the primary is a char that may have junk in A's high byte */
{
    return (Flags & (CF_TYPEMASK | CF_FORCECHAR)) == (CF_CHAR | CF_FORCECHAR);
}



static void Extend (CGFlags Flags)
/* Make a forced char in A a proper 16-bit value; never a long long's, which
** is in rq (oocc#123: a 16-bit path reached by one fails here)
*/
{
    if (IsLL (Flags)) {
        Internal ("Extend: a long long (oocc#123)");
    }
    if (IsForcedChar (Flags)) {
        ExtendChar (Flags);
    }
}



static int IsL (CGFlags Flags)
/* True for a long operation */
{
    return (Flags & CF_TYPEMASK) == CF_LONG;
}



static int PtrLow (CGFlags Flags)
/* C4(e): a data pointer's arithmetic on its low word only (CF_PTRLOW, the
** large data model): the integer operand is 16 bits, and the bank is kept
*/
{
    return IsL (Flags) && (Flags & CF_PTRLOW) != 0;
}



static void PtrLowConst (UIValT Val, int Sub)
/* C4(e): A (a pointer's low word) += Val, or -=; X, the bank, kept. CLC or
** SEC as any add or subtraction has it, so C after is the ADC's or SBC's, not
** one left from before (codeopt.c's steps see C made here, not live).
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
static void LLCompare (CGFlags Flags, UIValT Val, rel_t Rel);   /* oocc#123 */

/* The 32-bit operations, at the end */
static void LongArith (CGFlags Flags, UIValT Val, const char* First, const char* Insn);
static void LongShift (CGFlags Flags, UIValT Val, int Left);
static void LongHelper (CGFlags Flags, UIValT Val, const char* Name);
static void LongNeg (void);
static void LongCom (void);
static void LongBneg (void);
static void LongCompare (CGFlags Flags, UIValT Val, rel_t Rel);
static void LongIncDec (UIValT Val, int Dec);
static void LongOpEq (CGFlags Flags, UIValT Val, int Sub);
static void Bool (unsigned LTrue);



static unsigned ConstWord (CGFlags Flags, UIValT Val)
/* A constant operand as the 16-bit value it has as an int */
{
    if (IsLL (Flags)) {
        Internal ("ConstWord: a long long (oocc#123)");
    }
    if ((Flags & CF_TYPEMASK) == CF_CHAR) {
        if (Flags & CF_UNSIGNED) {
            return (unsigned) (Val & 0xFF);
        }
        return (unsigned) ((IValT) (signed char) Val) & 0xFFFF;
    }
    return (unsigned) (Val & 0xFFFF);
}



static void PopTOS (CGFlags Flags)
/* Pull the top of the stack, pushed with these flags, into A (and X), as a
** proper 16-bit value, and count it off StackPtr.
*/
{
    unsigned Size = PushSize (Flags);
    if (IsLL (Flags)) {
        Internal ("PopTOS: a long long (oocc#123)");
    }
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



static const char* Operands (CGFlags Flags, UIValT Val)
/* Set up a 16-bit binary operation: the left operand in A, and return the
** right one as an operand: "#$nnnn" for a constant, else "r0". Without
** CF_CONST the left is on the stack, the right in the primary; with it, the
** left is in the primary.
*/
{
    static char Buf[16];
    if (IsLL (Flags)) {
        Internal ("Operands: a long long (oocc#123)");
    }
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
** g_reglong makes an unsigned value long) and no label waits for the next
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



static int OnStack (CGFlags Flags, const char* First, const char* Insn)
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



void g_add (CGFlags Flags, UIValT Val)
/* Primary = TOS + Primary, or Primary + Val for a constant */
{
    if (IsLL (Flags)) {
        LLArith (Flags, Val, "clc", "adc");
        return;
    }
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



void g_sub (CGFlags Flags, UIValT Val)
/* Primary = TOS - Primary, or Primary - Val for a constant */
{
    if (IsLL (Flags)) {
        LLArith (Flags, Val, "sec", "sbc");
        return;
    }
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



static void LongLogicConst (UIValT Val, const char* Insn)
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



static void Logic (CGFlags Flags, UIValT Val, const char* Insn)
/* Primary = TOS op Primary, or Primary op Val: and, or, eor */
{
    if (IsLL (Flags)) {
        LLArith (Flags, Val, 0, Insn);
        return;
    }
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

void g_and (CGFlags Flags, UIValT Val) { Logic (Flags, Val, "and"); }
void g_or  (CGFlags Flags, UIValT Val) { Logic (Flags, Val, "ora"); }
void g_xor (CGFlags Flags, UIValT Val) { Logic (Flags, Val, "eor"); }



static int Log2 (UIValT Val, CGFlags Flags)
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



static void Shift (CGFlags Flags, UIValT Val, int Left)
/* Primary = TOS shifted by Primary, or Primary shifted by Val */
{
    int Arith = !Left && (Flags & CF_UNSIGNED) == 0;
    const char* Insn = Left? "asl" : (Arith? "ror" : "lsr");
    if (IsLL (Flags)) {
        LLShift (Flags, Val, Left);
        return;
    }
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

void g_asl (CGFlags Flags, UIValT Val) { Shift (Flags, Val, 1); }
void g_asr (CGFlags Flags, UIValT Val) { Shift (Flags, Val, 0); }



static void Helper (CGFlags Flags, UIValT Val, const char* Name)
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



void g_mul (CGFlags Flags, UIValT Val)
/* Primary = TOS * Primary, or Primary * Val */
{
    int K;
    if (IsLL (Flags)) {
        K = LLLog2 (Val);
        if ((Flags & CF_CONST) && K > 0) {
            LLShift (Flags, (UIValT) K, 1);
        } else {
            if (MulDiv) {
                MD64 (Flags, Val, MD_MUL);
            } else {
                LLHelper (Flags, Val, "n816_mul64");
            }
        }
        return;
    }
    K = Log2 (Val, Flags);
    if (IsL (Flags)) {
        if ((Flags & CF_CONST) && K > 0) {
            LongShift (Flags, (UIValT) K, 1);
        } else {
            if (MulDiv) {
                MD32 (Flags, Val, MD_MUL);
            } else {
                LongHelper (Flags, Val, "n816_mul32");
            }
        }
        return;
    }
    if ((Flags & CF_CONST) && K > 0) {
        Extend (Flags);
        ShiftConst ("asl", (unsigned) K, 0);
    } else {
        if (MulDiv) {
            MD16 (Flags, Val, MD_MUL);
        } else {
            Helper (Flags, Val, "n816_mul16");
        }
    }
}



void g_div (CGFlags Flags, UIValT Val)
/* Primary = TOS / Primary, or Primary / Val; C's division, toward zero */
{
    int K;
    if (IsLL (Flags)) {
        K = LLLog2 (Val);
        if ((Flags & CF_CONST) && K > 0 && (Flags & CF_UNSIGNED)) {
            LLShift (Flags, (UIValT) K, 0);
        } else {
            if (MulDiv) {
                MD64 (Flags, Val, MD_DIV);
            } else {
                LLHelper (Flags, Val, (Flags & CF_UNSIGNED)? "n816_udiv64" : "n816_sdiv64");
            }
        }
        return;
    }
    K = Log2 (Val, Flags);
    if (IsL (Flags)) {
        if ((Flags & CF_CONST) && K > 0 && (Flags & CF_UNSIGNED)) {
            LongShift (Flags, (UIValT) K, 0);
        } else {
            if (MulDiv) {
                MD32 (Flags, Val, MD_DIV);
            } else {
                LongHelper (Flags, Val, (Flags & CF_UNSIGNED)? "n816_udiv32" : "n816_sdiv32");
            }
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
        if (MulDiv) {
            MD16 (Flags, Val, MD_DIV);
        } else {
            Helper (Flags, Val, (Flags & CF_UNSIGNED)? "n816_udiv16" : "n816_sdiv16");
        }
    }
}



void g_mod (CGFlags Flags, UIValT Val)
/* Primary = TOS % Primary, or Primary % Val */
{
    if (IsLL (Flags)) {
        /* ModMask's rule below, at 64 bits */
        if ((Flags & CF_CONST) && (Flags & CF_UNSIGNED) && LLLog2 (Val) > 0 &&
            IS_Get (&Optimize) && StepOn ("ModMask")) {
            LLArith (Flags, Val - 1, 0, "and");
        } else {
            if (MulDiv) {
                MD64 (Flags, Val, MD_MOD);
            } else {
                LLHelper (Flags, Val, (Flags & CF_UNSIGNED)? "n816_umod64" : "n816_smod64");
            }
        }
        return;
    }
    /* ModMask (oocc#54), under -O: an unsigned remainder by a constant 2^k,
    ** 0 < k < the width, is its low k bits, x & (2^k - 1): for any unsigned
    ** x, x = (x >> k) * 2^k + (x & (2^k - 1)), the last below 2^k. Not a
    ** signed one (-7 % 8 is -7, -7 & 7 is 1), not another constant, not a
    ** divisor in a variable.
    */
    if ((Flags & CF_CONST) && (Flags & CF_UNSIGNED) && Log2 (Val, Flags) > 0 &&
        IS_Get (&Optimize) && StepOn ("ModMask")) {
        if (IsL (Flags)) {
            LongLogicConst (Val - 1, "and");
        } else {
            Extend (Flags);
            AddCodeLine ("and #$%04X", (unsigned) (Val - 1));
        }
        return;
    }
    if (IsL (Flags)) {
        if (MulDiv) {
            MD32 (Flags, Val, MD_MOD);
        } else {
            LongHelper (Flags, Val, (Flags & CF_UNSIGNED)? "n816_umod32" : "n816_smod32");
        }
    } else {
        if (MulDiv) {
            MD16 (Flags, Val, MD_MOD);
        } else {
            Helper (Flags, Val, (Flags & CF_UNSIGNED)? "n816_umod16" : "n816_smod16");
        }
    }
}



void g_neg (CGFlags Flags)
/* Primary = -Primary */
{
    if (IsLL (Flags)) {
        LLNeg ();
        return;
    }
    if (IsL (Flags)) {
        LongNeg ();
    } else {
        Extend (Flags);
        AddCodeLine ("eor #$FFFF");
        AddCodeLine ("inc a");
    }
}



void g_com (CGFlags Flags)
/* Primary = ~Primary */
{
    if (IsLL (Flags)) {
        LLCom ();
        return;
    }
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



void g_bneg (CGFlags Flags)
/* Primary = !Primary */
{
    unsigned LTrue = GetLocalLabel ();
    if (IsLL (Flags)) {
        LLTest ();
        AddCodeLine ("beq %s", LocalLabelName (LTrue));
        Bool (LTrue);
        return;
    }
    if (IsL (Flags)) {
        LongBneg ();
        return;
    }
    Extend (Flags);
    AddCodeLine ("cmp #$0000");
    AddCodeLine ("beq %s", LocalLabelName (LTrue));
    Bool (LTrue);
}



void g_tobool (CGFlags Flags)
/* oocc#176: Primary = (Primary != 0), 0 or 1 in all 16 bits of A: a value
** converted to _Bool (C99 6.3.1.2). A zero is left as it is; Z follows A.
*/
{
    unsigned Zero = GetLocalLabel ();
    if (IsLL (Flags)) {
        /* oocc#123: 0 only if all four words are */
        LLTest ();
    } else if (IsL (Flags)) {
        /* A long's two words or'ed: 0 only if both are */
        AddCodeLine ("stx r0");
        AddCodeLine ("ora r0");
    } else {
        Extend (Flags);
        AddCodeLine ("cmp #$0000");
    }
    AddCodeLine ("beq %s", LocalLabelName (Zero));
    AddCodeLine ("lda #$0001");
    g_defcodelabel (Zero);
}



static void Compare (CGFlags Flags, UIValT Val, rel_t Rel)
/* Primary = (TOS rel Primary), or (Primary rel Val), as 0 or 1 */
{
    unsigned LTrue = GetLocalLabel ();
    unsigned LFalse = GetLocalLabel ();
    const char* Op;
    if (IsLL (Flags)) {
        LLCompare (Flags, Val, Rel);
        return;
    }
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

void g_eq (CGFlags Flags, UIValT Val) { Compare (Flags, Val, REL_EQ); }
void g_ne (CGFlags Flags, UIValT Val) { Compare (Flags, Val, REL_NE); }
void g_lt (CGFlags Flags, UIValT Val) { Compare (Flags, Val, REL_LT); }
void g_le (CGFlags Flags, UIValT Val) { Compare (Flags, Val, REL_LE); }
void g_gt (CGFlags Flags, UIValT Val) { Compare (Flags, Val, REL_GT); }
void g_ge (CGFlags Flags, UIValT Val) { Compare (Flags, Val, REL_GE); }



void g_test (CGFlags Flags)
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
        case CF_LLONG:
            LLTest ();
            break;
        default:
            g_todo ("a test of this type");
            break;
    }
}



void g_truejump (CGFlags Flags attribute ((unused)), unsigned Label)
/* Jump to Label if the zero flag is clear */
{
    AddCodeLine ("jne %s", LocalLabelName (Label));
}

void g_falsejump (CGFlags Flags attribute ((unused)), unsigned Label)
/* Jump to Label if the zero flag is set */
{
    AddCodeLine ("jeq %s", LocalLabelName (Label));
}

void g_branch (unsigned Label)
/* Branch unconditionally to Label by BRA. Use this function, instead of
** g_jump(), only where it is certain that the label cannot be farther away
** from the branch than -128/+127 bytes.
*/
{
    AddCodeLine ("bra %s", LocalLabelName (Label));
}



void g_inc (CGFlags Flags, UIValT Val)
/* Primary += Val */
{
    if (IsLL (Flags)) {
        LLArith (Flags | CF_CONST, Val, "clc", "adc");
        return;
    }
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



void g_dec (CGFlags Flags, UIValT Val)
/* Primary -= Val */
{
    if (IsLL (Flags)) {
        LLArith (Flags | CF_CONST, Val, "sec", "sbc");
        return;
    }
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



void g_regint (CGFlags From)
/* Make the primary an int: a forced char is extended; a long's low word is
** already in A. oocc#123: a long long's low word is loaded from rq.
*/
{
    if (IsLL (From)) {
        AddCodeLine ("lda rq");
        return;
    }
    Extend (From);
}



void g_tosint (CGFlags Flags)
/* Make the top of the stack an int */
{
    if (IsLL (Flags)) {
        LLTosNarrow (2);
        return;
    }
    if (IsL (Flags)) {
        /* The high word goes: the low word is moved up over it */
        AddCodeLine ("tay");
        AddCodeLine ("pla");
        AddCodeLine ("sta 1,s");
        AddCodeLine ("tya");
        StackPtr += 2;
    }
}



void g_save (CGFlags Flags)
/* Copy the primary to the hold register, r3. oocc#123: a long long is kept
** in rq itself: nothing between g_save and g_restore changes rq (++, -- and
** += on a long long are done in place)
*/
{
    if (IsLL (Flags)) {
        return;
    }
    AddCodeLine ("sta r3");
    if ((Flags & CF_TYPEMASK) == CF_LONG) {
        AddCodeLine ("stx r3+2");
    }
}



void g_restore (CGFlags Flags)
/* Copy the hold register, r3, to the primary */
{
    if (IsLL (Flags)) {
        return;
    }
    if ((Flags & CF_TYPEMASK) == CF_LONG) {
        AddCodeLine ("ldx r3+2");
    }
    AddCodeLine ("lda r3");
}



void g_swap (CGFlags Flags)
/* Swap the primary and the top of the stack (both of these flags) */
{
    if (IsLL (Flags)) {
        LLSwap ();
        return;
    }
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
            g_todo ("a swap of chars pushed as chars");
            break;
    }
}



/*****************************************************************************/
/*                     C1(b): memory: statics and pointers                   */
/*****************************************************************************/



void g_getstatic (CGFlags Flags, uintptr_t Label, long Offs)
/* Load a global or static into the primary (absolute: DBR is 0) */
{
    const char* L;
    if (IsLL (Flags)) {
        LLLoadAbs (Flags, Label, Offs);
        return;
    }
    L = AbsName (Flags, Label, Offs);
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
            g_todo ("a global of this type");
            break;
    }
}



void g_putstatic (CGFlags Flags, uintptr_t Label, long Offs)
/* Store the primary into a global or static, keeping the primary */
{
    const char* L;
    if (IsLL (Flags)) {
        LLStoreAbs (Flags, Label, Offs);
        return;
    }
    L = AbsName (Flags, Label, Offs);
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
            g_todo ("a global of this type");
            break;
    }
}



static void MarkVolatile (CGFlags Flags)
/* With CF_VOLATILE, the load just output is marked CEF_VOLATILE, so no
** optimizer step removes it (oocc#148; oocc#152, the near loads too)
*/
{
    if (Flags & CF_VOLATILE) {
        CS_GetEntry (CS->Code, CS_GetEntryCount (CS->Code) - 1)->Flags |= CEF_VOLATILE;
    }
}



static void FarLoad (CGFlags Flags, unsigned Offs)
/* C4(e): A = the word at r0's 24-bit pointer plus Offs: [r0] for Offs 0
** (no LDY: 3 cycles less), else [r0],y. With CF_VOLATILE, the load is marked
** CEF_VOLATILE, so no optimizer step removes it (oocc#148)
*/
{
    if (Offs == 0) {
        AddCodeLine ("lda [r0]");
    } else {
        AddCodeLine ("ldy #$%04X", Offs);
        AddCodeLine ("lda [r0],y");
    }
    MarkVolatile (Flags);
}



static void FarGetind (CGFlags Flags, unsigned Offs)
/* g_getind in the large data model: the pointer (A/X) into r0, the object
** read by [r0],y ([r0] at offset 0)
*/
{
    AddCodeLine ("sta r0");
    AddCodeLine ("stx r0+2");
    switch (Flags & CF_TYPEMASK) {
        case CF_CHAR:
            FarLoad (Flags, Offs);
            ExtendChar (Flags);
            break;
        case CF_INT:
            FarLoad (Flags, Offs);
            break;
        case CF_LONG:
            FarLoad (Flags, (Offs + 2) & 0xFFFF);
            AddCodeLine ("tax");
            FarLoad (Flags, Offs);
            if (Flags & CF_TEST) {
                AddCodeLine ("stx r1");
                AddCodeLine ("ora r1");
            }
            break;
        default:
            g_todo ("an access of this type through a pointer");
            break;
    }
}



void g_getind (CGFlags Flags, unsigned Offs)
/* Load the object at the address in the primary, plus Offs: indexed by Y
** from Offs (C3(b)), as the data is in bank 0 with DBR 0 (it was stored to
** r0 and read by (r0),y, twice the cycles)
*/
{
    if (IsLL (Flags)) {
        LLLoadInd (Flags, Offs);
        return;
    }
    if (IsFar (Flags) && (Flags & CF_DATABANK) == 0) {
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
            MarkVolatile (Flags);
            ExtendChar (Flags);
            break;
        case CF_INT:
            AddCodeLine ("lda a:$%04X,y", Offs);
            MarkVolatile (Flags);
            break;
        case CF_LONG:
            AddCodeLine ("ldx a:$%04X,y", (Offs + 2) & 0xFFFF);
            MarkVolatile (Flags);
            AddCodeLine ("lda a:$%04X,y", Offs);
            MarkVolatile (Flags);
            if (Flags & CF_TEST) {
                AddCodeLine ("stx r1");
                AddCodeLine ("ora r1");
            }
            break;
        default:
            g_todo ("an access of this type through a pointer");
            break;
    }
}



static void FarPutind (CGFlags Flags, unsigned Offs)
/* g_putind in the large data model: the address (4 bytes) pulled into r0,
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
            g_todo ("a store of this type through a pointer");
            break;
    }
    StackPtr += 4;
}



void g_putind (CGFlags Flags, unsigned Offs)
/* Store the primary at the address on the top of the stack, plus Offs; pop
** the address. The primary is kept.
*/
{
    if (IsLL (Flags)) {
        LLStoreInd (Flags, Offs);
        return;
    }
    if (IsFar (Flags) && (Flags & CF_DATABANK) == 0) {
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
            g_todo ("a store of this type through a pointer");
            break;
    }
    AddCodeLine ("ply");
    StackPtr += 2;
    if (DataModelLarge) {
        AddCodeLine ("ply");
        StackPtr += 2;
    }
}



static const char* AddrOffs (CGFlags Flags, int Offs)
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



void g_leasp (CGFlags Flags, int Offs)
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



void g_addaddr_local (CGFlags Flags, int Offs)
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



void g_addaddr_static (CGFlags Flags, uintptr_t Label, long Offs)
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
        ** clc, adc, tay stay together for TableIndex (codeopt.c).
        ** GetLabelName's buffer is static: each name is used before the next.
        */
        AddCodeLine ("ldx #^(%s)", GetLabelName (Flags, Label, 0));
        AddCodeLine ("clc");
        AddCodeLine ("adc #.loword(%s)", GetLabelName (Flags, Label, Offs));
        return;
    }
    if (IsFar (Flags)) {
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
    /* an offset outside the object: its low 16 bits, as g_getimmed */
    AddCodeLine (Offs < 0 || (Flags & CF_OBJBANK) != 0? "adc #.loword(%s)" : "adc #%s", L);
}



void g_addlocal (CGFlags Flags, int Offs)
/* Primary += a local's value */
{
    if (IsL (Flags) || IsLL (Flags)) {
        /* expr.c adds only a char variable this way */
        g_todo ("a long variable added in place");
        return;
    }
    if ((Flags & CF_TYPEMASK) == CF_CHAR) {
        AddCodeLine ("sta r0");
        GetLocal (Flags & ~CF_TEST, Offs, "r1");
        AddCodeLine ("clc");
        AddCodeLine ("adc r0");
    } else if (SRFar (Offs, 0)) {
        FarOp F;
        FarPtr (&F, Offs, "r0", 1);
        AddCodeLine ("clc");
        AddCodeLine ("adc %s", F.P);
    } else {
        AddCodeLine ("clc");
        AddCodeLine ("adc %s,s", SROffs (Offs, 0));
    }
}



void g_addstatic (CGFlags Flags, uintptr_t Label, long Offs)
/* Primary += a global's or static's value */
{
    if (IsL (Flags) || IsLL (Flags)) {
        /* expr.c adds only a char variable this way */
        g_todo ("a long variable added in place");
        return;
    }
    if ((Flags & CF_TYPEMASK) == CF_CHAR) {
        AddCodeLine ("sta r0");
        g_getstatic (Flags & ~CF_TEST, Label, Offs);
        AddCodeLine ("clc");
        AddCodeLine ("adc r0");
    } else {
        AddCodeLine ("clc");
        AddCodeLine ("adc %s", AbsName (Flags, Label, Offs));
    }
}



static void OpEq (CGFlags Flags, UIValT Val, int Sub)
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



static int LongStep (CGFlags Flags, UIValT Val, int Sub,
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



static int PtrLowOpEq (CGFlags Flags, UIValT Val, int Sub,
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



static void FarAddEqLocal (CGFlags Flags, int Offs, UIValT Val, int Sub)
/* AddEqLocal for a local past n,s's reach: the right operand in r0 as there,
** the local reached through r1
*/
{
    FarOp F;
    if (PtrLow (Flags) && (Flags & CF_TEST) == 0) {
        /* PtrLowOpEq's, the bank kept */
        if ((Flags & CF_CONST) == 0) {
            AddCodeLine ("sta r0");
        }
        FarPtr (&F, Offs, "r1", 0);
        if ((Flags & CF_CONST) == 0 || (Val & 0xFFFF) != 0) {
            AddCodeLine ("lda %s", F.P);
            if (Flags & CF_CONST) {
                PtrLowConst (Val, Sub);
            } else {
                AddCodeLine (Sub? "sec" : "clc");
                AddCodeLine (Sub? "sbc r0" : "adc r0");
            }
            AddCodeLine ("sta %s", F.P);
        } else if ((Flags & CF_NOKEEP) == 0) {
            AddCodeLine ("lda %s", F.P);
        }
        if ((Flags & CF_NOKEEP) == 0) {
            AddCodeLine ("pha");
            AddCodeLine ("ldy #$0002");
            AddCodeLine ("lda %s", F.PY);
            AddCodeLine ("tax");
            AddCodeLine ("pla");
        }
        return;
    }
    if ((Flags & CF_CONST) == 0) {
        Extend (Flags);
        AddCodeLine ("sta r0");
        if (IsL (Flags)) {
            AddCodeLine ("stx r0+2");
        }
    }
    FarPtr (&F, Offs, "r1", 0);
    FarGet (Flags & ~(CF_TEST | CF_CONST), &F);
    OpEq (Flags, Val, Sub);
    FarPut (Flags & ~CF_CONST, &F);
    Extend (Flags | CF_FORCECHAR);
}



static void AddEqLocal (CGFlags Flags, int Offs, UIValT Val, int Sub)
/* A local += (or -=) the primary or Val; the result in the primary */
{
    if (IsLL (Flags)) {
        LLAddEqLocal (Flags, Offs, Val, Sub);
        return;
    }
    if (SRFar (Offs, IsL (Flags)? 2 : 0)) {
        FarAddEqLocal (Flags, Offs, Val, Sub);
        return;
    }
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
    g_getlocal ((Flags & ~(CF_TEST | CF_CONST)), Offs);
    OpEq (Flags, Val, Sub);
    g_putlocal (Flags & ~CF_CONST, Offs, 0);
    Extend (Flags | CF_FORCECHAR);
}



void g_addeqlocal (CGFlags Flags, int Offs, UIValT Val)
/* Emit += for a local variable */
{
    UnrollWrite (Offs, TypeBytes (Flags));
    AddEqLocal (Flags, Offs, Val, 0);
}



void g_subeqlocal (CGFlags Flags, int Offs, UIValT Val)
/* Emit -= for a local variable */
{
    UnrollWrite (Offs, TypeBytes (Flags));
    AddEqLocal (Flags, Offs, Val, 1);
}



static void AddEqStatic (CGFlags Flags, uintptr_t Label, long Offs,
                         UIValT Val, int Sub)
/* A global or static += (or -=) the primary or Val; the result in the primary */
{
    char Lo[300], Hi[304];
    if (IsLL (Flags)) {
        LLAddEqStatic (Flags, Label, Offs, Val, Sub);
        return;
    }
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
    g_getstatic ((Flags & ~(CF_TEST | CF_CONST)), Label, Offs);
    OpEq (Flags, Val, Sub);
    g_putstatic (Flags & ~CF_CONST, Label, Offs);
    Extend (Flags | CF_FORCECHAR);
}



void g_addeqstatic (CGFlags Flags, uintptr_t Label, long Offs,
                    UIValT Val)
/* Emit += for a static variable */
{
    AddEqStatic (Flags, Label, Offs, Val, 0);
}



void g_subeqstatic (CGFlags Flags, uintptr_t Label, long Offs,
                    UIValT Val)
/* Emit -= for a static variable */
{
    AddEqStatic (Flags, Label, Offs, Val, 1);
}



static void AddEqInd (CGFlags Flags, unsigned Offs, UIValT Val, int Sub)
/* The object at the address in the primary, plus Offs, += (or -=) Val; the
** result in the primary.
*/
{
    /* In the large data model the pointer is 24 bits, r1 to r1+2, and the
    ** object reached by [r1],y; but by (r1),y through DBR with CF_DATABANK
    ** (C4(e)), as the object is in the data bank
    */
    int Far = IsFar (Flags) && (Flags & CF_DATABANK) == 0;
    const char* R = Far? "[r1],y" : "(r1),y";
    if (IsLL (Flags)) {
        LLAddEqInd (Flags, Offs, Val, Sub);
        return;
    }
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
            /* The high word, for the value: codeopt.c's UnusedWrites drops
            ** its load where the value isn't used (FarStepHigh, oocc#164),
            ** but not a volatile pointer's (CF_VOLATILE, from DoInc and
            ** DoDec)
            */
            AddCodeLine ("pha");
            AddCodeLine ("ldy #$%04X", Offs + 2);
            AddCodeLine ("lda %s", R);
            MarkVolatile (Flags);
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



void g_addeqind (CGFlags Flags, unsigned Offs, UIValT Val)
/* Emit += for the location with address in the primary */
{
    AddEqInd (Flags, Offs, Val, 0);
}



void g_subeqind (CGFlags Flags, unsigned Offs, UIValT Val)
/* Emit -= for the location with address in the primary */
{
    AddEqInd (Flags, Offs, Val, 1);
}



static void CopyBytes (const char* Src, const char* Dst, unsigned Size)
/* Copy Size bytes from Src (absolute, or long: "f:", oocc#265) to Dst ("(r0)",
** "[r0]" or an absolute)
*/
{
    unsigned L = GetLocalLabel ();
    int      Long = strncmp (Src, "f:", 2) == 0;
    if (Size == 0) {
        return;
    }
    if (Size > 0x8000) {
        g_todo ("an initialised object of more than 32 KB");
        return;
    }
    if (Long) {
        /* Long addressing is indexed by X alone: X follows Y, and is kept */
        AddCodeLine ("phx");
    }
    AddCodeLine ("ldy #$%04X", Size - 1);
    AddCodeLine ("sep #$20");
    g_defcodelabel (L);
    if (Long) {
        AddCodeLine ("tyx");
        AddCodeLine ("lda %s,x", Src);
    } else {
        AddCodeLine ("lda %s,y", Src);
    }
    if (strcmp (Dst, "(r0)") == 0 || strcmp (Dst, "[r0]") == 0) {
        AddCodeLine ("sta %s,y", Dst);
    } else {
        AddCodeLine ("sta %s,y", Dst);
    }
    AddCodeLine ("dey");
    AddCodeLine ("bpl %s", LocalLabelName (L));
    AddCodeLine ("rep #$20");
    if (Long) {
        AddCodeLine ("plx");
    }
}



void g_initauto (unsigned Label, unsigned Size)
/* Copy a local's initial value, at the top of the stack, from static data */
{
    AddCodeLine ("tsc");
    AddCodeLine ("inc a");
    AddCodeLine ("sta r0");
    if (DataModelLarge) {
        /* The stack is in bank 0, DBR the data bank: long addressing */
        AddCodeLine ("stz r0+2");
        CopyBytes (AbsName (CF_STATIC | FarRoData (), Label, 0), "[r0]", Size);
        return;
    }
    CopyBytes (AbsName (CF_STATIC, Label, 0), "(r0)", Size);
}



void g_initstatic (unsigned InitLabel, unsigned VarLabel, unsigned Size)
/* Copy a static's initial value from static data */
{
    char Src[64];
    strcpy (Src, AbsName (CF_STATIC | FarRoData (), InitLabel, 0));
    CopyBytes (Src, AbsName (CF_STATIC, VarLabel, 0), Size);
}



void g_lateeq (unsigned Label, unsigned Val, unsigned FalseLabel)
/* oocc#248: jump to FalseLabel unless the word at a data label (defined
** later, a goto forward's) is Val; A isn't kept
*/
{
    AddCodeLine ("lda %s%s", FarRodata? "f:" : "", LocalDataLabelName (Label));
    AddCodeLine ("cmp #$%04X", Val);
    AddCodeLine ("jne %s", LocalLabelName (FalseLabel));
}



void g_lateadjustSP (unsigned Label)
/* S += the word at a data label (a goto forward out of a block), keeping A */
{
    AddCodeLine ("tay");
    AddCodeLine ("tsc");
    AddCodeLine ("clc");
    AddCodeLine ("adc %s%s", FarRodata? "f:" : "", LocalDataLabelName (Label));
    AddCodeLine ("tcs");
    AddCodeLine ("tya");
}



void g_copy (CGFlags Flags, unsigned Size)
/* Copy Size bytes to the address under the top of the stack from the one at
** the top, popping both; the destination's address is left in the primary
** (as memcpy's result).
*/
{
    unsigned L = GetLocalLabel ();
    /* In the large data model each address is 4 bytes, the copy by long
    ** addressing, and the result's bank in X; so in MEDIUM with CF_FAR, both
    ** addresses made far (spec/abi-65816.md 9.10)
    */
    int Far = IsFar (Flags);
    AddCodeLine ("pla");
    AddCodeLine ("sta r1");
    if (Far) {
        AddCodeLine ("pla");
        AddCodeLine ("sta r1+2");
    }
    AddCodeLine ("pla");
    AddCodeLine ("sta r0");
    StackPtr += 4;
    if (Far) {
        AddCodeLine ("pla");
        AddCodeLine ("sta r0+2");
        StackPtr += 4;
    }
    if (Size == 0) {
        return;
    }
    if (Size > 0x8000) {
        g_todo ("a copy of more than 32 KB");
        return;
    }
    AddCodeLine ("ldy #$%04X", Size - 1);
    AddCodeLine ("sep #$20");
    g_defcodelabel (L);
    AddCodeLine (Far? "lda [r1],y" : "lda (r1),y");
    AddCodeLine (Far? "sta [r0],y" : "sta (r0),y");
    AddCodeLine ("dey");
    AddCodeLine ("bpl %s", LocalLabelName (L));
    AddCodeLine ("rep #$20");
    AddCodeLine ("lda r0");
    if (Far) {
        AddCodeLine ("ldx r0+2");
    }
}



static void CopyToStack (CGFlags Flags, const char* D, unsigned Size)
/* Copy Size bytes from the address in the primary (A, and X in the large data
** model, or in MEDIUM with CF_FAR, a __far source) to the stack, D bytes
** above S (an operand, placeholders and all): the struct and union arguments
** copied into the argument area. The stack is in bank 0, so in the large
** data model r0's bank is 0.
*/
{
    unsigned L = GetLocalLabel ();
    int Far = IsFar (Flags);
    if (Size > 0x8000) {
        g_todo ("a copy of more than 32 KB");
        return;
    }
    AddCodeLine ("sta r1");
    if (Far) {
        AddCodeLine ("stx r1+2");
    }
    AddCodeLine ("tsc");
    AddCodeLine ("clc");
    AddCodeLine ("adc #%s", D);
    AddCodeLine ("sta r0");
    if (Far) {
        AddCodeLine ("stz r0+2");
    }
    AddCodeLine ("ldy #$%04X", Size - 1);
    AddCodeLine ("sep #$20");
    g_defcodelabel (L);
    AddCodeLine (Far? "lda [r1],y" : "lda (r1),y");
    AddCodeLine (Far? "sta [r0],y" : "sta (r0),y");
    AddCodeLine ("dey");
    AddCodeLine ("bpl %s", LocalLabelName (L));
    AddCodeLine ("rep #$20");
}



void g_copylocal (CGFlags Flags, unsigned Size, int Offs)
/* Copy Size bytes from the address in the primary to the stack at cc65's
** offset Offs (an argument's slot in a frame of known size); the primary
** isn't kept
*/
{
    UnrollWrite (Offs, Size);
    CopyToStack (Flags, StackOperand ((unsigned) (Offs - StackPtr + 1), Offs), Size);
}



void g_argframe_copy (CGFlags Flags, unsigned Size, unsigned At)
/* Copy Size bytes from the address in the primary into the innermost frame
** whose size isn't known yet, At bytes from its bottom (g_argframe_put's
** slot); the primary isn't kept
*/
{
    const ArgFrame* F = &ArgFrames[ArgFrameCount - 1];
    char D[16];
    sprintf (D, "%d", F->Base - StackPtr + 1 + (int) At);
    CopyToStack (Flags, D, Size);
}



/*****************************************************************************/
/*                         C1(c): 32-bit operations                          */
/*****************************************************************************/



/* A long is A (low word) and X (high word). Pushed, it is the high word then
** the low (PHX, PHA): the low word at 1,s, the high at 3,s. Each operation is
** two 16-bit ones, low word first, the carry passing between them: only TAX,
** TAY, TXA and TYA, which leave C alone, come between.
*/



static const char* LongOperands (CGFlags Flags, UIValT Val, char* Hi)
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



static void LongArith (CGFlags Flags, UIValT Val, const char* First,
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



static void LongShift (CGFlags Flags, UIValT Val, int Left)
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



static void LongHelper (CGFlags Flags, UIValT Val, const char* Name)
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



static void LongCompare (CGFlags Flags, UIValT Val, rel_t Rel)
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



static void LongIncDec (UIValT Val, int Dec)
/* A/X += Val, or -= */
{
    char Lo[16], Hi[16];
    sprintf (Lo, "#$%04X", (unsigned) (Val & 0xFFFF));
    sprintf (Hi, "#$%04X", (unsigned) ((Val >> 16) & 0xFFFF));
    LongPair (Dec? "sec" : "clc", Dec? "sbc" : "adc", Lo, Hi);
}




static void LongOpEq (CGFlags Flags, UIValT Val, int Sub)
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



void g_reglong (CGFlags From)
/* Make the primary a long: X = 0, or the sign of A */
{
    if (IsLL (From)) {
        /* oocc#123: a long long's low half, from rq */
        AddCodeLine ("ldx rq+2");
        AddCodeLine ("lda rq");
        return;
    }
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



void g_toslong (CGFlags Flags)
/* Make the int at the top of the stack a long, keeping the primary */
{
    if (IsLL (Flags)) {
        /* oocc#123: a long long's low half */
        LLTosNarrow (4);
        return;
    }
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



void g_callind (unsigned PullSlot, unsigned ArgSize, int RetTmp)
/* Call the function whose address is in A/X through r0 and __callr0 (section
** 7): the address into r0, then the first argument, PullSlot bytes at the
** top of the stack (0: none), into A (and X), or, if RetTmp isn't negative,
** the address of the result's space g_tmpspace made there (HiddenRet);
** ArgSize bytes of the others stay on the stack, popped after the call.
*/
{
    AddCodeLine ("sta r0");
    AddCodeLine ("stx r0+2");
    if (RetTmp >= 0) {
        g_tmpspaceaddr ((unsigned) RetTmp);
    } else if (PullSlot) {
        g_pullfirst (PullSlot);
    }
    AddCodeLine ("jsl f:__callr0");
    MoveS ((int) ArgSize);
    StackPtr += (int) ArgSize;
}



/*****************************************************************************/
/*                              C1(d): switch                                */
/*****************************************************************************/



static void SwitchCases (Collection* Nodes, unsigned Depth, unsigned Size,
                         UIValT Prefix)
/* Compare the selector with each case in the tree (one level a byte, the
** most significant first) and jump to the case's label if equal.
*/
{
    unsigned I;
    for (I = 0; I < CollCount (Nodes); ++I) {
        CaseNode* N = CollAtUnchecked (Nodes, I);
        UIValT V = (Prefix << 8) | CN_GetValue (N);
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



void g_switch (Collection* Nodes, unsigned DefaultLabel, unsigned Depth)
/* A switch: the selector in A (and X), Depth its size in bytes; each case
** compared in turn, then the default. A char's high byte is masked off, as
** its cases are byte values.
*/
{
    if (Depth == 8) {
        /* oocc#123: a long long selector, in rq */
        LLSwitch (Nodes, Depth, 0);
        AddCodeLine ("jmp %s", LocalLabelName (DefaultLabel));
        return;
    }
    if (Depth != 1 && Depth != 2 && Depth != 4) {
        g_todo ("a switch on this type");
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



unsigned g_argframe_begin (void)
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



void g_argframe_put (CGFlags Flags, unsigned At)
/* Store the primary (an int or a long) into the innermost frame's slot At
** bytes from its bottom; the primary isn't kept.
*/
{
    const ArgFrame* F = &ArgFrames[ArgFrameCount - 1];
    int D = F->Base - StackPtr + 1 + (int) At;
    if (D < 1) {
        g_todo ("an argument below the stack pointer");
        return;
    }
    if (IsLL (Flags)) {
        /* oocc#123: rq into its 8-byte slot, word by word */
        unsigned I;
        if (D + 6 > 255) {
            AddCodeLine ("tsc");
            AddCodeLine ("clc");
            AddCodeLine ("adc #%d", D);
            AddCodeLine ("sta r0");
            if (DataModelLarge) {
                AddCodeLine ("stz r0+2");
            }
            for (I = 0; I < 4; ++I) {
                AddCodeLine ("ldy #$%04X", 2 * I);
                AddCodeLine ("lda rq+%u", 2 * I);
                AddCodeLine (DataModelLarge? "sta [r0],y" : "sta (r0),y");
            }
        } else {
            for (I = 0; I < 4; ++I) {
                AddCodeLine ("lda rq+%u", 2 * I);
                AddCodeLine ("sta %d,s", D + 2 * (int) I);
            }
        }
        return;
    }
    if (D + ((Flags & CF_TYPEMASK) == CF_LONG? 2 : 0) > 255) {
        /* Past n,s's reach (a call's arguments of more than 255 bytes):
        ** through r0, as FarPtr, the frame's own operand a number
        */
        AddCodeLine ("tay");
        AddCodeLine ("tsc");
        AddCodeLine ("clc");
        AddCodeLine ("adc #%d", D);
        AddCodeLine ("sta r0");
        if (DataModelLarge) {
            AddCodeLine ("stz r0+2");
        }
        AddCodeLine ("tya");
        AddCodeLine (DataModelLarge? "sta [r0]" : "sta (r0)");
        if ((Flags & CF_TYPEMASK) == CF_LONG) {
            AddCodeLine ("txa");
            AddCodeLine ("ldy #$0002");
            AddCodeLine (DataModelLarge? "sta [r0],y" : "sta (r0),y");
        }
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
    /* (an n,s operand now past 255 is made long by FarExpand) */
    snprintf (Buf, sizeof (Buf), "%lu%s", N, Rest);
    CE_SetArg (E, Buf);
    return 1;
}



static unsigned FarExpand (CodeSeg* S, unsigned I)
/* Entry I, if its operand is n,s with n a number past 255 (a frame's size
** put into it made it so), reaches it by its address instead, in r2: the
** runtime helpers' scratch, which compiled code holds nothing in, so that
** what the entry's neighbours hold in A, X, Y, the flags, r0, r1 and r3 is
** kept:
**
**      php
**      pha
**      tsc
**      clc
**      adc     #n+3
**      sta     r2
**      stz     r2+2            (large data model)
**      pla
**      plp
**      op      (r2)            ([r2] in the large data model)
**
** An 8-bit store (g_putlocal's char, "sep #$20; sta n,s") has it before the
** SEP. Returns the number of entries added.
*/
{
    static const opc_t Pre[] = { OP65_PHP, OP65_PHA, OP65_TSC, OP65_CLC };
    CodeEntry* E = CS_GetEntry (S, I);
    CodeEntry* N;
    unsigned   At = I;
    unsigned   Added = 0;
    unsigned   K;
    char*      End;
    unsigned long D;
    char Buf[32];
    if (E->AM != AM65_SR || E->Arg == 0 || !IsDigit (E->Arg[0])) {
        return 0;
    }
    D = strtoul (E->Arg, &End, 10);
    if (*End != '\0' || D <= 255) {
        return 0;
    }
    if (D > 0xFFFC) {
        g_todo ("a local more than 64 KB from the stack pointer");
        return 0;
    }
    if (I > 0 && CS_GetEntry (S, I - 1)->OPC == OP65_SEP) {
        At = I - 1;
    }
    for (K = 0; K < sizeof (Pre) / sizeof (Pre[0]); ++K) {
        N = NewCodeEntry (Pre[K], AM65_IMP, 0, 0, E->LI);
        CS_InsertEntry (S, N, At + Added++);
    }
    sprintf (Buf, "$%04lX", D + 3);
    CS_InsertEntry (S, NewCodeEntry (OP65_ADC, AM65_IMM, Buf, 0, E->LI), At + Added++);
    CS_InsertEntry (S, NewCodeEntry (OP65_STA, AM65_ABS, "r2", 0, E->LI), At + Added++);
    if (DataModelLarge) {
        CS_InsertEntry (S, NewCodeEntry (OP65_STZ, AM65_ABS, "r2+2", 0, E->LI), At + Added++);
    }
    CS_InsertEntry (S, NewCodeEntry (OP65_PLA, AM65_IMP, 0, 0, E->LI), At + Added++);
    CS_InsertEntry (S, NewCodeEntry (OP65_PLP, AM65_IMP, 0, 0, E->LI), At + Added++);
    /* The labels on the first entry moved go on the first one made */
    CS_MoveLabels (S, CS_GetEntry (S, At + Added), CS_GetEntry (S, At));
    /* The entry itself, through r2 */
    N = NewCodeEntry (E->OPC, DataModelLarge? AM65_ZP_INDL : AM65_ZP_IND, "r2", 0, E->LI);
    CS_InsertEntry (S, N, I + Added + 1);
    CS_MoveLabels (S, E, N);
    CS_DelEntry (S, I + Added);
    return Added;
}



void g_argframe_end (unsigned Size)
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
        if (ReplacePlaceholder (CS_GetEntry (CS->Code, I), Name, Size)) {
            I += FarExpand (CS->Code, I);
        }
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
    TmpTop = 0;
    LitTop = 0;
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
            if (ReplacePlaceholder (E, Name, TmpSize)) {
                unsigned Added = FarExpand (CS->Code, I);
                I     += Added;
                Count += Added;
            }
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
            {
                unsigned Added = FarExpand (CS->Code, I);
                I     += Added;
                Count += Added;
            }
        }
    }
    return TmpSize;
}



const char* g_tmpname (void)
/* The placeholder of the function's frame of temporaries, for an asm
** statement's offset of a local past it (asmstmt.c's %o)
*/
{
    static char Name[32];
    sprintf (Name, "__va%u", ArgFrames[0].Id);
    return Name;
}



static void TmpOperand (unsigned At, char* Lo, char* Hi)
/* The stack-relative operands of the temporary At bytes into the frame of
** them, and of its third byte, past every argument frame made since: their
** placeholders (each buffer 160 bytes)
*/
{
    int      D = ArgFrames[0].Base - StackPtr + 1 + (int) At;
    int      LoLen, HiLen;
    unsigned I;
    LoLen = sprintf (Lo, "%d", D);
    HiLen = sprintf (Hi, "%d", D + 2);
    for (I = 1; I < ArgFrameCount && LoLen < 140; ++I) {
        LoLen += sprintf (Lo + LoLen, "+__va%u", ArgFrames[I].Id);
        HiLen += sprintf (Hi + HiLen, "+__va%u", ArgFrames[I].Id);
    }
}



static void TmpAddr (const char* Lo)
/* The address of the temporary whose operand is Lo into the primary (the
** stack is in bank 0: in the large data model X is 0, spec/abi-65816.md 9.3)
*/
{
    AddCodeLine ("tsc");
    AddCodeLine ("clc");
    AddCodeLine ("adc #%s", Lo);
    if (DataModelLarge) {
        AddCodeLine ("ldx #$0000");
    }
}



void g_tmpaddr (CGFlags Flags)
/* oocc (H2): the primary, a struct of 1, 2 or 4 bytes carried in A (and X)
** as a value of the type Flags gives, is put into a new temporary in the
** function's frame of them; the primary is then its address (the stack is in
** bank 0: in the large data model X is 0, spec/abi-65816.md 9.3). It lives
** until the end of the full expression that made it (C11 6.2.4p8), through
** any call made in it (g_tmpfree).
*/
{
    unsigned Size = (Flags & CF_TYPEMASK) == CF_LONG? 4 : 2;
    int      D    = ArgFrames[0].Base - StackPtr + 1 + (int) TmpTop;
    if (IsLL (Flags)) {
        Internal ("g_tmpaddr: a long long (oocc#123)");
    }
    char     Lo[160];
    char     Hi[160];
    if (ArgFrameCount < 1) {
        Internal ("No frame of temporaries");
    }
    if (D < 1) {
        g_todo ("a temporary below the stack pointer");
        return;
    }
    TmpOperand (TmpTop, Lo, Hi);
    if (D + (int) Size - 2 > 255) {
        /* Past n,s's reach: its address first, into r0 (as FarPtr), the
        ** value stored through it, and the address the primary
        */
        AddCodeLine ("tay");
        AddCodeLine ("tsc");
        AddCodeLine ("clc");
        AddCodeLine ("adc #%s", Lo);
        AddCodeLine ("sta r0");
        if (DataModelLarge) {
            AddCodeLine ("stz r0+2");
        }
        AddCodeLine ("tya");
        AddCodeLine (DataModelLarge? "sta [r0]" : "sta (r0)");
        if (Size == 4) {
            AddCodeLine ("txa");
            AddCodeLine ("ldy #$0002");
            AddCodeLine (DataModelLarge? "sta [r0],y" : "sta (r0),y");
        }
        AddCodeLine ("lda r0");
        if (DataModelLarge) {
            AddCodeLine ("ldx #$0000");
        }
    } else {
        AddCodeLine ("sta %s,s", Lo);
        if (Size == 4) {
            AddCodeLine ("txa");
            AddCodeLine ("sta %s,s", Hi);
        }
        TmpAddr (Lo);
    }
    TmpTop += Size;
    if (TmpSize < TmpTop) {
        TmpSize = TmpTop;
    }
}



unsigned g_tmpspace (unsigned Size)
/* 1.5: Size bytes in the function's frame of temporaries, for a struct
** result's space (HiddenRet), living until the end of its full expression
** (g_tmpfree); returns where they are, for g_tmpspaceaddr. Size is made even.
*/
{
    unsigned At = TmpTop;
    if (ArgFrameCount < 1) {
        Internal ("No frame of temporaries");
    }
    TmpTop += (Size + 1) & ~1U;
    if (TmpSize < TmpTop) {
        TmpSize = TmpTop;
    }
    return At;
}



void g_tmpspaceaddr (unsigned At)
/* 1.5: the address of g_tmpspace's bytes at At into the primary. Made by
** TSC and ADC, it reaches any distance from S.
*/
{
    char Lo[160];
    char Hi[160];
    if (ArgFrameCount < 1) {
        Internal ("No frame of temporaries");
    }
    TmpOperand (At, Lo, Hi);
    TmpAddr (Lo);
}



void g_tmpfree (void)
/* 1.5: a full expression has ended: its temporaries' bytes are free again
** (oocc#213: not the compound literals' objects, which live to their block's
** end)
*/
{
    TmpTop = LitTop;
}



unsigned g_tmplit (unsigned Size)
/* oocc#213: Size bytes in the function's frame of temporaries for a
** block-scope compound literal's object, kept to the function's return, past
** the end of the full expression that made it (LitTop); returns where they
** are. Size is made even.
*/
{
    unsigned At = g_tmpspace (Size);
    LitTop = TmpTop;
    return At;
}



void g_inittmp (unsigned Label, unsigned At, unsigned Size)
/* oocc#213: copy Size bytes of static data at Label into the temporary At
** (g_tmplit's), as g_initauto does a local's
*/
{
    char Lo[160];
    char Hi[160];
    if (ArgFrameCount < 1) {
        Internal ("No frame of temporaries");
    }
    TmpOperand (At, Lo, Hi);
    TmpAddr (Lo);
    AddCodeLine ("sta r0");
    if (DataModelLarge) {
        AddCodeLine ("stz r0+2");
        CopyBytes (AbsName (CF_STATIC | FarRoData (), Label, 0), "[r0]", Size);
        return;
    }
    CopyBytes (AbsName (CF_STATIC, Label, 0), "(r0)", Size);
}



unsigned g_tmplitbegin (void)
/* oocc#213: a compound literal's list is read: its object's place, not known
** until its size is (an array of unknown size), is a placeholder (__clN) in
** the stores g_puttmp makes for it, put in by g_tmplitplace; returns N
*/
{
    return ++LitNextId;
}



void g_puttmp (CGFlags Flags, unsigned Id, unsigned Offs)
/* oocc#213: store the primary, not kept, Offs bytes into the object of the
** compound literal whose list g_tmplitbegin gave Id, its place to come
*/
{
    char     Lo[200];
    unsigned Size = TypeBytes (Flags);
    unsigned I;
    if (ArgFrameCount < 1) {
        Internal ("No frame of temporaries");
    }
    for (I = 0; I < Size; I += 2) {
        /* The operand of byte Offs + I: n,s, and n made long by FarExpand
        ** if the place put in makes it pass 255
        */
        char Hi[160];
        int  Len;
        TmpOperand (Offs + I, Lo, Hi);
        Len = (int) strlen (Lo);
        sprintf (Lo + Len, "+__cl%u", Id);
        if (IsLL (Flags)) {
            AddCodeLine ("lda rq+%u", I);
            AddCodeLine ("sta %s,s", Lo);
            continue;
        }
        switch (Flags & CF_TYPEMASK) {
            case CF_CHAR:
                AddCodeLine ("sep #$20");
                AddCodeLine ("sta %s,s", Lo);
                AddCodeLine ("rep #$20");
                break;
            case CF_INT:
                AddCodeLine ("sta %s,s", Lo);
                break;
            case CF_LONG:
                if (I == 0) {
                    AddCodeLine ("sta %s,s", Lo);
                } else {
                    AddCodeLine ("txa");
                    AddCodeLine ("sta %s,s", Lo);
                }
                break;
            default:
                g_todo ("a temporary of this type");
                return;
        }
    }
}



void g_tmplitplace (unsigned Id, unsigned At)
/* oocc#213: the compound literal's object whose list g_tmplitbegin gave Id is
** at At in the frame of temporaries (g_tmplit's): put it into its stores
*/
{
    char Name[32];
    unsigned I;
    sprintf (Name, "__cl%u", Id);
    for (I = 0; I < CS_GetEntryCount (CS->Code); ++I) {
        if (ReplacePlaceholder (CS_GetEntry (CS->Code, I), Name, At)) {
            I += FarExpand (CS->Code, I);
        }
    }
}



/*****************************************************************************/
/*                     oocc#123: 64-bit operations (long long)               */
/*****************************************************************************/



/* A long long is never in A or X: the primary for it is rq, 8 bytes of the
** direct page at $22 (spec/abi-65816.md section 5), low word first: rq,
** rq+2, rq+4 and rq+6. Pushed, it is 8 bytes, the low word at 1,s (pushed
** last), through A: there is no PEI in the compiler's opcode table. A binary
** operation is TOS op rq, into rq, the 8 bytes then dropped; a compare or a
** swap first pulls the TOS into r0 and r1. ++, -- and += on an object are
** done in place, so rq is kept through them (DoInc's old value, and the
** deferred ones at a sequence point: g_save of 8 bytes does nothing). The
** helpers (libsrc/rt816ll.s) take the value in rq and a count in A.
*/



static int IsLL (CGFlags Flags)
/* True for a long long operation */
{
    return (Flags & CF_TYPEMASK) == CF_LLONG;
}



static unsigned LLWord (UIValT Val, unsigned I)
/* Word I (0 the lowest) of a 64-bit constant */
{
    return (unsigned) ((Val >> (16 * I)) & 0xFFFF);
}



static void LLTest (void)
/* Z (and A) from rq: 0 only if every word is */
{
    AddCodeLine ("lda rq");
    AddCodeLine ("ora rq+2");
    AddCodeLine ("ora rq+4");
    AddCodeLine ("ora rq+6");
}



static void LLConst (UIValT Val)
/* rq = Val */
{
    unsigned I;
    for (I = 0; I < 4; ++I) {
        unsigned W = LLWord (Val, I);
        if (W == 0) {
            AddCodeLine ("stz rq+%u", 2 * I);
        } else {
            AddCodeLine ("lda #$%04X", W);
            AddCodeLine ("sta rq+%u", 2 * I);
        }
    }
}



static void LLPopR01 (void)
/* Pull the 8 bytes at the top of the stack into r0 (the low half) and r1 */
{
    AddCodeLine ("pla");
    AddCodeLine ("sta r0");
    AddCodeLine ("pla");
    AddCodeLine ("sta r0+2");
    AddCodeLine ("pla");
    AddCodeLine ("sta r1");
    AddCodeLine ("pla");
    AddCodeLine ("sta r1+2");
    StackPtr += 8;
}



static const char* R01Word (unsigned I)
/* The operand of word I of r0 and r1 */
{
    static const char* const W[4] = { "r0", "r0+2", "r1", "r1+2" };
    return W[I];
}



static void LLLoadSR (int Offs, CGFlags Flags)
/* rq = the local at cc65's offset Offs */
{
    unsigned I;
    if (SRFar (Offs, 6)) {
        FarOp F;
        FarPtr (&F, Offs, "r0", 0);
        AddCodeLine ("lda %s", F.P);
        AddCodeLine ("sta rq");
        for (I = 1; I < 4; ++I) {
            AddCodeLine ("ldy #$%04X", 2 * I);
            AddCodeLine ("lda %s", F.PY);
            AddCodeLine ("sta rq+%u", 2 * I);
        }
    } else {
        for (I = 0; I < 4; ++I) {
            AddCodeLine ("lda %s,s", SROffs (Offs, 2 * I));
            AddCodeLine ("sta rq+%u", 2 * I);
        }
    }
    if (Flags & CF_TEST) {
        LLTest ();
    }
}



static void LLStoreSR (int Offs)
/* The local at cc65's offset Offs = rq, rq kept */
{
    unsigned I;
    if (SRFar (Offs, 6)) {
        FarOp F;
        FarPtr (&F, Offs, "r0", 0);
        AddCodeLine ("lda rq");
        AddCodeLine ("sta %s", F.P);
        for (I = 1; I < 4; ++I) {
            AddCodeLine ("ldy #$%04X", 2 * I);
            AddCodeLine ("lda rq+%u", 2 * I);
            AddCodeLine ("sta %s", F.PY);
        }
    } else {
        for (I = 0; I < 4; ++I) {
            AddCodeLine ("lda rq+%u", 2 * I);
            AddCodeLine ("sta %s,s", SROffs (Offs, 2 * I));
        }
    }
}



static void LLLoadAbs (CGFlags Flags, uintptr_t Label, long Offs)
/* rq = a global or static (or one at a numeric address) */
{
    unsigned I;
    for (I = 0; I < 4; ++I) {
        AddCodeLine ("lda %s", AbsName (Flags, Label, Offs + 2 * (long) I));
        AddCodeLine ("sta rq+%u", 2 * I);
    }
    if (Flags & CF_TEST) {
        LLTest ();
    }
}



static void LLStoreAbs (CGFlags Flags, uintptr_t Label, long Offs)
/* A global or static = rq, rq kept */
{
    unsigned I;
    for (I = 0; I < 4; ++I) {
        AddCodeLine ("lda rq+%u", 2 * I);
        AddCodeLine ("sta %s", AbsName (Flags, Label, Offs + 2 * (long) I));
    }
}



static void LLLoadInd (CGFlags Flags, unsigned Offs)
/* rq = the object at the address in the primary (A, and X if far) plus Offs */
{
    unsigned I;
    if (IsFar (Flags) && (Flags & CF_DATABANK) == 0) {
        AddCodeLine ("sta r0");
        AddCodeLine ("stx r0+2");
        for (I = 0; I < 4; ++I) {
            FarLoad (Flags, (Offs + 2 * I) & 0xFFFF);
            AddCodeLine ("sta rq+%u", 2 * I);
        }
    } else {
        AddCodeLine ("tay");
        for (I = 0; I < 4; ++I) {
            AddCodeLine ("lda a:$%04X,y", (Offs + 2 * I) & 0xFFFF);
            MarkVolatile (Flags);
            AddCodeLine ("sta rq+%u", 2 * I);
        }
    }
    if (Flags & CF_TEST) {
        LLTest ();
    }
}



static void LLStoreInd (CGFlags Flags, unsigned Offs)
/* The object at the address at the top of the stack plus Offs = rq, the
** address popped, rq kept
*/
{
    unsigned I;
    if (IsFar (Flags) && (Flags & CF_DATABANK) == 0) {
        AddCodeLine ("pla");
        AddCodeLine ("sta r0");
        AddCodeLine ("pla");
        AddCodeLine ("sta r0+2");
        StackPtr += 4;
        for (I = 0; I < 4; ++I) {
            unsigned O = (Offs + 2 * I) & 0xFFFF;
            AddCodeLine ("lda rq+%u", 2 * I);
            if (O == 0) {
                AddCodeLine ("sta [r0]");
            } else {
                AddCodeLine ("ldy #$%04X", O);
                AddCodeLine ("sta [r0],y");
            }
        }
        return;
    }
    for (I = 0; I < 4; ++I) {
        AddCodeLine ("ldy #$%04X", (Offs + 2 * I) & 0xFFFF);
        AddCodeLine ("lda rq+%u", 2 * I);
        AddCodeLine ("sta (1,s),y");
    }
    AddCodeLine ("ply");
    StackPtr += 2;
    if (DataModelLarge) {
        AddCodeLine ("ply");
        StackPtr += 2;
    }
}



static void LLPush (CGFlags Flags, UIValT Val)
/* Push rq, or a constant: 8 bytes, the low word at 1,s */
{
    int I;
    for (I = 3; I >= 0; --I) {
        if (Flags & CF_CONST) {
            AddCodeLine ("pea $%04X", LLWord (Val, (unsigned) I));
        } else {
            AddCodeLine ("lda rq+%d", 2 * I);
            AddCodeLine ("pha");
        }
    }
    StackPtr -= 8;
}



static void LLArith (CGFlags Flags, UIValT Val, const char* First, const char* Insn)
/* rq = TOS Insn rq, or rq Insn Val: adc, sbc, and, ora, eor, word by word,
** the carry passing between the words (only LDA and STA come between)
*/
{
    unsigned I;
    int And = strcmp (Insn, "and") == 0;
    int Ora = strcmp (Insn, "ora") == 0;
    int Eor = strcmp (Insn, "eor") == 0;
    if (Flags & CF_CONST) {
        if (First) {
            AddCodeLine ("%s", First);
        }
        for (I = 0; I < 4; ++I) {
            unsigned W = LLWord (Val, I);
            if (First == 0) {
                /* A logic word that changes nothing is left as it is */
                if ((And && W == 0xFFFF) || ((Ora || Eor) && W == 0)) {
                    continue;
                }
                if (And && W == 0) {
                    AddCodeLine ("stz rq+%u", 2 * I);
                    continue;
                }
            }
            AddCodeLine ("lda rq+%u", 2 * I);
            AddCodeLine ("%s #$%04X", Insn, W);
            AddCodeLine ("sta rq+%u", 2 * I);
        }
        return;
    }
    if (First) {
        AddCodeLine ("%s", First);
    }
    for (I = 0; I < 4; ++I) {
        AddCodeLine ("lda %u,s", 1 + 2 * I);
        AddCodeLine ("%s rq+%u", Insn, 2 * I);
        AddCodeLine ("sta rq+%u", 2 * I);
    }
    MoveS (8);
    StackPtr += 8;
}



static void LLNeg (void)
/* rq = -rq */
{
    unsigned I;
    AddCodeLine ("sec");
    for (I = 0; I < 4; ++I) {
        AddCodeLine ("lda #$0000");
        AddCodeLine ("sbc rq+%u", 2 * I);
        AddCodeLine ("sta rq+%u", 2 * I);
    }
}



static void LLCom (void)
/* rq = ~rq */
{
    unsigned I;
    for (I = 0; I < 4; ++I) {
        AddCodeLine ("lda rq+%u", 2 * I);
        AddCodeLine ("eor #$FFFF");
        AddCodeLine ("sta rq+%u", 2 * I);
    }
}



static void LLCompare (CGFlags Flags, UIValT Val, rel_t Rel)
/* A = (TOS rel rq), or (rq rel Val), as 0 or 1. The left is r0 and r1 (the
** TOS pulled) or rq, the right rq or the constant. == and != compare word by
** word; the others subtract all four words, C then "left >= right"
** unsigned and N xor V "left < right" signed; Z covers only the top word, so
** > and <= subtract the other way round (right - left) and test < and >=.
*/
{
    unsigned    LTrue  = GetLocalLabel ();
    unsigned    LFalse = GetLocalLabel ();
    char        L[4][16], R[4][16];
    unsigned    I;
    int         Swap, Less;

    if (Flags & CF_CONST) {
        for (I = 0; I < 4; ++I) {
            sprintf (L[I], "rq+%u", 2 * I);
            sprintf (R[I], "#$%04X", LLWord (Val, I));
        }
    } else {
        LLPopR01 ();
        for (I = 0; I < 4; ++I) {
            strcpy (L[I], R01Word (I));
            sprintf (R[I], "rq+%u", 2 * I);
        }
    }
    if (Rel == REL_EQ || Rel == REL_NE) {
        for (I = 0; I < 4; ++I) {
            AddCodeLine ("lda %s", L[I]);
            AddCodeLine ("cmp %s", R[I]);
            if (I < 3) {
                AddCodeLine ("bne %s", LocalLabelName (Rel == REL_EQ? LFalse : LTrue));
            } else {
                AddCodeLine ("%s %s", Rel == REL_EQ? "beq" : "bne", LocalLabelName (LTrue));
            }
        }
    } else {
        /* x > y is y < x; x <= y is y >= x */
        Swap = (Rel == REL_GT || Rel == REL_LE);
        Less = (Rel == REL_LT || Rel == REL_GT);
        for (I = 0; I < 4; ++I) {
            AddCodeLine ("lda %s", Swap? R[I] : L[I]);
            AddCodeLine ("%s %s", I == 0? "cmp" : "sbc", Swap? L[I] : R[I]);
        }
        if (Flags & CF_UNSIGNED) {
            AddCodeLine ("%s %s", Less? "bcc" : "bcs", LocalLabelName (LTrue));
        } else {
            unsigned NoV = GetLocalLabel ();
            AddCodeLine ("bvc %s", LocalLabelName (NoV));
            AddCodeLine ("eor #$8000");
            g_defcodelabel (NoV);
            AddCodeLine ("%s %s", Less? "bmi" : "bpl", LocalLabelName (LTrue));
        }
    }
    g_defcodelabel (LFalse);
    Bool (LTrue);
}



static void LLShift1 (int Left, int Arith)
/* Shift rq by one bit */
{
    if (Left) {
        AddCodeLine ("asl rq");
        AddCodeLine ("rol rq+2");
        AddCodeLine ("rol rq+4");
        AddCodeLine ("rol rq+6");
    } else {
        if (Arith) {
            AddCodeLine ("lda rq+6");
            AddCodeLine ("cmp #$8000");     /* C = the sign */
            AddCodeLine ("ror rq+6");
        } else {
            AddCodeLine ("lsr rq+6");
        }
        AddCodeLine ("ror rq+4");
        AddCodeLine ("ror rq+2");
        AddCodeLine ("ror rq");
    }
}



static void LLShiftWords (unsigned K, int Left, int Arith)
/* Shift rq by K words (1 to 3), filling with 0 or, for an arithmetic right
** shift, the sign
*/
{
    unsigned I;
    if (Left) {
        for (I = 3; I >= K; --I) {
            AddCodeLine ("lda rq+%u", 2 * (I - K));
            AddCodeLine ("sta rq+%u", 2 * I);
        }
        for (I = 0; I < K; ++I) {
            AddCodeLine ("stz rq+%u", 2 * I);
        }
    } else {
        for (I = 0; I + K < 4; ++I) {
            AddCodeLine ("lda rq+%u", 2 * (I + K));
            AddCodeLine ("sta rq+%u", 2 * I);
        }
        if (Arith) {
            /* The sign, spread: C = 1 gives $FFFF (A is the top word) */
            AddCodeLine ("asl a");
            AddCodeLine ("lda #$0000");
            AddCodeLine ("adc #$FFFF");
            AddCodeLine ("eor #$FFFF");
            for (I = 4 - K; I < 4; ++I) {
                AddCodeLine ("sta rq+%u", 2 * I);
            }
        } else {
            for (I = 4 - K; I < 4; ++I) {
                AddCodeLine ("stz rq+%u", 2 * I);
            }
        }
    }
}



static const char* LLShiftHelper (int Left, int Arith)
/* The runtime helper for a shift of rq by the count in A */
{
    return Left? "n816_shl64" : Arith? "n816_sar64" : "n816_shr64";
}



static void LLShift (CGFlags Flags, UIValT Val, int Left)
/* rq = TOS shifted by the primary (an int, in A), or rq shifted by Val.
** A constant count is inline when its bits past whole words are under 4:
** word moves, then a step a bit; any other by the helper.
*/
{
    int Arith = !Left && (Flags & CF_UNSIGNED) == 0;
    if (Flags & CF_CONST) {
        unsigned Count = (unsigned) (Val & 63);
        if ((Count & 15) < 4) {
            if (Count >= 16) {
                LLShiftWords (Count / 16, Left, Arith);
            }
            Count &= 15;
            while (Count--) {
                LLShift1 (Left, Arith);
            }
        } else {
            AddCodeLine ("lda #$%04X", Count);
            AddCodeLine ("jsl f:%s", LLShiftHelper (Left, Arith));
        }
        return;
    }
    /* The count in A; the value from the stack into rq */
    AddCodeLine ("tax");
    AddCodeLine ("pla");
    AddCodeLine ("sta rq");
    AddCodeLine ("pla");
    AddCodeLine ("sta rq+2");
    AddCodeLine ("pla");
    AddCodeLine ("sta rq+4");
    AddCodeLine ("pla");
    AddCodeLine ("sta rq+6");
    StackPtr += 8;
    AddCodeLine ("txa");
    AddCodeLine ("jsl f:%s", LLShiftHelper (Left, Arith));
}



static int LLLog2 (UIValT Val)
/* k if Val is 2^k, 0 < k < 64, else -1 */
{
    int K;
    for (K = 1; K < 64; ++K) {
        if (Val == ((UIValT) 1 << K)) {
            return K;
        }
    }
    return -1;
}



static void LLHelper (CGFlags Flags, UIValT Val, const char* Name)
/* rq = a 64-bit helper's result (libsrc/rt816ll.s): the left operand in r0
** and r1, the right in rq. TOS op rq pulls the TOS into r0 and r1; rq op Val
** moves rq there and loads Val into rq.
*/
{
    if (Flags & CF_CONST) {
        AddCodeLine ("lda rq");
        AddCodeLine ("sta r0");
        AddCodeLine ("lda rq+2");
        AddCodeLine ("sta r0+2");
        AddCodeLine ("lda rq+4");
        AddCodeLine ("sta r1");
        AddCodeLine ("lda rq+6");
        AddCodeLine ("sta r1+2");
        LLConst (Val);
    } else {
        LLPopR01 ();
    }
    AddCodeLine ("jsl f:%s", Name);
}



/* oocc#293: -muldiv, the NorthBridge's multiply and divide unit (oo-2's
** hw/design.md, "Revision 7: the multiplier and divider"): one copy for each
** CPU, at $F8D100, reached by long addressing whatever DBR is. An operation
** is its operands' stores and its result's loads, written here in place of a
** helper's call, from MDCTL's and the first operand's store to the result's
** last load with interrupts off on this CPU (PHP, SEI ... PLP), so that no
** interrupt or task switch on it comes between and nothing need save the
** unit. The unit is unsigned: a signed divide or remainder is the unsigned
** one of the operands' magnitudes, its sign then fixed, done before the PHP
** and after the PLP, as the helpers do (libsrc/rt816.s, rt816ll.s), so each
** result is theirs bit for bit, C's own cases too: a divisor of 0 (the
** quotient all ones and the dividend the remainder, the unit's own answer
** when the dividend's high half is 0, as here it always is) and the most
** negative value divided by -1. The registers the operation leaves as a
** helper's call does: its result in A (A/X, rq), Y changed, and r0 and r2
** as scratch.
*/
#define MD_ADDR     0xF8D100UL  /* NB + $100: the unit's block */
#define MD_A        0x00        /* MDA: operand A, 128 bits */
#define MD_B        0x10        /* MDB: operand B; its high byte at the width, written, starts the operation */
#define MD_P        0x20        /* MDP, the product; MDQ, the quotient */
#define MD_REM      0x28        /* MDREM, the remainder */
#define MD_CTL      0x30        /* MDCTL: bits 1-0 WIDTH, bit 7 DIV */
#define MD_W16      0x00
#define MD_W32      0x01
#define MD_W64      0x02
#define MD_DIVIDE   0x80

static void MDStore (unsigned Off)
/* Store A's word at the unit's offset Off */
{
    AddCodeLine ("sta f:$%06lX", MD_ADDR + Off);
}



static void MDLoad (unsigned Off)
/* Load A's word from the unit's offset Off */
{
    AddCodeLine ("lda f:$%06lX", MD_ADDR + Off);
}



static void MDBegin (void)
/* Interrupts off on this CPU until MDEnd: the unit's copy is this code's */
{
    AddCodeLine ("php");
    AddCodeLine ("sei");
}



static void MDCtl (unsigned Width, int Op)
/* MDCTL for this operation, through A */
{
    AddCodeLine ("lda #$%04X", Width | (Op == MD_MUL? 0 : MD_DIVIDE));
    MDStore (MD_CTL);
}



static void MDEnd (void)
/* Interrupts as they were */
{
    AddCodeLine ("plp");
}



static void MDSignFix (int Invert, unsigned Bits, const char* const Words[4])
/* After the operation: the result negated if Y, the sign bookkeeping, says
** so (nonzero; Bits 64: bit 15 set), or the opposite with Invert (a divisor
** constant and negative). 16 bits: A; 32: A/X; 64: the words of rq.
*/
{
    unsigned L = GetLocalLabel ();
    if (Bits == 64) {
        AddCodeLine ("cpy #$8000");
        AddCodeLine ("%s %s", Invert? "bcs" : "bcc", LocalLabelName (L));
    } else {
        AddCodeLine ("cpy #$0000");
        AddCodeLine ("%s %s", Invert? "bne" : "beq", LocalLabelName (L));
    }
    if (Bits == 16) {
        AddCodeLine ("eor #$FFFF");
        AddCodeLine ("inc a");
    } else if (Bits == 32) {
        LongNeg ();
    } else {
        unsigned I;
        AddCodeLine ("sec");
        for (I = 0; I < 4; ++I) {
            AddCodeLine ("lda #$0000");
            AddCodeLine ("sbc %s", Words[I]);
            AddCodeLine ("sta %s", Words[I]);
        }
    }
    g_defcodelabel (L);
}



static void MD16 (CGFlags Flags, UIValT Val, int Op)
/* A = TOS op Primary, or Primary op Val: 16 bits on the unit */
{
    int         Signed = Op != MD_MUL && (Flags & CF_UNSIGNED) == 0;
    int         Invert = 0;
    const char* B = Operands (Flags, Val);      /* the left in A */
    char        Imm[16];

    if (Signed) {
        unsigned L = GetLocalLabel ();
        /* Y: 1 if the result is negated. The dividend's magnitude */
        AddCodeLine ("ldy #$0000");
        AddCodeLine ("cmp #$8000");
        AddCodeLine ("bcc %s", LocalLabelName (L));
        AddCodeLine ("eor #$FFFF");
        AddCodeLine ("inc a");
        AddCodeLine ("ldy #$0001");
        g_defcodelabel (L);
        /* The divisor's: a constant's here, r0's in code. A remainder
        ** takes the dividend's sign, a quotient both's.
        */
        if (Flags & CF_CONST) {
            unsigned W = ConstWord (Flags, Val);
            if (W & 0x8000) {
                W = (0x10000 - W) & 0xFFFF;
                Invert = Op == MD_DIV;
            }
            sprintf (Imm, "#$%04X", W);
            B = Imm;
        } else {
            L = GetLocalLabel ();
            AddCodeLine ("tax");
            AddCodeLine ("lda r0");
            AddCodeLine ("bpl %s", LocalLabelName (L));
            AddCodeLine ("eor #$FFFF");
            AddCodeLine ("inc a");
            AddCodeLine ("sta r0");
            if (Op == MD_DIV) {
                AddCodeLine ("tya");
                AddCodeLine ("eor #$0001");
                AddCodeLine ("tay");
            }
            g_defcodelabel (L);
            AddCodeLine ("txa");
        }
    }

    MDBegin ();
    MDStore (MD_A);
    if (Op != MD_MUL) {
        AddCodeLine ("lda #$0000");             /* the dividend's high half */
        MDStore (MD_A + 2);
    }
    MDCtl (MD_W16, Op);
    AddCodeLine ("lda %s", B);
    MDStore (MD_B);                             /* $110, then $111: it starts */
    MDLoad (Op == MD_MOD? MD_REM : MD_P);
    MDEnd ();

    if (Signed) {
        MDSignFix (Invert, 16, 0);
    }
}



static void MD32 (CGFlags Flags, UIValT Val, int Op)
/* A/X = TOS op Primary, or Primary op Val: 32 bits on the unit */
{
    int         Signed = Op != MD_MUL && (Flags & CF_UNSIGNED) == 0;
    int         Invert = 0;
    char        Hi[16];
    const char* Lo = LongOperands (Flags, Val, Hi);     /* the left in A/X */
    char        ImmLo[16];
    unsigned    R = Op == MD_MOD? MD_REM : MD_P;

    if (Signed) {
        unsigned L = GetLocalLabel ();
        /* Y: 1 if the result is negated. The dividend's magnitude */
        AddCodeLine ("ldy #$0000");
        AddCodeLine ("cpx #$8000");
        AddCodeLine ("bcc %s", LocalLabelName (L));
        AddCodeLine ("eor #$FFFF");
        AddCodeLine ("clc");
        AddCodeLine ("adc #$0001");
        AddCodeLine ("sta r2");
        AddCodeLine ("txa");
        AddCodeLine ("eor #$FFFF");
        AddCodeLine ("adc #$0000");
        AddCodeLine ("tax");
        AddCodeLine ("lda r2");
        AddCodeLine ("ldy #$0001");
        g_defcodelabel (L);
        if (Flags & CF_CONST) {
            unsigned long V = (unsigned long) (Val & 0xFFFFFFFFUL);
            if (V & 0x80000000UL) {
                V = (0UL - V) & 0xFFFFFFFFUL;
                Invert = Op == MD_DIV;
            }
            sprintf (ImmLo, "#$%04X", (unsigned) (V & 0xFFFF));
            sprintf (Hi, "#$%04X", (unsigned) ((V >> 16) & 0xFFFF));
            Lo = ImmLo;
        } else {
            L = GetLocalLabel ();
            AddCodeLine ("sta r2");
            AddCodeLine ("lda r0+2");
            AddCodeLine ("bpl %s", LocalLabelName (L));
            AddCodeLine ("lda r0");
            AddCodeLine ("eor #$FFFF");
            AddCodeLine ("clc");
            AddCodeLine ("adc #$0001");
            AddCodeLine ("sta r0");
            AddCodeLine ("lda r0+2");
            AddCodeLine ("eor #$FFFF");
            AddCodeLine ("adc #$0000");
            AddCodeLine ("sta r0+2");
            if (Op == MD_DIV) {
                AddCodeLine ("tya");
                AddCodeLine ("eor #$0001");
                AddCodeLine ("tay");
            }
            g_defcodelabel (L);
            AddCodeLine ("lda r2");
        }
    }

    MDBegin ();
    MDStore (MD_A);
    AddCodeLine ("txa");
    MDStore (MD_A + 2);
    if (Op != MD_MUL) {
        AddCodeLine ("lda #$0000");             /* the dividend's high half */
        MDStore (MD_A + 4);
        MDStore (MD_A + 6);
    }
    MDCtl (MD_W32, Op);
    AddCodeLine ("lda %s", Lo);
    MDStore (MD_B);
    AddCodeLine ("lda %s", Hi);
    MDStore (MD_B + 2);                         /* $113 last: it starts */
    MDLoad (R + 2);
    AddCodeLine ("tax");
    MDLoad (R);
    MDEnd ();

    if (Signed) {
        MDSignFix (Invert, 32, 0);
    }
}



static void MDNeg64 (const char* const W[4])
/* The 8 bytes of the direct page words W = their negation (Y kept) */
{
    unsigned I;
    AddCodeLine ("sec");
    for (I = 0; I < 4; ++I) {
        AddCodeLine ("lda #$0000");
        AddCodeLine ("sbc %s", W[I]);
        AddCodeLine ("sta %s", W[I]);
    }
}



static void MD64 (CGFlags Flags, UIValT Val, int Op)
/* rq = TOS op rq, or rq op Val: 64 bits on the unit. TOS op rq pulls the TOS
** into r0 and r1, as LLHelper does; rq op Val stores Val's words as they are.
*/
{
    static const char* const Q[4] = { "rq", "rq+2", "rq+4", "rq+6" };
    int         Signed = Op != MD_MUL && (Flags & CF_UNSIGNED) == 0;
    int         Invert = 0;
    const char* AW[4];
    const char* BW[4];
    char        Imm[4][16];
    unsigned    R = Op == MD_MOD? MD_REM : MD_P;
    unsigned    I;

    if (Flags & CF_CONST) {
        UIValT V = Val;
        if (Signed && (LLWord (V, 3) & 0x8000) != 0) {
            V = (UIValT) 0 - V;
            Invert = Op == MD_DIV;
        }
        for (I = 0; I < 4; ++I) {
            AW[I] = Q[I];
            sprintf (Imm[I], "#$%04X", LLWord (V, I));
            BW[I] = Imm[I];
        }
    } else {
        LLPopR01 ();
        for (I = 0; I < 4; ++I) {
            AW[I] = R01Word (I);
            BW[I] = Q[I];
        }
    }

    if (Signed) {
        unsigned L = GetLocalLabel ();
        /* Y's bit 15: the result negated. A quotient's sign is both
        ** operands', a remainder's the dividend's.
        */
        if (Op == MD_DIV && (Flags & CF_CONST) == 0) {
            AddCodeLine ("lda %s", AW[3]);
            AddCodeLine ("eor %s", BW[3]);
            AddCodeLine ("tay");
        } else {
            AddCodeLine ("ldy %s", AW[3]);
        }
        AddCodeLine ("lda %s", AW[3]);
        AddCodeLine ("bpl %s", LocalLabelName (L));
        MDNeg64 (AW);
        g_defcodelabel (L);
        if ((Flags & CF_CONST) == 0) {
            L = GetLocalLabel ();
            AddCodeLine ("lda %s", BW[3]);
            AddCodeLine ("bpl %s", LocalLabelName (L));
            MDNeg64 (BW);
            g_defcodelabel (L);
        }
    }

    MDBegin ();
    MDCtl (MD_W64, Op);
    for (I = 0; I < 4; ++I) {
        AddCodeLine ("lda %s", AW[I]);
        MDStore (MD_A + 2 * I);
    }
    if (Op != MD_MUL) {
        AddCodeLine ("lda #$0000");             /* the dividend's high half */
        for (I = 4; I < 8; ++I) {
            MDStore (MD_A + 2 * I);
        }
    }
    for (I = 0; I < 4; ++I) {
        AddCodeLine ("lda %s", BW[I]);
        MDStore (MD_B + 2 * I);                 /* $117 last: it starts */
    }
    for (I = 0; I < 4; ++I) {
        MDLoad (R + 2 * I);
        AddCodeLine ("sta %s", Q[I]);
    }
    MDEnd ();

    if (Signed) {
        MDSignFix (Invert, 64, Q);
    }
}



static void LLStep (const char* Op[4], UIValT Val, int Sub, int Keep)
/* The object whose words' operands Op gives (each loaded and stored by A)
** += Val (or -=), in place; rq = the result if Keep, else rq untouched
*/
{
    unsigned I;
    AddCodeLine (Sub? "sec" : "clc");
    for (I = 0; I < 4; ++I) {
        AddCodeLine ("lda %s", Op[I]);
        AddCodeLine ("%s #$%04X", Sub? "sbc" : "adc", LLWord (Val, I));
        AddCodeLine ("sta %s", Op[I]);
        if (Keep) {
            AddCodeLine ("sta rq+%u", 2 * I);
        }
    }
}



static void LLOpEq (const char* Op[4], int Sub)
/* The object whose words' operands Op gives += rq (or -=), in place; rq =
** the result
*/
{
    unsigned I;
    AddCodeLine (Sub? "sec" : "clc");
    for (I = 0; I < 4; ++I) {
        AddCodeLine ("lda %s", Op[I]);
        AddCodeLine ("%s rq+%u", Sub? "sbc" : "adc", 2 * I);
        AddCodeLine ("sta %s", Op[I]);
        AddCodeLine ("sta rq+%u", 2 * I);
    }
}



static void LLAddEq (CGFlags Flags, const char* Op[4], UIValT Val, int Sub)
/* An object += (or -=) Val or rq, in place */
{
    if (Flags & CF_CONST) {
        LLStep (Op, Val, Sub, (Flags & CF_NOKEEP) == 0);
    } else {
        LLOpEq (Op, Sub);
    }
    if (Flags & CF_TEST) {
        LLTest ();
    }
}



static void LLAddEqLocal (CGFlags Flags, int Offs, UIValT Val, int Sub)
/* A local += (or -=) rq or Val, in place */
{
    char        B[4][160];
    const char* Op[4];
    unsigned    I;
    if (SRFar (Offs, 6)) {
        /* Through r1, Y the word's offset: an operand per word, each LDA
        ** and STA after its LDY
        */
        FarOp F;
        FarPtr (&F, Offs, "r1", 0);
        AddCodeLine (Sub? "sec" : "clc");
        for (I = 0; I < 4; ++I) {
            AddCodeLine ("ldy #$%04X", 2 * I);
            AddCodeLine ("lda %s", F.PY);
            if (Flags & CF_CONST) {
                AddCodeLine ("%s #$%04X", Sub? "sbc" : "adc", LLWord (Val, I));
            } else {
                AddCodeLine ("%s rq+%u", Sub? "sbc" : "adc", 2 * I);
            }
            AddCodeLine ("sta %s", F.PY);
            if ((Flags & CF_CONST) == 0 || (Flags & CF_NOKEEP) == 0) {
                AddCodeLine ("sta rq+%u", 2 * I);
            }
        }
        if (Flags & CF_TEST) {
            LLTest ();
        }
        return;
    }
    for (I = 0; I < 4; ++I) {
        snprintf (B[I], sizeof (B[I]), "%s,s", SROffs (Offs, 2 * I));
        Op[I] = B[I];
    }
    LLAddEq (Flags, Op, Val, Sub);
}



static void LLAddEqStatic (CGFlags Flags, uintptr_t Label, long Offs, UIValT Val, int Sub)
/* A global or static += (or -=) rq or Val, in place */
{
    char        B[4][300];
    const char* Op[4];
    unsigned    I;
    for (I = 0; I < 4; ++I) {
        snprintf (B[I], sizeof (B[I]), "%s", AbsName (Flags, Label, Offs + 2 * (long) I));
        Op[I] = B[I];
    }
    LLAddEq (Flags, Op, Val, Sub);
}



static void LLAddEqR1 (CGFlags Flags, unsigned Offs, UIValT Val, int Sub, int Far)
/* The object at r1's address plus Offs += (or -=) rq or Val, in place */
{
    unsigned I;
    const char* R = Far? "[r1],y" : "(r1),y";
    AddCodeLine (Sub? "sec" : "clc");
    for (I = 0; I < 4; ++I) {
        AddCodeLine ("ldy #$%04X", (Offs + 2 * I) & 0xFFFF);
        AddCodeLine ("lda %s", R);
        MarkVolatile (Flags);
        if (Flags & CF_CONST) {
            AddCodeLine ("%s #$%04X", Sub? "sbc" : "adc", LLWord (Val, I));
        } else {
            AddCodeLine ("%s rq+%u", Sub? "sbc" : "adc", 2 * I);
        }
        AddCodeLine ("sta %s", R);
        if ((Flags & CF_CONST) == 0 || (Flags & CF_NOKEEP) == 0) {
            AddCodeLine ("sta rq+%u", 2 * I);
        }
    }
    if (Flags & CF_TEST) {
        LLTest ();
    }
}



static void LLAddEqInd (CGFlags Flags, unsigned Offs, UIValT Val, int Sub)
/* The object at the address in the primary (A, and X if far) plus Offs +=
** (or -=) rq or Val, in place
*/
{
    int Far = IsFar (Flags) && (Flags & CF_DATABANK) == 0;
    AddCodeLine ("sta r1");
    if (Far) {
        AddCodeLine ("stx r1+2");
    }
    LLAddEqR1 (Flags, Offs, Val, Sub, Far);
}



void g_llstepind (CGFlags Flags, unsigned Offs, UIValT Val, int Sub)
/* oocc#123: the object at the address at the top of the stack (pushed by
** PushAddr: 4 bytes if far, else 2) plus Offs += (or -=) Val, in place, the
** address popped; rq is kept (DoInc's and DoDec's old value)
*/
{
    int Far = IsFar (Flags);
    AddCodeLine ("pla");
    AddCodeLine ("sta r1");
    StackPtr += 2;
    if (Far) {
        AddCodeLine ("pla");
        AddCodeLine ("sta r1+2");
        StackPtr += 2;
    }
    LLAddEqR1 (Flags | CF_CONST | CF_NOKEEP, Offs, Val, Sub, Far);
}



void g_regllong (CGFlags From)
/* oocc#123: rq = the primary (A, and X for a long), extended by its type */
{
    if (IsLL (From)) {
        return;
    }
    Extend (From);
    AddCodeLine ("sta rq");
    if (IsL (From)) {
        AddCodeLine ("stx rq+2");
        if (From & CF_UNSIGNED) {
            AddCodeLine ("stz rq+4");
            AddCodeLine ("stz rq+6");
            return;
        }
        AddCodeLine ("txa");
    } else if (From & CF_UNSIGNED) {
        AddCodeLine ("stz rq+2");
        AddCodeLine ("stz rq+4");
        AddCodeLine ("stz rq+6");
        return;
    }
    /* The sign, spread: C = 1 gives $FFFF */
    AddCodeLine ("asl a");
    AddCodeLine ("lda #$0000");
    AddCodeLine ("adc #$FFFF");
    AddCodeLine ("eor #$FFFF");
    if (!IsL (From)) {
        AddCodeLine ("sta rq+2");
    }
    AddCodeLine ("sta rq+4");
    AddCodeLine ("sta rq+6");
}



void g_tosllong (CGFlags Flags)
/* oocc#123: make the int or long at the top of the stack a long long, by its
** type, keeping rq (through A, X and Y only)
*/
{
    unsigned Size;
    if (IsLL (Flags)) {
        return;
    }
    /* A char is pushed in 2 bytes, held extended, as g_toslong takes it */
    Size = IsL (Flags)? 4 : 2;
    AddCodeLine ("pla");                        /* the low word */
    AddCodeLine ("tay");
    if (Size == 4) {
        AddCodeLine ("pla");                    /* the high word */
        AddCodeLine ("tax");
    }
    if (Flags & CF_UNSIGNED) {
        AddCodeLine ("lda #$0000");
    } else {
        if (Size == 4) {
            AddCodeLine ("txa");
        } else {
            AddCodeLine ("tya");
        }
        AddCodeLine ("asl a");
        AddCodeLine ("lda #$0000");
        AddCodeLine ("adc #$FFFF");
        AddCodeLine ("eor #$FFFF");
    }
    AddCodeLine ("pha");
    AddCodeLine ("pha");
    if (Size == 4) {
        AddCodeLine ("phx");
    } else {
        AddCodeLine ("pha");
    }
    AddCodeLine ("phy");
    StackPtr += (int) Size;
    StackPtr -= 8;
}



static void LLTosNarrow (unsigned Size)
/* Make the long long at the top of the stack its low Size (2 or 4) bytes,
** keeping A and X (the primary)
*/
{
    AddCodeLine ("sta r1");
    AddCodeLine ("lda 1,s");
    AddCodeLine ("sta %u,s", 9 - Size);
    if (Size == 4) {
        AddCodeLine ("lda 3,s");
        AddCodeLine ("sta 7,s");
    }
    MoveS ((int) (8 - Size));       /* Y only: A kept below */
    StackPtr += (int) (8 - Size);
    AddCodeLine ("lda r1");
}



static void LLSwap (void)
/* Swap rq and the 8 bytes at the top of the stack */
{
    unsigned I;
    LLPopR01 ();
    LLPush (CF_NONE, 0);
    for (I = 0; I < 4; ++I) {
        AddCodeLine ("lda %s", R01Word (I));
        AddCodeLine ("sta rq+%u", 2 * I);
    }
}



static void LLSwitch (Collection* Nodes, unsigned Depth, UIValT Prefix)
/* g_switch's cases for an 8-byte selector, in rq: compared word by word */
{
    unsigned I, W;
    for (I = 0; I < CollCount (Nodes); ++I) {
        CaseNode* N = CollAtUnchecked (Nodes, I);
        UIValT V = (Prefix << 8) | CN_GetValue (N);
        if (Depth > 1) {
            LLSwitch (N->Nodes, Depth - 1, V);
        } else {
            unsigned Next = GetLocalLabel ();
            for (W = 0; W < 4; ++W) {
                AddCodeLine ("lda rq+%u", 2 * W);
                AddCodeLine ("cmp #$%04X", LLWord (V, W));
                if (W < 3) {
                    AddCodeLine ("bne %s", LocalLabelName (Next));
                } else {
                    AddCodeLine ("jeq %s", LocalLabelName (CN_GetLabel (N)));
                }
            }
            g_defcodelabel (Next);
        }
    }
}



void g_tmpgetllong (unsigned At)
/* oocc#123: rq = the long long result a call left in the temporary At
** (g_tmpspace's, the hidden address's space)
*/
{
    char     Lo[160];
    char     Hi[160];
    unsigned I;
    int      D;
    if (ArgFrameCount < 1) {
        Internal ("No frame of temporaries");
    }
    D = ArgFrames[0].Base - StackPtr + 1 + (int) At;
    if (D + 6 > 255) {
        /* Past n,s's reach: by its address, in r0 */
        TmpOperand (At, Lo, Hi);
        TmpAddr (Lo);
        AddCodeLine ("sta r0");
        if (DataModelLarge) {
            AddCodeLine ("stz r0+2");
        }
        for (I = 0; I < 4; ++I) {
            AddCodeLine ("ldy #$%04X", 2 * I);
            AddCodeLine (DataModelLarge? "lda [r0],y" : "lda (r0),y");
            AddCodeLine ("sta rq+%u", 2 * I);
        }
        return;
    }
    for (I = 0; I < 4; ++I) {
        TmpOperand (At + 2 * I, Lo, Hi);
        AddCodeLine ("lda %s,s", Lo);
        AddCodeLine ("sta rq+%u", 2 * I);
    }
}



/* oocc: the functions the front end shares (labels, segments, data, type
** flags), and the g_* functions that call the native ones above. They were
** cc65's codegen.c, whose 6502 bodies went with the 6502 back end
** (plans/clean-fork.md, unit 3); unit 5 brought them here.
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



static void typeerror (CGFlags type)
/* Print an error message about an invalid operand type */
{
    /* Special handling for floats here: */
    if ((type & CF_TYPEMASK) == CF_FLOAT) {
        Fatal ("Floating point type is currently unsupported");
    } else {
        Internal ("Invalid type in CF flags: %04lX, type = %lu", (unsigned long) type, (unsigned long) (type & CF_TYPEMASK));
    }
}



const char* GetLabelName (CGFlags Flags, uintptr_t Label, long Offs)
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

        case CF_CODE:
            /* Code label location */
            if (Offs) {
                xsprintf (Buf, sizeof (Buf), "%s%+ld", LocalLabelName (Label), Offs);
            } else {
                xsprintf (Buf, sizeof (Buf), "%s", LocalLabelName (Label));
            }
            break;

        default:
            Internal ("Invalid address flags: %04lX", (unsigned long) Flags);
    }

    /* Return a pointer to the static buffer */
    return Buf;
}



/*****************************************************************************/
/*                            Pre- and postamble                             */
/*****************************************************************************/



void g_forceimport_ll (int Scan)
/* oocc#216 (design D5, D123-4): a long long (Scan 0) or a pointer to one (Scan
** 1) passed to a variadic or unprototyped function: printf's or scanf's 64-bit
** conversions are linked, by an import of the module that installs them (its
** constructor sets the library's hook). Forced: ca65 drops an import nothing
** uses. Once a file, in the global text, whichever function the call is in.
*/
{
    static unsigned char Done[2];
    if (!Done[Scan != 0]) {
        Done[Scan != 0] = 1;
        TS_AddLine (GS->Text, "\t.forceimport\t__ooclib_%s_ll", Scan? "scan" : "print");
    }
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



unsigned sizeofarg (CGFlags flags)
/* Return the size of a function argument type that is encoded in flags */
{
    switch (flags & CF_TYPEMASK) {

        case CF_CHAR:
            return (flags & CF_FORCECHAR)? 1 : 2;

        case CF_INT:
            return 2;

        case CF_LONG:
            return 4;

        case CF_LLONG:
            return 8;           /* oocc#123 */

        case CF_FLOAT:
            return 4;

        default:
            typeerror (flags);
            /* NOTREACHED */
            return 2;
    }
}



int pop (CGFlags flags)
/* Pop an argument of the given size */
{
    return StackPtr += sizeofarg (flags);
}



int push (CGFlags flags)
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



void g_constructor (const char* Label)
/* oocc#116: mark the function at the label for the link's constructor table
** (ca65's .constructor, which exports it, at the default priority). The
** start-up runs the table before main(): spec/abi-65816.md section 13
*/
{
    AddTextLine ("\t.constructor\t%s", Label);
}



/*****************************************************************************/
/*                    type conversion and similiar stuff                     */
/*****************************************************************************/



static void g_regchar (CGFlags to)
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



static unsigned g_intpromotion (CGFlags flags)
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



CGFlags g_typeadjust (CGFlags lhs, CGFlags rhs)
/* Adjust the integer operands before doing a binary operation. lhs is a flags
** value, that corresponds to the value on TOS, rhs corresponds to the value
** in (e)ax. The return value is the flags value for the resulting type.
*/
{
    /* Get the type spec from the flags */
    CGFlags ltype = lhs & CF_TYPEMASK;
    CGFlags rtype = rhs & CF_TYPEMASK;

    /* oocc#123: long long, the highest rank (as ArithmeticConvert): the other
    ** operand made one, in rq (the primary) or on the stack; the result
    ** unsigned if either is an unsigned long long
    */
    if (ltype == CF_LLONG || rtype == CF_LLONG) {
        if (ltype == CF_LLONG && rtype != CF_LLONG && (rhs & CF_CONST) == 0) {
            g_regllong (rhs);
        } else if (ltype != CF_LLONG && rtype == CF_LLONG && (lhs & CF_CONST) == 0) {
            if (lhs & CF_PRIMARY) {
                g_regllong (lhs);
            } else {
                g_tosllong (lhs);
            }
        }
        return ((lhs & CF_CONST) & (rhs & CF_CONST)) | CF_LLONG |
               (((ltype == CF_LLONG && (lhs & CF_UNSIGNED)) ||
                 (rtype == CF_LLONG && (rhs & CF_UNSIGNED)))? CF_UNSIGNED : 0);
    }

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
    CGFlags const_flag = (lhs & CF_CONST) & (rhs & CF_CONST);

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
        const CGFlags unsigned_flag = lhs & CF_UNSIGNED;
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



CGFlags g_typecast (CGFlags to, CGFlags from)
/* Cast the value in the primary register to the specified operand size and
** signedness. Return the result flags.
*/
{
    /* Check if a conversion is needed */
    if ((from & CF_CONST) == 0) {
        /* oocc#123: from a long long to a narrower type, its low half out of
        ** rq first, then as from a long
        */
        if ((from & CF_TYPEMASK) == CF_LLONG && (to & CF_TYPEMASK) != CF_LLONG) {
            g_reglong (from);
            from = (from & ~CF_TYPEMASK) | CF_LONG;
        }
        switch (to & CF_TYPEMASK) {

            case CF_LLONG:
                /* oocc#123: into rq, extended by its type */
                g_regllong (from);
                break;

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



void g_scale (CGFlags flags, IValT val)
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
/*                                                                           */
/*****************************************************************************/



void g_jump (unsigned Label)
/* Jump to specified internal label number */
{
    AddCodeLine ("jmp %s", LocalLabelName (Label));
}



void g_rsub (CGFlags flags attribute ((unused)), UIValT val attribute ((unused)))
/* Primary = Primary - TOS */
{
    g_todo ("a subtraction");
}



/*
** Following are the conditional operators. They compare the TOS against
** the primary and put a literal 1 in the primary if the condition is
** true, otherwise they clear the primary register
*/



/*****************************************************************************/
/*                         Allocating static storage                         */
/*****************************************************************************/



/* 1.5: the bytes of data defined so far, for an automatic aggregate's
** initialiser (initdata.c): where in the object each element goes
*/
static unsigned long DataBytes;



unsigned long g_databytes (void)
/* 1.5: the bytes of data g_defdata, g_defbytes and g_zerobytes have defined */
{
    return DataBytes;
}



void g_res (unsigned n)
/* Reserve static storage, n bytes */
{
    AddDataLine ("\t.res\t%u,$00", n);
}



void g_defdata (CGFlags flags, UIValT val, long offs)
/* Define data with the size given in flags */
{
    if (flags & CF_CONST) {

        /* Numeric constant */
        switch (flags & CF_TYPEMASK) {

            case CF_CHAR:
                AddDataLine ("\t.byte\t$%02lX", (unsigned long) (val & 0xFF));
                DataBytes += 1;
                break;

            case CF_INT:
                AddDataLine ("\t.word\t$%04lX", (unsigned long) (val & 0xFFFF));
                DataBytes += 2;
                break;

            case CF_LONG:
                AddDataLine ("\t.dword\t$%08lX", (unsigned long) (val & 0xFFFFFFFFULL));
                DataBytes += 4;
                break;

            case CF_LLONG:
                /* oocc#123: the low 32 bits first, each printed as a 32-bit
                ** piece (cc65's xsprintf has no %ll)
                */
                AddDataLine ("\t.dword\t$%08lX,$%08lX",
                             (unsigned long) (val & 0xFFFFFFFFULL), (unsigned long) ((val >> 32) & 0xFFFFFFFFULL));
                DataBytes += 8;
                break;

            default:
                typeerror (flags);
                break;

        }

    } else {

        /* Create the correct label name */
        const char* Label = GetLabelName (flags, (uintptr_t) val, offs);

        if ((flags & CF_TYPEMASK) == CF_LLONG) {
            /* oocc#123: an address as a long long's initialiser */
            Error ("An address can't initialise a long long");
            return;
        }
        if ((flags & CF_TYPEMASK) == CF_LONG &&
            (flags & CF_OBJBANK) != 0 && offs != 0) {
            /* oocc (the upstream fixes, the second review's N2): an offset
            ** outside the object keeps the object's bank, as the address
            ** loaded at run time does (codegen.c's g_getimmed)
            */
            AddDataLine ("\t.word\t.loword(%s)", Label);
            AddDataLine ("\t.byte\t^(%s)", GetLabelName (flags, (uintptr_t) val, 0));
            AddDataLine ("\t.byte\t$00");
            DataBytes += 4;
        } else if ((flags & CF_TYPEMASK) == CF_LONG) {
            /* oocc: 24 bits and a zero byte (a function pointer, or an
            ** address in a long)
            */
            AddDataLine ("\t.faraddr\t%s", Label);
            AddDataLine ("\t.byte\t$00");
            DataBytes += 4;
        } else {
            /* Labels are always 16 bit */
            AddDataLine ("\t.addr\t%s", Label);
            DataBytes += 2;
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

    DataBytes += Count;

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
    DataBytes += Count;
}



/*****************************************************************************/
/*                                Bit-fields                                 */
/*****************************************************************************/



void g_testbitfield (ATTR_UNUSED(CGFlags Flags), unsigned BitOffs, unsigned BitWidth)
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



void g_extractbitfield (CGFlags Flags, CGFlags FullWidthFlags, int IsSigned,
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
