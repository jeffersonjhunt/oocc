/*****************************************************************************/
/*                                                                           */
/*                                 codeopt.c                                 */
/*                                                                           */
/*          oocc: the optimizer for the native 65816 back end (C3(c))        */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/* oocc's own; RunOpt, at its end, keeps the name and place of cc65's:       */
/*                                                                           */
/* (C) 2001-2012, Ullrich von Bassewitz                                      */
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



/* oocc C3(c) (plans/c3-optimiser.md): a peephole pass over the native back
** end's code, run with -O in place of cc65's optimizer, whose steps assume the
** 6502's 8-bit registers. It runs cc65's steps that know nothing of register
** widths (jumps to the next insn, dead code, jump cascades, branch distance)
** and steps of its own on what crosses codegen.c's templates.
**
** The native steps change what a register or a flag holds only where a scan
** forward (RegsDead) shows nothing reads it first. Their assumptions, from
** codegen.c and spec/abi-65816.md: between templates A, X and Y are 16 bits
** (M=0, X=0), so a SEP ends a scan unproven; C is set before any template
** reads it (CLC or SEC before ADC or SBC; a compare or a shift before a
** branch or a rotate), so C is dead at a template's start; and a call or a
** return reads A and X and leaves Y and the flags undefined.
**
** C4(b), the large data model (spec/abi-65816.md section 9): a data pointer is
** A and X, dereferenced through [r0],y or [r1],y. The steps follow registers
** and flags, not what a pointer means, and hold there as they are.
**
** C4(e): TableIndex runs in the large model too (C4(b) kept it off there).
** Its pattern, an address of 16 bits in Y read by a:$n,y, is made there only
** for a static object's element (g_addaddr_static's data bank form, then
** g_getind with CF_DATABANK): "adc #.loword(sym)", and sym is in the data
** bank, which is DBR (9.3). The step changes no bank: before and after, the
** load is through DBR. What it changes is where 16 bits wrap (ADC at $FFFF,
** an index into the next bank), the same as in the small model, and the same
** bound (OffsetBounded) settles it: an offset not negative, and an element
** within its object, which never crosses a bank. Inline assembly with the
** pattern is read through DBR either way, as in the small model.
*/



#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* common */
#include "chartype.h"
#include "xmalloc.h"

/* cc65 */
#include "codeent.h"
#include "codegen.h"
#include "codeopt.h"
#include "codeseg.h"
#include "coptjmp.h"
#include "datatype.h"
#include "error.h"
#include "funcdesc.h"
#include "global.h"
#include "opcodes.h"
#include "segments.h"
#include "symentry.h"
#include "symtab.h"



/*****************************************************************************/
/*                         What an insn reads, writes                        */
/*****************************************************************************/



/* The registers and flags a scan follows */
#define R_A     0x01U
#define R_X     0x02U
#define R_Y     0x04U
#define R_NZ    0x08U           /* N and Z, together */
#define R_C     0x10U
#define R_ALL   (R_A | R_X | R_Y | R_NZ | R_C)

/* What an RTL reads: the function's result's registers (spec/abi-65816.md
** section 4): none for void, A for a result of one or two bytes, else A and
** X (a long, a far pointer, a struct's hidden address in LARGE). RunOpt sets
** it for each function; A and X where the function isn't known.
*/
static unsigned RetReads = 0x03U;

/* What an insn does to them */
typedef struct {
    unsigned Reads;
    unsigned Writes;            /* written whole, the old value gone */
    int      Stop;              /* a scan can't follow past it */
} RegEffect;



static int Is (const CodeEntry* E, const char* Mnemo)
/* True if E's mnemonic is Mnemo */
{
    return strcmp (GetOPCDesc (E->OPC)->Mnemo, Mnemo) == 0;
}



static unsigned IndexReg (const CodeEntry* E)
/* The index register E's addressing reads, if any */
{
    switch (E->AM) {
        case AM65_ZPX:
        case AM65_ABSX:
        case AM65_ZPX_IND:
        case AM65_ABSLX:
            return R_X;
        case AM65_ZPY:
        case AM65_ABSY:
        case AM65_ZP_INDY:
        case AM65_SR_INDY:
        case AM65_ZP_INDLY:
            return R_Y;
        default:
            return 0;
    }
}



static RegEffect Effect (const CodeEntry* E)
/* What E reads and writes of the registers and flags followed. Anything not
** known here stops a scan.
*/
{
    RegEffect R = { 0, 0, 0 };
    unsigned Idx = IndexReg (E);
    int Acc = E->AM == AM65_ACC || E->AM == AM65_IMP;

    if (Is (E, "lda")) {
        R.Reads = Idx;  R.Writes = R_A | R_NZ;
    } else if (Is (E, "ldx")) {
        R.Reads = Idx;  R.Writes = R_X | R_NZ;
    } else if (Is (E, "ldy")) {
        R.Reads = Idx;  R.Writes = R_Y | R_NZ;
    } else if (Is (E, "sta")) {
        R.Reads = R_A | Idx;
    } else if (Is (E, "stx")) {
        R.Reads = R_X | Idx;
    } else if (Is (E, "sty")) {
        R.Reads = R_Y | Idx;
    } else if (Is (E, "stz")) {
        R.Reads = Idx;
    } else if (Is (E, "tax")) {
        R.Reads = R_A;  R.Writes = R_X | R_NZ;
    } else if (Is (E, "tay")) {
        R.Reads = R_A;  R.Writes = R_Y | R_NZ;
    } else if (Is (E, "txa")) {
        R.Reads = R_X;  R.Writes = R_A | R_NZ;
    } else if (Is (E, "tya")) {
        R.Reads = R_Y;  R.Writes = R_A | R_NZ;
    } else if (Is (E, "txy")) {
        R.Reads = R_X;  R.Writes = R_Y | R_NZ;
    } else if (Is (E, "tyx")) {
        R.Reads = R_Y;  R.Writes = R_X | R_NZ;
    } else if (Is (E, "tsc") || Is (E, "tdc")) {
        R.Writes = R_A | R_NZ;
    } else if (Is (E, "tcs")) {
        R.Reads = R_A;
    } else if (Is (E, "tcd")) {
        R.Reads = R_A;  R.Writes = R_NZ;
    } else if (Is (E, "pha")) {
        R.Reads = R_A;
    } else if (Is (E, "phx")) {
        R.Reads = R_X;
    } else if (Is (E, "phy")) {
        R.Reads = R_Y;
    } else if (Is (E, "pla")) {
        R.Writes = R_A | R_NZ;
    } else if (Is (E, "plx")) {
        R.Writes = R_X | R_NZ;
    } else if (Is (E, "ply")) {
        R.Writes = R_Y | R_NZ;
    } else if (Is (E, "pld") || Is (E, "plb")) {
        R.Writes = R_NZ;
    } else if (Is (E, "php")) {
        R.Reads = R_NZ | R_C;
    } else if (Is (E, "plp")) {
        R.Writes = R_NZ | R_C;
    } else if (Is (E, "phd") || Is (E, "phb") || Is (E, "phk") || Is (E, "pea") ||
               Is (E, "nop") || Is (E, "rep")) {
        /* none of them */
    } else if (Is (E, "clc") || Is (E, "sec")) {
        R.Writes = R_C;
    } else if (Is (E, "adc") || Is (E, "sbc")) {
        R.Reads = R_A | R_C | Idx;  R.Writes = R_A | R_NZ | R_C;
    } else if (Is (E, "and") || Is (E, "ora") || Is (E, "eor")) {
        R.Reads = R_A | Idx;  R.Writes = R_A | R_NZ;
    } else if (Is (E, "cmp")) {
        R.Reads = R_A | Idx;  R.Writes = R_NZ | R_C;
    } else if (Is (E, "cpx")) {
        R.Reads = R_X;  R.Writes = R_NZ | R_C;
    } else if (Is (E, "cpy")) {
        R.Reads = R_Y;  R.Writes = R_NZ | R_C;
    } else if (Is (E, "inc") || Is (E, "dec") || Is (E, "ina") || Is (E, "dea")) {
        if (Acc) {
            R.Reads = R_A;  R.Writes = R_A | R_NZ;
        } else {
            R.Reads = Idx;  R.Writes = R_NZ;
        }
    } else if (Is (E, "inx") || Is (E, "dex")) {
        R.Reads = R_X;  R.Writes = R_X | R_NZ;
    } else if (Is (E, "iny") || Is (E, "dey")) {
        R.Reads = R_Y;  R.Writes = R_Y | R_NZ;
    } else if (Is (E, "asl") || Is (E, "lsr")) {
        if (Acc) {
            R.Reads = R_A;  R.Writes = R_A | R_NZ | R_C;
        } else {
            R.Reads = Idx;  R.Writes = R_NZ | R_C;
        }
    } else if (Is (E, "rol") || Is (E, "ror")) {
        if (Acc) {
            R.Reads = R_A | R_C;  R.Writes = R_A | R_NZ | R_C;
        } else {
            R.Reads = R_C | Idx;  R.Writes = R_NZ | R_C;
        }
    } else if (Is (E, "xba")) {
        R.Reads = R_A;  R.Writes = R_A | R_NZ;
    } else if (Is (E, "jsl")) {
        /* A call: its arguments in A and X (the compiler's calls pass nothing
        ** in Y, but inline assembly may, as cc65's optimizer allows for);
        ** Y and the flags undefined after
        */
        R.Reads = R_A | R_X | R_Y;  R.Writes = R_Y | R_NZ | R_C;
    } else if (Is (E, "rtl")) {
        /* A return: the result in A and X (as RetReads has it, oocc#110);
        ** nothing else is the caller's
        */
        R.Reads = RetReads;  R.Writes = R_Y | R_NZ | R_C;
    } else {
        /* SEP (a width change), branches, jumps, block moves,
        ** BIT, and anything else: unproven
        */
        R.Stop = 1;
    }
    return R;
}



static unsigned BranchReads (const CodeEntry* E)
/* The flags a conditional branch reads (V isn't followed) */
{
    switch (GetBranchCond (E->OPC)) {
        case BC_EQ: case BC_NE: case BC_MI: case BC_PL:   return R_NZ;
        case BC_CC: case BC_CS:                           return R_C;
        default:                                          return 0;
    }
}



static int WidthOnly (const CodeEntry* E)
/* True for "sep #$20", "rep #$20" or "rep #$30" (oocc#112): A's width, X's
** and Y's 16 bits; nothing else changes. A scan for X, Y, N/Z or C passes
** over them: none of the four is written in part while A is 8 bits wide (X
** and Y stay 16, and an insn on A sets N and Z whole from its 8 bits).
*/
{
    return (Is (E, "sep") && CE_IsKnownImm (E, 0x20)) ||
           (Is (E, "rep") && (CE_IsKnownImm (E, 0x20) || CE_IsKnownImm (E, 0x30)));
}



static int RegsDeadAt (CodeSeg* S, unsigned I, unsigned Regs, unsigned Jumps)
/* RegsDead's scan, following at most Jumps branches and jumps on each path */
{
    while (Regs != 0 && I < CS_GetEntryCount (S)) {
        CodeEntry* E = CS_GetEntry (S, I);
        RegEffect R;

        if ((E->Info & (OF_CBRA | OF_UBRA)) != 0) {
            /* A jump goes on at its target; a branch, on both of its paths */
            if (E->JumpTo == 0 || Jumps == 0) {
                return 0;
            }
            --Jumps;
            if ((E->Info & OF_CBRA) != 0) {
                if ((BranchReads (E) & Regs) != 0 ||
                    !RegsDeadAt (S, CS_GetEntryIndex (S, E->JumpTo->Owner), Regs, Jumps)) {
                    return 0;
                }
                ++I;
            } else {
                I = CS_GetEntryIndex (S, E->JumpTo->Owner);
            }
            continue;
        }

        if ((Regs & R_A) == 0 && WidthOnly (E)) {
            ++I;
            continue;
        }
        R = Effect (E);
        if (R.Reads & Regs) {
            return 0;
        }
        Regs &= ~R.Writes;
        if (Regs == 0 || Is (E, "rtl")) {
            /* (at a return, what it doesn't read is dead: RetReads) */
            return 1;
        }
        if (R.Stop) {
            return 0;
        }
        ++I;
    }
    return Regs == 0;
}



static int RegsDead (CodeSeg* S, unsigned I, unsigned Regs)
/* True if, from entry I on, along every path, each of Regs is written whole
** before anything reads it. Branches and jumps to labels here are followed,
** both paths of a branch, up to four on each path (a loop ends the scan
** there unproven); anything Effect doesn't know, an indirect jump, or the
** end of the code ends it unproven. A SEP or REP of A's width alone is
** passed over once A isn't among Regs (WidthOnly).
*/
{
    return RegsDeadAt (S, I, Regs, 4);
}



/*****************************************************************************/
/*                               The native steps                            */
/*****************************************************************************/



static unsigned OptBoolBranch (CodeSeg* S)
/* A comparison made into 0 or 1 only to be branched on (codegen.c's Compare
** and Bool, then g_falsejump or g_truejump):
**
**      LF:     lda     #$0000          (LF optional)
**              bra     Ldone
**      LT:     lda     #$0001
**      Ldone:  jeq     X               (or jne, beq, bne)
**      next:
**
** For jeq, the false path is LF and the true one LT:
**
**      LF:     jmp     X
**      LT:     next
**
** For jne, LT jumps to X and LF falls through:
**
**      LF:     bra     Ldone
**      LT:     jmp     X
**      Ldone:  next
**
** (the jump steps then tidy the branches around). Only if A and N/Z are dead
** at next and at X, as neither path keeps the 0 or 1; Ldone must be
** referenced by the BRA alone.
*/
{
    unsigned Changes = 0;
    unsigned I = 0;

    while (I + 4 < CS_GetEntryCount (S)) {

        CodeEntry* E0 = CS_GetEntry (S, I);
        CodeEntry* E1 = CS_GetEntry (S, I+1);
        CodeEntry* E2 = CS_GetEntry (S, I+2);
        CodeEntry* E3 = CS_GetEntry (S, I+3);
        CodeLabel* Done;
        CodeLabel* X;
        bc_t       BC;
        unsigned   XI;

        if (!Is (E0, "lda") || !CE_IsKnownImm (E0, 0)                   ||
            (E1->Info & OF_UBRA) == 0 || CE_HasLabel (E1)               ||
            (Done = E1->JumpTo) == 0 || Done->Owner != E3               ||
            CL_GetRefCount (Done) != 1 || CE_GetLabelCount (E3) != 1    ||
            !Is (E2, "lda") || !CE_IsKnownImm (E2, 1) || !CE_HasLabel (E2) ||
            (E3->Info & OF_CBRA) == 0 || (X = E3->JumpTo) == 0) {
            ++I;
            continue;
        }
        BC = GetBranchCond (E3->OPC);
        XI = CS_GetEntryIndex (S, X->Owner);
        if ((BC != BC_EQ && BC != BC_NE)                                 ||
            (XI >= I && XI <= I + 3)                                     ||
            !RegsDead (S, I + 4, R_A | R_NZ) || !RegsDead (S, XI, R_A | R_NZ)) {
            ++I;
            continue;
        }

        if (BC == BC_EQ) {
            /* LF: jmp X, in place of lda #0 (its labels kept) */
            CodeEntry* J = NewCodeEntry (OP65_JMP, AM65_BRA, X->Name, X, E0->LI);
            CS_InsertEntry (S, J, I);
            CS_MoveLabels (S, E0, J);
            CS_DelEntry (S, I+1);               /* lda #0 */
            CS_DelEntry (S, I+1);               /* bra Ldone, Ldone deleted */
            CS_DelEntry (S, I+1);               /* lda #1: LT onto the jeq */
            CS_DelEntry (S, I+1);               /* jeq X: LT onto next */
        } else {
            /* LT: jmp X, in place of lda #1 (its labels kept) */
            CodeEntry* J = NewCodeEntry (OP65_JMP, AM65_BRA, X->Name, X, E2->LI);
            CS_InsertEntry (S, J, I+2);
            CS_MoveLabels (S, E2, J);
            CS_DelEntry (S, I+3);               /* lda #1 */
            CS_DelEntry (S, I+3);               /* jne X: Ldone onto next */
            CS_DelEntry (S, I);                 /* lda #0: LF onto the bra */
        }
        ++Changes;
    }
    return Changes;
}



static int ZBranch (const CodeEntry* E)
/* True for a branch on Z alone (beq, bne, short or long) to a local label */
{
    bc_t BC;
    return (E->Info & OF_CBRA) != 0 && E->JumpTo != 0 &&
           ((BC = GetBranchCond (E->OPC)) == BC_EQ || BC == BC_NE);
}



static unsigned OptKnownBranch (CodeSeg* S)
/* A branch on Z that a load of a constant decides: a condition's && or ||
** made into 0 or 1 (codegen.c's Bool) and branched on at once, maybe after a
** jump and a "cmp #$0000" (codegen.c's test of a value), its paths joined
** again by the jump steps:
**
**              lda     #$0000          lda     #$0000
**              beq     L               jmp     L
**      LT:     lda     #$0001          LT:     lda     #$0001
**      L1:     cmp     #$0000          jmp     X
**              bne     X               L1: (as it was)
**
** From the load, its own path is followed: through jumps, "cmp #$0000"
** (whose N and Z, from A less 0, are the load's), and each branch on Z, which
** the constant decides, up to the first entry that is none of these, D, at
** most eight; a jump to D goes in after the load. The entries it passed stay
** for any other path to them, and the jump steps take out what no path
** reaches. A, N and Z are as they were at D; C is too, unless the path passed
** a CMP (which sets it): then C must be dead at D. Nothing else is read, so
** the load itself is left to UnusedWrites, which takes it out where its A, N
** and Z are dead. Only if the path passes a branch, and ends at an entry
** that is none of the above (so that, once made, the step finds nothing
** more there). Z is the same with A 8 or 16 bits wide for 0 and for a
** constant whose low byte isn't 0; others are left.
*/
{
    unsigned Changes = 0;
    unsigned I = 0;

    while (I + 1 < CS_GetEntryCount (S)) {

        CodeEntry* L = CS_GetEntry (S, I);
        unsigned   P = I + 1;
        unsigned   Steps;
        int        Branched = 0;
        int        Cmp = 0;
        int        Zero;
        CodeEntry* D = 0;

        if (!Is (L, "lda") || !CE_IsConstImm (L) || (L->Num != 0 && (L->Num & 0xFF) == 0)) {
            ++I;
            continue;
        }
        Zero = L->Num == 0;
        for (Steps = 0; Steps < 8 && P < CS_GetEntryCount (S); ++Steps) {
            CodeEntry* E = CS_GetEntry (S, P);
            if (Is (E, "cmp") && CE_IsKnownImm (E, 0)) {
                Cmp = 1;
                ++P;
            } else if ((E->Info & OF_UBRA) != 0 && E->JumpTo != 0) {
                P = CS_GetEntryIndex (S, E->JumpTo->Owner);
            } else if (ZBranch (E)) {
                Branched = 1;
                if ((GetBranchCond (E->OPC) == BC_EQ) == Zero) {
                    P = CS_GetEntryIndex (S, E->JumpTo->Owner);
                } else {
                    ++P;
                }
            } else {
                D = E;
                break;
            }
        }
        if (D == 0 || !Branched || (Cmp && !RegsDead (S, P, R_C))) {
            ++I;
            continue;
        }
        {
            CodeLabel* Lab = CS_GenLabel (S, D);
            CS_InsertEntry (S, NewCodeEntry (OP65_JMP, AM65_BRA, Lab->Name, Lab, L->LI), I + 1);
        }
        ++Changes;
        I += 2;
    }
    return Changes;
}



static unsigned OptBranchOverJump (CodeSeg* S)
/* A conditional branch over an unconditional jump to a local label:
**
**              beq     L1              (any condition, short or long)
**              jmp     X               (no label)
**      L1:
**
** becomes "jne X" (the inverse condition, long). The flags are as they were.
*/
{
    unsigned Changes = 0;
    unsigned I = 0;

    while (I + 2 < CS_GetEntryCount (S)) {

        CodeEntry* E = CS_GetEntry (S, I);
        CodeEntry* N = CS_GetEntry (S, I+1);
        CodeLabel* L1;

        if ((E->Info & OF_CBRA) != 0 && (L1 = E->JumpTo) != 0              &&
            L1->Owner == CS_GetEntry (S, I+2)                               &&
            (N->Info & OF_UBRA) != 0 && N->JumpTo != 0 && !CE_HasLabel (N)) {

            CE_ReplaceOPC (E, MakeLongBranch (GetInverseBranch (E->OPC)));
            CS_MoveLabelRef (S, E, N->JumpTo);
            CS_DelEntry (S, I+1);
            ++Changes;
        } else {
            ++I;
        }
    }
    return Changes;
}



static int IsReg (const char* Arg)
/* True for one of the pseudo-registers r0-r7, maybe with an offset (r0+2) */
{
    return Arg[0] == 'r' && Arg[1] >= '0' && Arg[1] <= '7' &&
           (Arg[2] == '\0' || (Arg[2] == '+' && Arg[3] != '\0'));
}



static int SameSlot (const CodeEntry* A, const CodeEntry* B)
/* True if A and B address the same stack slot (n,s) or pseudo-register:
** memory that is the program's own, never a device's
*/
{
    if (A->AM != B->AM || strcmp (A->Arg, B->Arg) != 0) {
        return 0;
    }
    /* Not an indexed pseudo-register (r0,x): the index may change between */
    return A->AM == AM65_SR || ((A->AM == AM65_ZP || A->AM == AM65_ABS) && IsReg (A->Arg));
}



static unsigned OptStoreLoad (CodeSeg* S)
/* A store of A to a stack slot or pseudo-register and a load of it straight
** back: the load goes, A holding the value. Only if N/Z are dead after it
** (the load set them; whatever came before the store may not have). The
** load must have no label: nothing else reaches it.
**
** A long, stored by g_putlocal and loaded back by g_getlocal:
**
**              sta     lo,s
**              tay
**              txa
**              sta     hi,s
**              tya
**              lda     hi,s
**              tax
**              lda     lo,s
**
** loses the last three: A and X are as loaded, and the TYA set N/Z from A
** as the last LDA would.
*/
{
    unsigned Changes = 0;
    unsigned I = 0;

    while (I + 1 < CS_GetEntryCount (S)) {

        CodeEntry* E = CS_GetEntry (S, I);
        CodeEntry* N = CS_GetEntry (S, I+1);

        if (I + 7 < CS_GetEntryCount (S)        &&
            Is (E, "sta")                       &&
            Is (N, "tay")                       &&
            Is (CS_GetEntry (S, I+2), "txa")    &&
            Is (CS_GetEntry (S, I+3), "sta")    &&
            Is (CS_GetEntry (S, I+4), "tya")    &&
            Is (CS_GetEntry (S, I+5), "lda")    &&
            Is (CS_GetEntry (S, I+6), "tax")    &&
            Is (CS_GetEntry (S, I+7), "lda")    &&
            SameSlot (CS_GetEntry (S, I+3), CS_GetEntry (S, I+5)) &&
            SameSlot (E, CS_GetEntry (S, I+7))  &&
            !CS_RangeHasLabel (S, I+1, 7)) {
            CS_DelEntries (S, I+5, 3);
            ++Changes;
            continue;
        }

        if (Is (E, "sta") && Is (N, "lda") && SameSlot (E, N) && !CE_HasLabel (N) &&
            RegsDead (S, I+2, R_NZ)) {
            CS_DelEntry (S, I+1);
            ++Changes;
            continue;
        }
        ++I;
    }
    return Changes;
}



static unsigned OptLoadStore (CodeSeg* S)
/* A load from a stack slot or pseudo-register and a store straight back to it,
** the store writing what is there: the store goes. A long's too, its words
** loaded into A and X and stored back (a shift's byte move, then its bit loop
** on r1):
**
**              lda     P               lda     P
**              sta     P               ldx     Q
**                                      sta     P
**                                      stx     Q
**
** A store sets no flags, so none change. The stores must have no label (the
** loads are all that reaches them), and P and Q differ, so the second load
** doesn't read what the first store would have changed.
*/
{
    unsigned Changes = 0;
    unsigned I = 0;

    while (I + 1 < CS_GetEntryCount (S)) {

        CodeEntry* L = CS_GetEntry (S, I);
        CodeEntry* N = CS_GetEntry (S, I+1);

        if (Is (L, "lda") && Is (N, "sta") && SameSlot (L, N) && !CE_HasLabel (N)) {
            CS_DelEntry (S, I+1);
            ++Changes;
            continue;
        }
        if (I + 3 < CS_GetEntryCount (S) && Is (L, "lda") && Is (N, "ldx")) {
            CodeEntry* SA = CS_GetEntry (S, I+2);
            CodeEntry* SX = CS_GetEntry (S, I+3);
            if (Is (SA, "sta") && Is (SX, "stx") && SameSlot (L, SA) && SameSlot (N, SX) &&
                strcmp (L->Arg, N->Arg) != 0 && !CS_RangeHasLabel (S, I+2, 2)) {
                CS_DelEntries (S, I+2, 2);
                ++Changes;
                continue;
            }
        }
        ++I;
    }
    return Changes;
}



static int OffsetBounded (CodeSeg* S, unsigned I)
/* True if A at entry I is known to be from "and #imm" and shifts left that
** keep it unsigned below $10000 (see OptTableIndex); entries I-1 back to the
** AND without labels, as nothing else may come in between
*/
{
    unsigned Shifts = 0;
    while (I > 0) {
        CodeEntry* E = CS_GetEntry (S, --I);
        if (Is (E, "asl") && E->AM == AM65_ACC) {
            ++Shifts;
        } else if ((Is (E, "ldx") || Is (E, "ldy")) && E->AM == AM65_IMM) {
            /* A untouched */
        } else if (Is (E, "and") && CE_IsConstImm (E)) {
            return Shifts < 16 && ((E->Num & 0xFFFFUL) << Shifts) <= 0x7FFFUL;
        } else {
            return 0;
        }
        if (CE_HasLabel (E) && !Is (E, "and")) {
            return 0;
        }
    }
    return 0;
}



static unsigned OptTableIndex (CodeSeg* S)
/* A table's address added to an offset, then loads indexed from it
** (codegen.c's g_addstatic or add of an address, then g_getind):
**
**              clc
**              adc     #_table
**              tay
**              ldx     a:$0002,y       (one or more lda or ldx a:$n,y)
**              lda     a:$0000,y
**
** becomes an index on the table itself, Y the offset:
**
**              tay
**              ldx     a:_table+$0002,y
**              lda     a:_table+$0000,y
**
** Only if Y is dead after the loads (it held the address; it now holds the
** offset). C is dead at a template's start, so the CLC's going doesn't matter
** (see the top of this file); the loads leave N/Z as they did.
**
** And only if the offset is known not to be negative: ADC wraps in 16 bits,
** but an index doesn't (a:_table+n,y past $FFFF is bank 1), so a negative
** offset, which a pointer into an object's middle may take, would read the
** wrong bank (test/val's bug3010). Known here: an AND with a constant, then
** only ASL A (loads of X or Y between), its bits kept below $8000: bit 15
** clear, so not negative ("and #$FFFE" with no shift, a byte table's "& ~1",
** passes a negative int through).
**
** C and A change too (C is the CLC's, not the ADC's; A holds the offset, not
** the address), so C must be dead after the loads, and A unless one of them
** is an LDA.
*/
{
    unsigned Changes = 0;
    unsigned I = 0;

    while (I + 3 < CS_GetEntryCount (S)) {

        CodeEntry* C   = CS_GetEntry (S, I);
        CodeEntry* Add = CS_GetEntry (S, I+1);
        CodeEntry* T   = CS_GetEntry (S, I+2);
        unsigned   J   = I + 3;
        unsigned   K;

        if (!Is (C, "clc") || !Is (Add, "adc") || Add->AM != AM65_IMM          ||
            CE_IsConstImm (Add) || !Is (T, "tay")                              ||
            CS_RangeHasLabel (S, I, 3) || !OffsetBounded (S, I)) {
            ++I;
            continue;
        }
        /* The loads: lda or ldx a:$n,y, no labels */
        while (J < CS_GetEntryCount (S)) {
            CodeEntry* L = CS_GetEntry (S, J);
            if ((!Is (L, "lda") && !Is (L, "ldx")) || L->AM != AM65_ABSY ||
                strncmp (L->Arg, "a:$", 3) != 0 || CE_HasLabel (L)) {
                break;
            }
            ++J;
        }
        {
            unsigned Dead = R_Y | R_C;
            for (K = I + 3; K < J && !Is (CS_GetEntry (S, K), "lda"); ++K) {
            }
            if (K == J) {
                Dead |= R_A;                    /* no LDA among the loads */
            }
            if (J == I + 3 || !RegsDead (S, J, Dead)) {
                ++I;
                continue;
            }
        }
        for (K = I + 3; K < J; ++K) {
            CodeEntry* L = CS_GetEntry (S, K);
            char Buf[256];
            sprintf (Buf, "a:%s+%s", Add->Arg, L->Arg + 2);
            CE_SetArg (L, Buf);
        }
        CS_DelEntries (S, I, 2);                /* clc, adc #_table */
        ++Changes;
        I += 1;
    }
    return Changes;
}



static int RunKeepsX (const CodeEntry* E)
/* True if E may come between OptFarPointer's TAX and its STA: an insn on A,
** C and N/Z only (no stack push or pull, no X, no branch, no label), not
** touching a pseudo-register
*/
{
    static const char* const Ok[] = {
        "lda", "adc", "sbc", "and", "ora", "eor", "cmp", "clc", "sec",
        "asl", "lsr", "rol", "ror", "inc", "dec"
    };
    unsigned K;
    RegEffect R;
    for (K = 0; K < sizeof (Ok) / sizeof (Ok[0]); ++K) {
        if (Is (E, Ok[K])) {
            break;
        }
    }
    if (K == sizeof (Ok) / sizeof (Ok[0]) || CE_HasLabel (E)) {
        return 0;
    }
    switch (E->AM) {
        case AM65_IMM:
        case AM65_SR:
        case AM65_ACC:
        case AM65_IMP:
            break;
        case AM65_ZP:
        case AM65_ABS:
            if (IsReg (E->Arg)) {
                return 0;
            }
            break;
        default:
            return 0;
    }
    R = Effect (E);
    return !R.Stop && ((R.Reads | R.Writes) & R_X) == 0;
}



static unsigned char* AWidths (CodeSeg* S);
static int RTNumber (const char* S, long* N);



static int XCopyAt (CodeSeg* S, unsigned I, const unsigned char* M8)
/* True if entry I, "lda n,s", loads a word X still holds: a PHX's, with no
** label from it to I, and between them nothing that writes X, stores to the
** stack by n,s, pulls, moves S other than by pushes, branches, calls or
** changes a width (oocc#101: a far pointer argument, pushed from A and X at
** the entry and read back as "lda 3,s; tax", is in X already)
*/
{
    const CodeEntry* L = CS_GetEntry (S, I);
    long N;
    int Depth = 0;                      /* the bytes pushed after the slot */
    unsigned K = I;

    if (!Is (L, "lda") || L->AM != AM65_SR || !RTNumber (L->Arg, &N) || M8 == 0 || M8[I]) {
        return 0;
    }
    while (K > 0) {
        CodeEntry* E;
        RegEffect R;
        if (CE_HasLabel (CS_GetEntry (S, K))) {
            return 0;
        }
        E = CS_GetEntry (S, --K);
        if (Is (E, "phx")) {
            if (N == Depth + 1) {
                return 1;
            }
            Depth += 2;
            continue;
        }
        if (Is (E, "phy") || Is (E, "pea")) {
            Depth += 2;
            continue;
        }
        if (Is (E, "pha")) {
            Depth += M8[K]? 1 : 2;
            continue;
        }
        R = Effect (E);
        if ((R.Writes & R_X) != 0 || R.Stop || (E->Info & (OF_CBRA | OF_UBRA)) != 0 ||
            Is (E, "jsl") || Is (E, "rtl") || Is (E, "tsc") || Is (E, "tcs") ||
            Is (E, "rep") || Is (E, "sep") || Is (E, "php") || Is (E, "phb") ||
            Is (E, "phk") || Is (E, "phd") || Is (E, "pla") || Is (E, "plx") ||
            Is (E, "ply") || Is (E, "plp") || Is (E, "plb") || Is (E, "pld") ||
            (E->AM == AM65_SR && (Is (E, "sta") || Is (E, "stz") || Is (E, "inc") ||
                                  Is (E, "dec") || Is (E, "asl") || Is (E, "lsr") ||
                                  Is (E, "rol") || Is (E, "ror") || Is (E, "tsb") ||
                                  Is (E, "trb")))) {
            return 0;
        }
    }
    return 0;
}



static unsigned OptFarPointer (CodeSeg* S)
/* C4(e), the large data model: a pointer's high word stored to a
** pseudo-register's bank through X (g_getlocal's or g_getstatic's long
** load, then FarGetind's or g_addeqind's STA, STX):
**
**              tax                     sta     r0+2
**              (insns on A)            (the same)
**              sta     r0              sta     r0
**              stx     r0+2
**
** Only if X is dead after (it held the high word; it is now what it was
** before), and the insns between touch neither X nor the pseudo-register nor
** the stack, and have no labels. N/Z: TAX set them, STA doesn't, so one of
** the insns between must set them too, or they must be dead after.
**
** Not where the TAX's word is loaded from a PHX's copy that X still holds
** (XCopyAt): there the load and the TAX are as good as gone (RegTrack), and
** the copy with them (UnreadPush), where the STA would read it again
** (oocc#101: a function given a far pointer and returning a word, 28 cycles a
** call more since RetReads let X be dead at its RTL).
*/
{
    unsigned Changes = 0;
    unsigned I = 0;
    unsigned char* M8 = AWidths (S);

    while (I + 2 < CS_GetEntryCount (S)) {
        CodeEntry* T = CS_GetEntry (S, I);
        unsigned   J = I + 1;
        int        NZ = 0;
        CodeEntry* Lo;
        CodeEntry* Hi;
        char       Buf[64];

        if (!Is (T, "tax") || (I > 0 && XCopyAt (S, I - 1, M8))) {
            ++I;
            continue;
        }
        /* The insns on A, up to an STA to a pseudo-register */
        while (J < CS_GetEntryCount (S)) {
            CodeEntry* E = CS_GetEntry (S, J);
            if (Is (E, "sta") && (E->AM == AM65_ZP || E->AM == AM65_ABS) &&
                IsReg (E->Arg) && E->Arg[2] == '\0') {
                break;
            }
            if (!RunKeepsX (E)) {
                J = CS_GetEntryCount (S);
                break;
            }
            if (Effect (E).Writes & R_NZ) {
                NZ = 1;
            }
            ++J;
        }
        if (J + 1 >= CS_GetEntryCount (S)) {
            ++I;
            continue;
        }
        Lo = CS_GetEntry (S, J);
        Hi = CS_GetEntry (S, J + 1);
        snprintf (Buf, sizeof (Buf), "%s+2", Lo->Arg);
        if (!Is (Hi, "stx") || Hi->AM != Lo->AM || strcmp (Hi->Arg, Buf) != 0 ||
            CE_HasLabel (Lo) || CE_HasLabel (Hi) ||
            !RegsDead (S, J + 2, NZ? R_X : (R_X | R_NZ))) {
            ++I;
            continue;
        }
        {
            CodeEntry* N = NewCodeEntry (OP65_STA, Lo->AM, Buf, 0, T->LI);
            CS_InsertEntry (S, N, I + 1);
            CS_MoveLabels (S, T, N);
            CS_DelEntry (S, I);                 /* the TAX */
            CS_DelEntry (S, J + 1);             /* the STX (J+1, the TAX gone, N in) */
        }
        xfree (M8);
        M8 = AWidths (S);                       /* (the insns after have moved) */
        ++Changes;
        ++I;
    }
    xfree (M8);
    return Changes;
}



static int SameImm (const CodeEntry* E, const char* Mnemo, unsigned long Num)
/* True if E is Mnemo with the constant Num as its immediate operand */
{
    return Is (E, Mnemo) && CE_IsKnownImm (E, Num);
}



static int SignExtendAt (CodeSeg* S, unsigned I)
/* True if entries I to I+3 are codegen.c's extension of a signed char:
** "and #$00FF / eor #$0080 / sec / sbc #$0080"
*/
{
    return I + 3 < CS_GetEntryCount (S)                   &&
           SameImm (CS_GetEntry (S, I),   "and", 0x00FF)  &&
           SameImm (CS_GetEntry (S, I+1), "eor", 0x0080)  &&
           Is (CS_GetEntry (S, I+2), "sec")               &&
           SameImm (CS_GetEntry (S, I+3), "sbc", 0x0080);
}



static unsigned OptDupExt (CodeSeg* S)
/* A conversion done twice in a row: the second goes.
**
**              and     #n              and     #n
**              and     #n
**
**              and     #$00FF          (a signed char's extension, the
**              eor     #$0080          same four again after it)
**              sec
**              sbc     #$0080
**
** Each is idempotent: given what the first left in A, the second leaves A as
** it was, and sets the flags it reads (N and Z; for the extension C and V
** too, by its SBC) from the same operands the first's last insn had, so as
** the first left them: nothing anywhere changes. At either width of A, as
** long as the two run at the same width (they are next to each other, with
** no SEP or REP between). The second must have no label on any of its
** entries, so that every path to it comes through the first.
*/
{
    unsigned Changes = 0;
    unsigned I = 0;

    while (I + 1 < CS_GetEntryCount (S)) {
        CodeEntry* E = CS_GetEntry (S, I);
        CodeEntry* N = CS_GetEntry (S, I+1);
        unsigned K;

        if (Is (E, "and") && CE_IsConstImm (E) && SameImm (N, "and", E->Num) && !CE_HasLabel (N)) {
            CS_DelEntry (S, I+1);
            ++Changes;
            continue;
        }
        if (SignExtendAt (S, I) && SignExtendAt (S, I+4)) {
            for (K = I+4; K < I+8 && !CE_HasLabel (CS_GetEntry (S, K)); ++K) {
            }
            if (K == I+8) {
                CS_DelEntries (S, I+4, 4);
                ++Changes;
                continue;
            }
        }
        ++I;
    }
    return Changes;
}



static unsigned OptCmpZero (CodeSeg* S)
/* A "cmp #$0000" whose N and Z the insn before it has set already, from A,
** and which only a branch on Z or N reads: it goes. Its C (always 1) must be
** dead on both of the branch's paths.
*/
{
    unsigned Changes = 0;
    unsigned I = 1;

    while (I + 2 < CS_GetEntryCount (S)) {

        CodeEntry* P = CS_GetEntry (S, I-1);
        CodeEntry* E = CS_GetEntry (S, I);
        CodeEntry* B = CS_GetEntry (S, I+1);
        bc_t       BC;

        if (Is (E, "cmp") && CE_IsKnownImm (E, 0) && !CE_HasLabel (E)       &&
            (Effect (P).Writes & (R_A | R_NZ)) == (R_A | R_NZ)              &&
            !Is (P, "xba")                                                  &&
            (B->Info & OF_CBRA) != 0 && B->JumpTo != 0                      &&
            ((BC = GetBranchCond (B->OPC)) == BC_EQ || BC == BC_NE ||
             BC == BC_MI || BC == BC_PL)                                    &&
            RegsDead (S, I+2, R_C)                                          &&
            RegsDead (S, CS_GetEntryIndex (S, B->JumpTo->Owner), R_C)) {
            CS_DelEntry (S, I);
            ++Changes;
        } else {
            ++I;
        }
    }
    return Changes;
}



static int FarLowLoad (CodeSeg* S, unsigned I, const char* Reg)
/* True if entry I on is "lda [Reg]", or "ldy #n / lda [Reg],y", with no
** label: the low word of the long whose high word was read just before
*/
{
    CodeEntry* E;
    if (I >= CS_GetEntryCount (S)) {
        return 0;
    }
    E = CS_GetEntry (S, I);
    if (Is (E, "ldy") && E->AM == AM65_IMM && !CE_HasLabel (E) &&
        I + 1 < CS_GetEntryCount (S)) {
        E = CS_GetEntry (S, I+1);
        return Is (E, "lda") && E->AM == AM65_ZP_INDLY && !CE_HasLabel (E) &&
               strcmp (E->Arg, Reg) == 0;
    }
    return Is (E, "lda") && E->AM == AM65_ZP_INDL && !CE_HasLabel (E) &&
           strcmp (E->Arg, Reg) == 0;
}



static int YOffset (const CodeEntry* E, unsigned long* Offs)
/* True if E's argument, read by a:...,y, ends in "$n": n to Offs */
{
    const char* D = strrchr (E->Arg, '$');
    char* End;
    if (E->AM != AM65_ABSY || D == 0 || strncmp (E->Arg, "a:", 2) != 0) {
        return 0;
    }
    *Offs = strtoul (D + 1, &End, 16);
    return End != D + 1 && *End == '\0';
}



static int NearLowLoad (CodeSeg* S, unsigned I, const CodeEntry* High)
/* True if High is "ldx a:...$n+2,y" and entry I, with no label, is
** "lda a:...$n,y" by the same address: the low word of the long whose high
** word High read (g_getind's, or OptTableIndex's "a:_table+$n,y")
*/
{
    CodeEntry* E;
    unsigned long HighOffs, LowOffs;
    if (!Is (High, "ldx") || I >= CS_GetEntryCount (S) || !YOffset (High, &HighOffs)) {
        return 0;
    }
    E = CS_GetEntry (S, I);
    return Is (E, "lda") && !CE_HasLabel (E) && YOffset (E, &LowOffs)         &&
           HighOffs == ((LowOffs + 2) & 0xFFFF)                                &&
           strrchr (E->Arg, '$') - E->Arg == strrchr (High->Arg, '$') - High->Arg &&
           strncmp (E->Arg, High->Arg, strrchr (E->Arg, '$') - E->Arg) == 0;
}



static int FarHighRead (CodeSeg* S, unsigned I)
/* True if entry I, with no label, is a load through rN, "lda [rN]" or "lda
** [rN],y" (its "ldy #n" before it, with no label), straight after "lda
** [rN],y / tax", with no label on the tax: the low word of a far long whose
** high word was just read and moved to X (FarGetind's)
*/
{
    CodeEntry* E = CS_GetEntry (S, I);
    CodeEntry* T;
    CodeEntry* H;
    if (!Is (E, "lda") || CE_HasLabel (E) || !IsReg (E->Arg) ||
        (E->AM != AM65_ZP_INDL && E->AM != AM65_ZP_INDLY)) {
        return 0;
    }
    if (E->AM == AM65_ZP_INDLY) {
        CodeEntry* Y;
        if (I < 1) {
            return 0;
        }
        Y = CS_GetEntry (S, --I);
        if (!Is (Y, "ldy") || Y->AM != AM65_IMM || CE_HasLabel (Y)) {
            return 0;
        }
    }
    if (I < 2) {
        return 0;
    }
    T = CS_GetEntry (S, I-1);
    H = CS_GetEntry (S, I-2);
    return Is (T, "tax") && !CE_HasLabel (T) &&
           Is (H, "lda") && H->AM == AM65_ZP_INDLY && strcmp (H->Arg, E->Arg) == 0;
}



static int FarIndAt (const CodeEntry* E, const char* Mnemo, const char* Reg)
/* True if E is Mnemo through Reg, "[Reg]" or "[Reg],y", with no label */
{
    return Is (E, Mnemo) && !CE_HasLabel (E) && strcmp (E->Arg, Reg) == 0 &&
           (E->AM == AM65_ZP_INDL || E->AM == AM65_ZP_INDLY);
}



static int FarStepHigh (CodeSeg* S, unsigned I)
/* True if entry I, with no label, is "lda [rN],y" (its "ldy #n" before it,
** with no label, or none) straight after a far pointer's low word stepped in
** place through rN, "lda [rN] / clc / adc #n / sta [rN]" (or sec / sbc; each
** through [rN] or [rN],y), with no label on any: the pointer's high word,
** read for the value of ++ or -- on it (AddEqInd's, codegen.c), the object
** already read by the step's own load (oocc#164)
*/
{
    CodeEntry* E = CS_GetEntry (S, I);
    CodeEntry* C;
    CodeEntry* Op;
    if (!Is (E, "lda") || E->AM != AM65_ZP_INDLY || CE_HasLabel (E) || !IsReg (E->Arg) ||
        I < 1) {
        return 0;
    }
    C = CS_GetEntry (S, I-1);
    if (Is (C, "ldy") && C->AM == AM65_IMM && !CE_HasLabel (C)) {
        --I;
    }
    if (I < 4 || !FarIndAt (CS_GetEntry (S, I-1), "sta", E->Arg) ||
        !FarIndAt (CS_GetEntry (S, I-4), "lda", E->Arg)) {
        return 0;
    }
    Op = CS_GetEntry (S, I-2);
    C = CS_GetEntry (S, I-3);
    return Op->AM == AM65_IMM && !CE_HasLabel (Op) && !CE_HasLabel (C) &&
           ((Is (Op, "adc") && Is (C, "clc")) || (Is (Op, "sbc") && Is (C, "sec")));
}



static unsigned OptUnusedWrites (CodeSeg* S)
/* A transfer, or a load of a constant, a stack slot or a pseudo-register,
** whose every result (the register, N and Z) is dead: it goes. So does a
** compare with a constant whose N, Z and C are dead, and an AND, ORA or EOR
** with one whose A and N/Z are (oocc#112: "cmp #$8000" before a mask that
** drops the sign, "and #$00FF" after a char's store when A is loaded next). Loads from
** other memory stay, as reading it may matter: so does a load through a
** pseudo-register ([r0],y in the large data model; (r0),y), which reads what
** it points to, and an indexed one (as SameSlot has it). But not a far
** long's high word, "lda [rN],y" straight before "lda [rN]" (or "ldy #n /
** lda [rN],y") whose result replaces it, which does go (oocc#148: a long
** read through a far pointer whose high word is dropped, "p->l & $FF"): the
** object is still read, by the next load, as a cast of it to a 16-bit type
** reads it. Its "ldy" then goes too, if Y is dead. So do two more forms of
** a long whose half is dropped (oocc#152), the object still read by its other
** half's load: in MEDIUM, its high word "ldx a:$n+2,y" straight before "lda
** a:$n,y" (NearLowLoad), when X is replaced, "*p & $FF"; and through a far
** pointer, its low word "lda [rN]" (or "ldy #n / lda [rN],y") straight after
** "lda [rN],y / tax" (FarHighRead), when A is replaced, "(unsigned) (*p >>
** 16)"; and in MEDIUM, its low word "lda a:$n,y" straight after "ldx
** a:$n+2,y" (NearLowLoad, oocc#156), when A is replaced, "(unsigned) (*p >>
** 16)" through a near pointer. And through a far pointer (every pointer in
** LARGE, __far in MEDIUM), a far pointer's high word read straight after its
** low word is stepped in place through rN (FarStepHigh,
** oocc#164), when A and N/Z are dead: "++*pp;" or "--p->pos;" as a
** statement, whose value AddEqInd makes but nothing uses (the step's own load
** has read the pointer). A load that reads a volatile object
** (CEF_VOLATILE, g_getind's and AddEqInd's) never goes: each of its reads is the
** program's.
*/
{
    unsigned Changes = 0;
    unsigned I = 0;

    while (I + 1 < CS_GetEntryCount (S)) {

        CodeEntry* E = CS_GetEntry (S, I);
        int Candidate = (E->Flags & CEF_VOLATILE) == 0 && (
            Is (E, "tax") || Is (E, "tay") || Is (E, "txa") || Is (E, "tya")   ||
            Is (E, "txy") || Is (E, "tyx")                                     ||
            ((Is (E, "cmp") || Is (E, "cpx") || Is (E, "cpy") ||
              Is (E, "and") || Is (E, "ora") || Is (E, "eor")) && E->AM == AM65_IMM) ||
            ((Is (E, "lda") || Is (E, "ldx") || Is (E, "ldy"))              &&
             (E->AM == AM65_IMM || E->AM == AM65_SR                          ||
              ((E->AM == AM65_ZP || E->AM == AM65_ABS) && IsReg (E->Arg))))   ||
            (Is (E, "lda") && E->AM == AM65_ZP_INDLY && IsReg (E->Arg)        &&
             FarLowLoad (S, I+1, E->Arg))                                     ||
            NearLowLoad (S, I+1, E) || FarHighRead (S, I) || FarStepHigh (S, I) ||
            (I > 0 && NearLowLoad (S, I, CS_GetEntry (S, I-1))));

        /* A label on it doesn't matter: from any path that reaches it, its
        ** results go only where its own path goes on
        */
        if (Candidate && RegsDead (S, I+1, Effect (E).Writes)) {
            CS_DelEntry (S, I);
            ++Changes;
            if (I > 0) {
                --I;
            }
        } else {
            ++I;
        }
    }
    return Changes;
}





static unsigned char* AWidths (CodeSeg* S);
/* See below */



static unsigned ShiftRun (CodeSeg* S, unsigned I, const char* Insn)
/* The number of "Insn a" (asl or lsr) from entry I on, none but the first with
** a label
*/
{
    unsigned N = 0;
    while (I < CS_GetEntryCount (S)) {
        CodeEntry* E = CS_GetEntry (S, I);
        if ((N > 0 && CE_HasLabel (E)) || !Is (E, Insn) || E->AM != AM65_ACC) {
            break;
        }
        ++N;
        ++I;
    }
    return N;
}



static unsigned OptShiftEight (CodeSeg* S)
/* The r0 pointer stage, step 4 (plans/r0-pointer.md): eight or more shifts of
** A by one (codegen.c's ShiftConst), the first eight made a byte swap and
** a mask, the rest kept after them:
**
**      asl a (8 times)         xba; and #$FF00                 (16 cycles to 6)
**      lsr a (8 times)         xba; and #$00FF                 (16 to 6)
**
** N/Z are the result's, as the last shift's were; C is the last shift's only
** if a shift is left after, so with eight exactly C must be dead after. (A
** signed int's shift right, "cmp #$8000; ror a" eight times, has the same
** form with a sign extension after, but the S1 trial has none: not made.)
** Only where A is known 16 bits wide (AWidths): eight shifts of an 8-bit A
** leave it 0, which the swap doesn't.
*/
{
    unsigned Changes = 0;
    unsigned I = 0;
    unsigned char* M8 = AWidths (S);

    if (M8 == 0) {
        return 0;
    }
    while (I < CS_GetEntryCount (S)) {
        CodeEntry* E = CS_GetEntry (S, I);
        int Left = Is (E, "asl");
        unsigned N = ShiftRun (S, I, Left? "asl" : "lsr");
        CodeEntry* X;
        if (N < 8 || M8[I] || (N == 8 && !RegsDead (S, I + 8, R_C))) {
            ++I;
            continue;
        }
        X = NewCodeEntry (OP65_XBA, AM65_IMP, 0, 0, E->LI);
        CS_InsertEntry (S, X, I);
        CS_MoveLabels (S, E, X);
        CS_InsertEntry (S, NewCodeEntry (OP65_AND, AM65_IMM, Left? "$FF00" : "$00FF", 0, E->LI), I + 1);
        CS_DelEntries (S, I + 2, 8);
        /* the widths move with the entries: two in, eight out, all 16 bits */
        memmove (M8 + I + 2, M8 + I + 8, CS_GetEntryCount (S) - (I + 2));
        I += 2;
        ++Changes;
    }
    xfree (M8);
    return Changes;
}



static int CallTakesX (const CodeEntry* E)
/* For a JSL: true unless it calls a C function whose prototype, in scope
** here, passes nothing in X (spec/abi-65816.md section 3): no parameters, a
** variadic list (every argument on the stack), a first argument of 2 bytes
** or less, or one copied to the stack (a struct); and no result by a hidden
** address (in A and X). These are FirstInRegister's and HiddenRet's rules,
** by which the code generator made the call. A name not a C function's
** (_name), one the global symbols don't hold as a function by that name, or
** one with no prototype (f(), K&R), takes X.
*/
{
    SymEntry* Sym;
    FuncDesc* D;
    if (E->Arg == 0 || E->Arg[0] != '_' || E->Arg[1] == '_'               ||
        (Sym = FindGlobalSym (E->Arg + 1)) == 0 || !IsTypeFunc (Sym->Type) ||
        Sym->AsmName == 0 || strcmp (Sym->AsmName, E->Arg) != 0) {
        return 1;
    }
    D = GetFuncDesc (Sym->Type);
    if ((D->Flags & (FD_EMPTY | FD_OLDSTYLE)) != 0 || HiddenRet (Sym->Type)) {
        return 1;
    }
    return FirstInRegister (D) && SizeOf (D->SymTab->SymHead->Type) > 2;
}



static int RegsDeadAllBy (CodeSeg* S, unsigned I, unsigned Regs, int Calls)
/* RegsDeadAll; with Calls, a JSL the compiler made (not inline assembly's)
** to a C function (_name) writes X, which is scratch across a call (section
** 3), and reads it only as CallTakesX says
*/
{
    unsigned  Count = CS_GetEntryCount (S);
    unsigned* Seen = xmalloc (Count * sizeof (unsigned));
    unsigned* Work = xmalloc (2 * (Count + 1) * sizeof (unsigned));
    unsigned  Top = 0;
    int       Dead = 1;

    memset (Seen, 0, Count * sizeof (unsigned));
    Work[Top++] = I;
    Work[Top++] = Regs;
    while (Top > 0 && Dead) {
        unsigned R = Work[--Top];
        unsigned K = Work[--Top];
        while (R != 0) {
            CodeEntry* E;
            RegEffect  F;
            if (K >= Count) {
                Dead = 0;
                break;
            }
            if ((Seen[K] & R) == R) {
                break;
            }
            Seen[K] |= R;
            E = CS_GetEntry (S, K);
            if ((E->Info & (OF_CBRA | OF_UBRA)) != 0) {
                if (E->JumpTo == 0) {
                    Dead = 0;
                    break;
                }
                if ((E->Info & OF_CBRA) != 0) {
                    if ((BranchReads (E) & R) != 0) {
                        Dead = 0;
                        break;
                    }
                    if (Top + 2 > 2 * (Count + 1)) {
                        Dead = 0;
                        break;
                    }
                    Work[Top++] = CS_GetEntryIndex (S, E->JumpTo->Owner);
                    Work[Top++] = R;
                    ++K;
                } else {
                    K = CS_GetEntryIndex (S, E->JumpTo->Owner);
                }
                continue;
            }
            if ((R & R_A) == 0 && WidthOnly (E)) {
                ++K;
                continue;
            }
            F = Effect (E);
            if (Calls && Is (E, "jsl") && (E->Flags & CEF_ASMLINE) == 0 &&
                E->Arg != 0 && E->Arg[0] == '_' && E->Arg[1] != '_') {
                F.Writes |= R_X;
                if (!CallTakesX (E)) {
                    F.Reads &= ~R_X;
                }
            }
            if ((F.Reads & R) != 0) {
                Dead = 0;
                break;
            }
            if (Is (E, "rtl")) {
                break;                          /* the rest dead (RetReads) */
            }
            R &= ~F.Writes;
            if (R != 0 && F.Stop) {
                Dead = 0;
                break;
            }
            ++K;
        }
    }
    xfree (Work);
    xfree (Seen);
    return Dead;
}



static int RegsDeadAll (CodeSeg* S, unsigned I, unsigned Regs)
/* RegsDead, but following every branch and jump, loops too: an insn reached
** again with no register more than it was reached with before adds no path
** that reads one (a loop that never writes Y, nor reads it, leaves Y dead).
** Anything Effect doesn't know, an indirect jump or the end of the code ends
** it unproven, as in RegsDead.
*/
{
    return RegsDeadAllBy (S, I, Regs, 0);
}



static unsigned OptDeadBank (CodeSeg* S)
/* A pointer's bank loaded into X and not used (the large data model): what
** is left of g_getlocal's load of a pointer in r4-r7 (PromoteSlots) once
** RegTrack reads through the register in place:
**
**              lda     r4+2
**              tax
**              lda     [r4]            (or ldy #n; lda [r4],y, or other)
**
** Both go where A, X, N and Z are dead after the TAX, on every path, loops
** followed (RegsDeadAll). UnusedWrites leaves them where a scan of four jumps
** can't show it, or where X meets a call, which Effect counts as reading it:
** here a call to a C function reads X only if its prototype passes something
** in it, and writes X (CallTakesX). The TAX must have no label.
*/
{
    unsigned Changes = 0;
    unsigned I = 0;

    while (I + 2 < CS_GetEntryCount (S)) {
        CodeEntry* L = CS_GetEntry (S, I);
        CodeEntry* T = CS_GetEntry (S, I+1);
        if (Is (L, "lda") && (L->AM == AM65_ZP || L->AM == AM65_ABS) &&
            IsReg (L->Arg) && strcmp (L->Arg + 2, "+2") == 0          &&
            Is (T, "tax") && !CE_HasLabel (T)                         &&
            RegsDeadAllBy (S, I+2, R_A | R_X | R_NZ, 1)) {
            CS_DelEntry (S, I+1);
            CS_DelEntry (S, I);                 /* its labels onto the next */
            ++Changes;
        } else {
            ++I;
        }
    }
    return Changes;
}



static int RTNumber (const char* S, long* N);



static int SetsNZFromA (const CodeEntry* E)
/* True if E leaves N/Z set from the whole of A, which it writes (not XBA,
** whose N/Z are the low byte's)
*/
{
    return (Effect (E).Writes & (R_A | R_NZ)) == (R_A | R_NZ) && !Is (E, "xba") && !Effect (E).Stop;
}



static int LabelsFromWithin (CodeSeg* S, const CodeEntry* E, unsigned First, unsigned Last)
/* True if every label on E is reached only from entries First to Last */
{
    unsigned L, R;
    for (L = 0; L < CE_GetLabelCount (E); ++L) {
        CodeLabel* Lab = CE_GetLabel ((CodeEntry*) E, L);
        for (R = 0; R < CL_GetRefCount (Lab); ++R) {
            unsigned From = CS_GetEntryIndex (S, CL_GetRef (Lab, R));
            if (From < First || From > Last) {
                return 0;
            }
        }
    }
    return 1;
}



static int ReachedWithNZFromA (CodeSeg* S, unsigned I)
/* True if, on every path into entry I, the entry before set N/Z from A: the
** one before I if it falls through, and, for each label on I, the one before
** each jump to it (unconditional, without a label itself)
*/
{
    const CodeEntry* E = CS_GetEntry (S, I);
    unsigned L, R;
    if (I == 0) {
        return 0;
    }
    if ((CS_GetEntry (S, I - 1)->Info & OF_UBRA) == 0 && !SetsNZFromA (CS_GetEntry (S, I - 1))) {
        return 0;
    }
    for (L = 0; L < CE_GetLabelCount (E); ++L) {
        CodeLabel* Lab = CE_GetLabel ((CodeEntry*) E, L);
        for (R = 0; R < CL_GetRefCount (Lab); ++R) {
            CodeEntry* J = CL_GetRef (Lab, R);
            unsigned JI = CS_GetEntryIndex (S, J);
            if ((J->Info & OF_UBRA) == 0 || CE_HasLabel (J) || JI == 0 ||
                !SetsNZFromA (CS_GetEntry (S, JI - 1))) {
                return 0;
            }
        }
    }
    return 1;
}



static unsigned OptKeepTest (CodeSeg* S)
/* The r0 pointer stage, step 4 (plans/r0-pointer.md): a test kept across a
** deferred increment or decrement (expr.c's DoDeferred: "while (n--)",
** "if (*p++)"), its flags pushed and pulled:
**
**              lda     12,s            (N/Z set from A)
**              ora     14,s
**              php                     tay
**              (the decrement)         (the same, its n,s one less)
**              plp                     tya
**              bne     L               (or beq, bmi, bpl)
**
** Y keeps A, and TYA sets N/Z from it again (4 cycles, not 7). Only if:
** - on every path into the PHP, N/Z were set from A by the insn before it;
** - the insns between are ones Effect knows, none touching Y or the stack
**   pointer (no push, pull, call, TCS, REP), no n,s operand but a number
**   above 1 (1,s is P's byte), and their labels are reached from among them;
** - the PLP is followed by a branch on Z or N, and A, Y and C (the PLP gave
**   them as before the PHP, but for A) are dead after it on both paths, loops
**   followed (RegsDeadAll: a counting loop doesn't touch Y at all). V
**   isn't followed: it is read only by the BVC straight after a comparison's
**   own SBC, never across a template.
** - A is known 16 bits wide (AWidths) at the PHP: TAY and TYA then move all of
**   it. (The insns between can't change it: SEP is one Effect doesn't know.)
*/
{
    unsigned Changes = 0;
    unsigned I = 0;
    unsigned char* M8 = AWidths (S);

    if (M8 == 0) {
        return 0;
    }
    while (I < CS_GetEntryCount (S)) {
        CodeEntry* P = CS_GetEntry (S, I);
        CodeEntry* B;
        unsigned J, K;
        int Ok = 1;

        if (!Is (P, "php") || M8[I] || !ReachedWithNZFromA (S, I)) {
            ++I;
            continue;
        }
        /* The insns between, to the PLP */
        for (J = I + 1; J < CS_GetEntryCount (S); ++J) {
            CodeEntry* E = CS_GetEntry (S, J);
            RegEffect R;
            long N;
            if (Is (E, "plp")) {
                break;
            }
            if ((E->Info & OF_CBRA) != 0) {
                /* a branch: its target checked once the PLP is found */
                if (E->JumpTo == 0) {
                    Ok = 0;
                    break;
                }
                continue;
            }
            R = Effect (E);
            if (R.Stop || Is (E, "jsl") || Is (E, "rtl") || Is (E, "rep") ||
                Is (E, "pha") || Is (E, "phx") || Is (E, "phy") || Is (E, "pla") ||
                Is (E, "plx") || Is (E, "ply") || Is (E, "php") || Is (E, "pea") ||
                Is (E, "phb") || Is (E, "phd") || Is (E, "phk") || Is (E, "plb") ||
                Is (E, "pld") || Is (E, "tcs") || Is (E, "tsc") ||
                ((R.Reads | R.Writes) & R_Y) != 0 || E->AM == AM65_SR_INDY ||
                (E->AM == AM65_SR && (!RTNumber (E->Arg, &N) || N < 2 || N > 256))) {
                Ok = 0;
                break;
            }
        }
        if (!Ok || J + 1 >= CS_GetEntryCount (S)) {
            ++I;
            continue;
        }
        /* Branches between stay between, and labels between (and the PLP's)
        ** are reached from between
        */
        for (K = I + 1; K < J && Ok; ++K) {
            CodeEntry* E = CS_GetEntry (S, K);
            Ok = LabelsFromWithin (S, E, I + 1, J - 1);
            if (Ok && (E->Info & OF_CBRA) != 0) {
                unsigned T = CS_GetEntryIndex (S, E->JumpTo->Owner);
                Ok = T > I && T <= J;
            }
        }
        B = CS_GetEntry (S, J + 1);
        if (!Ok || !LabelsFromWithin (S, CS_GetEntry (S, J), I + 1, J - 1) ||
            (B->Info & OF_CBRA) == 0 || B->JumpTo == 0 || CE_HasLabel (B) ||
            BranchReads (B) != R_NZ || !RegsDeadAll (S, J + 1, R_A | R_Y | R_C)) {
            ++I;
            continue;
        }

        /* php to tay, plp to tya, the n,s between one less */
        for (K = I + 1; K < J; ++K) {
            CodeEntry* E = CS_GetEntry (S, K);
            long N;
            if (E->AM == AM65_SR && RTNumber (E->Arg, &N)) {
                char Buf[32];
                snprintf (Buf, sizeof (Buf), "%d", (int) N - 1);
                CE_SetArg (E, Buf);
            }
        }
        {
            CodeEntry* T = NewCodeEntry (OP65_TAY, AM65_IMP, 0, 0, P->LI);
            CodeEntry* L = CS_GetEntry (S, J);
            CodeEntry* U = NewCodeEntry (OP65_TYA, AM65_IMP, 0, 0, L->LI);
            CS_InsertEntry (S, T, I + 1);
            CS_MoveLabels (S, P, T);
            CS_DelEntry (S, I);
            CS_InsertEntry (S, U, J + 1);
            CS_MoveLabels (S, L, U);
            CS_DelEntry (S, J);
        }
        ++Changes;
        ++I;
    }
    xfree (M8);
    return Changes;
}



static int PushBytes (const CodeEntry* E)
/* The bytes a push (above 0) or a pull (below 0) moves S by, else 0, with A,
** X and Y 16 bits wide (OptUnreadPush's only caller sees to it)
*/
{
    if (Is (E, "pha") || Is (E, "phx") || Is (E, "phy") || Is (E, "pea") || Is (E, "phd")) {
        return 2;
    }
    if (Is (E, "php") || Is (E, "phb") || Is (E, "phk")) {
        return 1;
    }
    if (Is (E, "pla") || Is (E, "plx") || Is (E, "ply") || Is (E, "pld")) {
        return -2;
    }
    if (Is (E, "plp") || Is (E, "plb")) {
        return -1;
    }
    return 0;
}



static unsigned OptUnreadPush (CodeSeg* S, int Promoted)
/* A word pushed and pulled again unread (a long pushed for an operation that
** reads only its low word, the high word pulled into X and dropped):
**
**              phx                     (the push goes)
**              pha                     pha
**              lda     18,s            lda     16,s
**              eor     1,s             eor     1,s
**              plx                     plx
**              plx                     (the pull goes)
**
** Between the push (PHA, PHX or PHY) and the pull that takes its word back
** (PLA, PLX or PLY): no label, branch, call or return, nothing Effect doesn't
** know, nor TSC or TCS, and no n,s or (n,s),y operand touching the word; those
** above it are made two less. The pull's register and N/Z must be dead after
** it: they keep what they held before it. Or, after PromoteSlots (Promoted),
** where the pull takes the word back into the register that pushed it,
** unchanged between, only N/Z must be dead: the register holds the word
** already (oocc#8, F3: "pha; pla" in a signed compare, once RegTrack has
** read the right operand in place and taken out its load and store into r0,
** "lda r4; pha; pla; sec; sbc r4+2", 9 cycles a pass). Not before it: a push
** and pull gone changes the stack words PromoteSlots weighs, and it can then
** choose worse (a loop's counter left on the stack, OOCLib's strrchr).
** All of it with A 16 bits wide (AWidths): an 8-bit PHA or PLA (a char local
** given its value, "sep #$20; pha; rep #$20") moves S by one byte, and no REP
** or SEP between. X and Y are always 16 bits wide in the compiler's code.
*/
{
    unsigned Changes = 0;
    unsigned I = 0;
    unsigned char* M8 = AWidths (S);

    if (M8 == 0) {
        return 0;
    }
    while (I < CS_GetEntryCount (S)) {
        CodeEntry* P = CS_GetEntry (S, I);
        unsigned   K;
        int        Depth = 0;
        int        Found = 0;

        if ((!Is (P, "pha") && !Is (P, "phx") && !Is (P, "phy")) || M8[I]) {
            ++I;
            continue;
        }
        for (K = I + 1; K < CS_GetEntryCount (S); ++K) {
            CodeEntry* E = CS_GetEntry (S, K);
            RegEffect  R = Effect (E);
            int        B = PushBytes (E);
            long       N;
            if (CE_HasLabel (E) || (E->Info & (OF_CBRA | OF_UBRA)) != 0 || R.Stop ||
                Is (E, "jsl") || Is (E, "rtl") || Is (E, "tsc") || Is (E, "tcs") ||
                Is (E, "rep") || Is (E, "sep") || M8[K]) {
                break;
            }
            if (B < 0 && Depth == 0) {
                Found = B == -2 && !Is (E, "pld");
                break;
            }
            if (E->AM == AM65_SR || E->AM == AM65_SR_INDY) {
                if (!RTNumber (E->Arg, &N) || (N <= Depth + 2 && N + 1 >= Depth + 1)) {
                    break;
                }
            }
            Depth += B;
            if (Depth < 0) {
                break;
            }
        }
        if (!Found) {
            ++I;
            continue;
        }
        {
            CodeEntry* Q = CS_GetEntry (S, K);
            unsigned Reg = Is (Q, "pla")? R_A : (Is (Q, "plx")? R_X : R_Y);
            unsigned Pushed = Is (P, "pha")? R_A : (Is (P, "phx")? R_X : R_Y);
            unsigned Dead = Reg | R_NZ;
            unsigned J;
            if (Promoted && Reg == Pushed) {
                /* the same register: kept if nothing between writes it */
                for (J = I + 1; J < K && (Effect (CS_GetEntry (S, J)).Writes & Reg) == 0; ++J) {
                }
                if (J == K) {
                    Dead = R_NZ;
                }
            }
            if (!RegsDead (S, K + 1, Dead)) {
                ++I;
                continue;
            }
            Depth = 0;
            for (J = I + 1; J < K; ++J) {
                CodeEntry* E = CS_GetEntry (S, J);
                long N;
                if ((E->AM == AM65_SR || E->AM == AM65_SR_INDY) && RTNumber (E->Arg, &N) && N > Depth + 2) {
                    char Buf[32];
                    snprintf (Buf, sizeof (Buf), "%d", (int) N - 2);
                    CE_SetArg (E, Buf);
                }
                Depth += PushBytes (E);
            }
            /* the widths move with the entries (all 16 bits from I to K) */
            memmove (M8 + K, M8 + K + 1, CS_GetEntryCount (S) - K - 1);
            CS_DelEntry (S, K);
            if (CE_HasLabel (P)) {
                CS_MoveLabels (S, P, CS_GetEntry (S, I + 1));
            }
            memmove (M8 + I, M8 + I + 1, CS_GetEntryCount (S) - I - 1);
            CS_DelEntry (S, I);
            ++Changes;
        }
    }
    xfree (M8);
    return Changes;
}



/*****************************************************************************/
/*                What the registers hold (the r0 pointer stage)             */
/*****************************************************************************/



/* plans/r0-pointer.md, step 1: a value number for each word the code holds,
** so that a load or store of a value already where it goes can go. The words
** followed: A, X and Y; the direct page's pseudo-registers (r0-r7, a word at
** each byte offset); and the stack's slots, keyed by their offset from S less
** the bytes pushed since the key's base (a push or pull moves every n,s, not
** the key). Two words with the same number hold the same 16 bits.
**
** A load gives its register the number the word loaded has (a new one if it
** has none, which the word then has too); a store gives the word its
** register's; a push writes the slot it makes, a pull reads its slot and
** forgets it (below S, an interrupt may change it). Whatever else writes a
** register gives it a new number. Forgotten:
** - a word written in any other way (inc, asl ... on a pseudo-register), and
**   the words a store overlaps;
** - every stack slot and pseudo-register, at a store to anything else: through
**   a pointer ([r0],y, (r0),y, (n,s),y, a:$n,y, f:), to a static, or to a
**   direct page address by number, as any of these may reach them (a
**   parameter whose address was taken);
** - every stack slot at TCS (the key's base is then made anew);
** - everything at a label (a join), a call, a jump or return, and anything not
**   known here (Effect's Stop: SEP but #$20, block moves, BIT, ...).
** A (as C, 16 bits) gets a new number at every write while SEP #$20 has made
** it 8 bits, and a store of it then writes a byte; nothing goes there.
**
** A function is left as it is if it holds a SEP or REP other than #$20 (#$30
** for REP), an XCE, a PHP while A is 8 bits, or a label, branch or jump while A
** is 8 bits: inline assembly whose widths the numbers wouldn't follow.
**
** What goes (none while A is 8 bits, nor with a label on it):
** - a store (STA, STX, STY, STZ) to a pseudo-register or stack slot that holds
**   its value already: it writes what is there;
** - a load (from a constant, a stack slot or a pseudo-register) or a transfer
**   whose register holds the value already, if N/Z are dead after it.
** OptUnusedWrites then removes the loads made dead.
*/

#define RT_DPWORDS      32      /* r0-r7, a word at each byte */
#define RT_SLOTS        64
#define RT_IMMS         32

typedef struct {
    int      Key;
    unsigned VN;
} RTSlot;

typedef struct {
    unsigned A, X, Y;                   /* 0: not known */
    unsigned DP[RT_DPWORDS];
    RTSlot   Slot[RT_SLOTS];
    unsigned Slots;
    int      Pushed;                    /* bytes pushed since the keys' base */
    int      M8;                        /* A is 8 bits */
    unsigned Next;                      /* the next new number */
    char     Imm[RT_IMMS][32];          /* the constants seen, numbered */
    unsigned ImmVN[RT_IMMS];
    unsigned Imms;
} RTState;



static unsigned RTNew (RTState* T)
/* A new value number */
{
    return T->Next++;
}



static void RTForgetMem (RTState* T)
/* Every stack slot and pseudo-register forgotten */
{
    memset (T->DP, 0, sizeof (T->DP));
    T->Slots = 0;
}



static void RTForgetAll (RTState* T)
/* Everything forgotten */
{
    T->A = T->X = T->Y = 0;
    RTForgetMem (T);
    T->Pushed = 0;
    T->M8 = 0;
}



static unsigned RTConst (RTState* T, const char* Buf)
/* The number of the constant Buf, the same for the same text */
{
    unsigned I;
    if (strlen (Buf) >= sizeof (T->Imm[0])) {
        return RTNew (T);
    }
    for (I = 0; I < T->Imms; ++I) {
        if (strcmp (T->Imm[I], Buf) == 0) {
            return T->ImmVN[I];
        }
    }
    if (T->Imms == RT_IMMS) {
        return RTNew (T);
    }
    strcpy (T->Imm[T->Imms], Buf);
    T->ImmVN[T->Imms] = RTNew (T);
    return T->ImmVN[T->Imms++];
}



static unsigned RTImm (RTState* T, const CodeEntry* E)
/* The number of E's immediate operand: a number by its 16 bits, else by its
** text (a symbol's address, the same at link time)
*/
{
    char Buf[32];
    if (CE_IsConstImm (E)) {
        snprintf (Buf, sizeof (Buf), "$%04lX", E->Num & 0xFFFFUL);
        return RTConst (T, Buf);
    }
    return RTConst (T, E->Arg);
}



static int RTNumber (const char* S, long* N)
/* True if S is a whole number, decimal or $hex, put in *N */
{
    char* End;
    if (*S == '$') {
        *N = strtol (S + 1, &End, 16);
    } else {
        *N = strtol (S, &End, 10);
    }
    return End != S && *End == '\0' && (*S != '$' || End != S + 1);
}



static int RTWhere (const CodeEntry* E, int* IsDP, int* Key, const RTState* T)
/* True if E's operand is a pseudo-register's byte (*IsDP, *Key its offset)
** or a stack slot (*Key its key)
*/
{
    long N;
    if ((E->AM == AM65_ZP || E->AM == AM65_ABS) && IsReg (E->Arg)) {
        N = 0;
        if (E->Arg[2] == '+' && !RTNumber (E->Arg + 3, &N)) {
            return 0;
        }
        *Key = (E->Arg[1] - '0') * 4 + (int) N;
        *IsDP = 1;
        return *Key >= 0 && *Key < RT_DPWORDS;
    }
    if (E->AM == AM65_SR && RTNumber (E->Arg, &N) && N >= 0 && N <= 255) {
        *Key = (int) N - T->Pushed;
        *IsDP = 0;
        return 1;
    }
    return 0;
}



static unsigned* RTSlotAt (RTState* T, int Key)
/* The number of the stack word at Key, or 0 if none is kept */
{
    unsigned I;
    for (I = 0; I < T->Slots; ++I) {
        if (T->Slot[I].Key == Key) {
            return &T->Slot[I].VN;
        }
    }
    return 0;
}



static unsigned RTGet (RTState* T, int IsDP, int Key)
/* The word's number, a new one given to it if it has none */
{
    if (IsDP) {
        if (T->DP[Key] == 0) {
            T->DP[Key] = RTNew (T);
        }
        return T->DP[Key];
    } else {
        unsigned* V = RTSlotAt (T, Key);
        if (V) {
            return *V;
        }
        if (T->Slots == RT_SLOTS) {
            return RTNew (T);           /* not kept: never matches */
        }
        T->Slot[T->Slots].Key = Key;
        T->Slot[T->Slots].VN  = RTNew (T);
        return T->Slot[T->Slots++].VN;
    }
}



static unsigned RTPeek (const RTState* T, int IsDP, int Key)
/* The word's number, 0 if it has none */
{
    unsigned I;
    if (IsDP) {
        return T->DP[Key];
    }
    for (I = 0; I < T->Slots; ++I) {
        if (T->Slot[I].Key == Key) {
            return T->Slot[I].VN;
        }
    }
    return 0;
}



static void RTWrite (RTState* T, int IsDP, int Key, unsigned Bytes, unsigned VN)
/* Bytes (1 or 2) written at Key: the words they overlap forgotten, then, for
** a word written whole with a known number, the word given it
*/
{
    int K;
    for (K = Key - 1; K < Key + (int) Bytes; ++K) {
        if (IsDP) {
            if (K >= 0 && K < RT_DPWORDS) {
                T->DP[K] = 0;
            }
        } else {
            unsigned I = 0;
            while (I < T->Slots) {
                if (T->Slot[I].Key == K) {
                    T->Slot[I] = T->Slot[--T->Slots];
                } else {
                    ++I;
                }
            }
        }
    }
    if (Bytes == 2 && VN != 0) {
        if (IsDP) {
            T->DP[Key] = VN;
        } else if (T->Slots < RT_SLOTS) {
            T->Slot[T->Slots].Key = Key;
            T->Slot[T->Slots++].VN = VN;
        }
    }
}



static unsigned RTSource (RTState* T, const CodeEntry* E)
/* The number of what a load E reads: its constant, slot or pseudo-register's,
** else new
*/
{
    int IsDP, Key;
    if (E->AM == AM65_IMM) {
        return RTImm (T, E);
    }
    if (RTWhere (E, &IsDP, &Key, T)) {
        return RTGet (T, IsDP, Key);
    }
    return RTNew (T);
}



static unsigned* RTReg (RTState* T, char R)
/* A, X or Y's number */
{
    return R == 'a'? &T->A : (R == 'x'? &T->X : &T->Y);
}



static int RegByte (const char* Arg);
/* See below */

static CodeEntry* DPEntry (opc_t OPC, am_t AM, int Byte, CodeEntry* Like);
/* See below */



static int RTFollows (CodeSeg* S)
/* True if S's widths are the compiler's: see OptRegTrack */
{
    unsigned I;
    int M8 = 0;
    for (I = 0; I < CS_GetEntryCount (S); ++I) {
        const CodeEntry* E = CS_GetEntry (S, I);
        if (Is (E, "sep") || Is (E, "rep")) {
            if (E->AM != AM65_IMM || !CE_IsConstImm (E)) {
                return 0;
            }
            if (Is (E, "sep")) {
                if (E->Num != 0x20) {
                    return 0;
                }
                M8 = 1;
            } else {
                if (E->Num != 0x20 && E->Num != 0x30) {
                    return 0;
                }
                M8 = 0;
            }
        } else if (Is (E, "xce")) {
            return 0;
        } else if (M8 && (Is (E, "php") || CE_HasLabel (E) || E->JumpTo != 0 ||
                          (E->Info & (OF_CBRA | OF_UBRA)) != 0)) {
            return 0;
        }
    }
    return 1;
}



static int AWInStretch (CodeSeg* S, const unsigned* Stretch, unsigned Count, unsigned I, const CodeEntry* X)
/* True if X is in I's 8-bit stretch (Stretch[I] not 0): looked for among the
** stretch's own entries, not by CS_GetEntryIndex, a search of the whole
** function, which AWidths asked for every branch and took compare-rev12.c
** and compare-rev31.c past 40,000 million cycles of CC65.816 at -O (oocc#212)
*/
{
    unsigned J = I;
    while (J > 0 && Stretch[J - 1] == Stretch[I]) {
        --J;
    }
    for (; J < Count && Stretch[J] == Stretch[I]; ++J) {
        if (CS_GetEntry (S, J) == X) {
            return 1;
        }
    }
    return 0;
}



static unsigned char* AWidths (CodeSeg* S)
/* For each entry of S, 1 if A is 8 bits wide as it runs, else 0 (xmalloc'd),
** or 0 (no array) if that isn't known. A is 16 bits wide at a function's
** start; SEP #$20 makes it 8 bits, REP #$20 or #$30 16 again. An 8-bit
** stretch, from a SEP to the next REP, may hold a loop (codegen's copy of an
** initialiser, "sep #$20; L: lda ...,y; sta (r0),y; dey; bpl L; rep #$20"),
** if every branch in it goes to a label in it, and every reference to a label
** in it is from it; and no branch from a 16-bit entry goes to an 8-bit one.
** Then reading the entries in order gives every path's width (each entry's
** as it starts). Unknown: any
** other SEP or REP, XCE, a PHP, PLP, call or return while A is 8 bits wide.
*/
{
    unsigned Count = CS_GetEntryCount (S);
    unsigned char* M8 = xmalloc (Count + 1);
    unsigned* Stretch = xmalloc ((Count + 1) * sizeof (unsigned));
    unsigned I;
    unsigned Cur = 0;
    unsigned Next = 0;
    int Ok = 1;

    for (I = 0; I < Count && Ok; ++I) {
        CodeEntry* E = CS_GetEntry (S, I);
        /* the width as the entry starts: a SEP's is 16 bits (a label on it
        ** is reached from 16-bit code), a REP's its stretch's 8
        */
        M8[I] = (unsigned char) (Cur != 0);
        Stretch[I] = Cur;
        if (Is (E, "sep") || Is (E, "rep")) {
            if (E->AM != AM65_IMM || !CE_IsConstImm (E)) {
                Ok = 0;
            } else if (Is (E, "sep")) {
                if (E->Num != 0x20 || Cur != 0) {
                    Ok = 0;
                }
                Cur = ++Next;
            } else {
                if (E->Num != 0x20 && E->Num != 0x30) {
                    Ok = 0;
                }
                Cur = 0;
            }
        } else if (Is (E, "xce") ||
                   (Cur != 0 && (Is (E, "php") || Is (E, "plp") || Is (E, "jsl") ||
                                 Is (E, "rtl") || Is (E, "rts") || Is (E, "rti")))) {
            Ok = 0;
        }
    }
    for (I = 0; I < Count && Ok; ++I) {
        CodeEntry* E = CS_GetEntry (S, I);
        unsigned L, R;
        /* Only the 8-bit stretches' entries are looked at. A branch from
        ** 16-bit code into a stretch is found from its target's side: every
        ** entry with a JumpTo is in its label's reference list (CL_AddRef,
        ** NewCodeEntry), so the label's check below sees it come from
        ** outside the stretch
        */
        if (Stretch[I] == 0) {
            continue;
        }
        if ((E->Info & (OF_CBRA | OF_UBRA)) != 0 || E->JumpTo != 0) {
            Ok = E->JumpTo != 0 && AWInStretch (S, Stretch, Count, I, E->JumpTo->Owner);
        }
        for (L = 0; L < CE_GetLabelCount (E) && Ok; ++L) {
            CodeLabel* Lab = CE_GetLabel (E, L);
            for (R = 0; R < CL_GetRefCount (Lab) && Ok; ++R) {
                Ok = AWInStretch (S, Stretch, Count, I, CL_GetRef (Lab, R));
            }
        }
    }
    xfree (Stretch);
    if (!Ok) {
        xfree (M8);
        return 0;
    }
    return M8;
}



static int RTByteSame (const RTState* T, int B, int C)
/* True if the direct page's bytes B and C are known to hold the same: the
** words at them the same, or the words ending at them
*/
{
    if (B == C) {
        return 1;
    }
    if (B >= 0 && C >= 0 && B < RT_DPWORDS && C < RT_DPWORDS && T->DP[B] != 0 && T->DP[B] == T->DP[C]) {
        return 1;
    }
    return B >= 1 && C >= 1 && B <= RT_DPWORDS && C <= RT_DPWORDS &&
           T->DP[B - 1] != 0 && T->DP[B - 1] == T->DP[C - 1];
}



static unsigned OptRegTrack (CodeSeg* S)
/* See above */
{
    unsigned Changes = 0;
    unsigned I = 0;
    RTState  T;

    if (!RTFollows (S)) {
        return 0;
    }
    memset (&T, 0, sizeof (T));
    T.Next = 1;

    while (I < CS_GetEntryCount (S)) {
        CodeEntry* E = CS_GetEntry (S, I);
        RegEffect  R;
        int        IsDP, Key;
        const char* M = GetOPCDesc (E->OPC)->Mnemo;

        if (CE_HasLabel (E)) {
            RTForgetAll (&T);
        }

        /* InPlace (plans/r0-loop.md): a pointer through r0-r3 that holds
        ** what one of r4-r7 holds (PromoteSlots's, copied) is used there;
        ** DeadScratch then removes the copy
        */
        if (HighRegs && (E->AM == AM65_ZP_IND || E->AM == AM65_ZP_INDY ||
                             E->AM == AM65_ZP_INDL || E->AM == AM65_ZP_INDLY) &&
            StepOn ("InPlace")) {
            int B = RegByte (E->Arg);
            int Long = E->AM == AM65_ZP_INDL || E->AM == AM65_ZP_INDLY;
            int Rb;
            if (B >= 0 && B + 4 <= 16 && T.DP[B] != 0 && (!Long || T.DP[B + 2] != 0)) {
                for (Rb = 16; Rb < RT_DPWORDS; Rb += 4) {
                    if (T.DP[Rb] == T.DP[B] && (!Long || T.DP[Rb + 2] == T.DP[B + 2])) {
                        char Buf[8];
                        snprintf (Buf, sizeof (Buf), "r%d", Rb / 4);
                        CE_SetArg (E, Buf);
                        ++Changes;
                        break;
                    }
                }
            }
        }

        /* DPBytes (plans/r0-loop.md): a read of r0-r3 whose bytes are bytes
        ** of r4-r7 (a promoted long copied into r1 for its bytes, "crc >> 8")
        ** reads them there; with "and #$00FF" after a 16-bit LDA, only its
        ** low byte must be. DeadScratch then removes the copy.
        */
        if (HighRegs && (E->AM == AM65_ZP || E->AM == AM65_ABS) &&
            (Is (E, "lda") || Is (E, "ldx") || Is (E, "ldy") || Is (E, "adc") ||
             Is (E, "sbc") || Is (E, "and") || Is (E, "ora") || Is (E, "eor") ||
             Is (E, "cmp") || Is (E, "cpx") || Is (E, "cpy")) &&
            StepOn ("DPBytes")) {
            int B = RegByte (E->Arg);
            int Wd = 2;
            int Rb, K2;
            CodeEntry* N = I + 1 < CS_GetEntryCount (S)? CS_GetEntry (S, I + 1) : 0;
            if (T.M8 && !Is (E, "ldx") && !Is (E, "ldy") && !Is (E, "cpx") && !Is (E, "cpy")) {
                Wd = 1;                         /* A's, 8 bits wide */
            } else if (Is (E, "lda") && !T.M8 && N != 0 && Is (N, "and") && CE_IsKnownImm (N, 0xFF) &&
                       !CE_HasLabel (N)) {
                Wd = 1;
            }
            if (B >= 0 && B + Wd <= 16) {
                for (Rb = 16; Rb + 1 < RT_DPWORDS; ++Rb) {
                    for (K2 = 0; K2 < Wd && RTByteSame (&T, B + K2, Rb + K2); ++K2) {
                    }
                    if (K2 == Wd) {
                        char Buf[8];
                        snprintf (Buf, sizeof (Buf), (Rb & 3) == 0? "r%d" : "r%d+%d", Rb / 4, Rb & 3);
                        CE_SetArg (E, Buf);
                        ++Changes;
                        break;
                    }
                }
            }
        }

        /* SlotForward (plans/r0-loop.md): a read of a stack slot that holds
        ** what a word of r4-r7 holds (a promoted value pushed) reads it
        ** there; UnreadPush may then remove the push
        */
        if (HighRegs && (E->AM == AM65_SR || E->AM == AM65_SR_INDY) &&
            !Is (E, "sta") && StepOn ("SlotForward") &&
            RTWhere (E, &IsDP, &Key, &T)) {
            unsigned VN = RTPeek (&T, 0, Key);
            int Rb;
            for (Rb = 16; VN != 0 && Rb + 1 < RT_DPWORDS; ++Rb) {
                if (T.DP[Rb] == VN) {
                    CodeEntry* N = DPEntry (E->OPC, E->AM == AM65_SR_INDY? AM65_ZP_INDY : AM65_ABS, Rb, E);
                    CS_InsertEntry (S, N, I + 1);
                    CS_MoveLabels (S, E, N);
                    CS_DelEntry (S, I);
                    ++Changes;
                    break;
                }
            }
            if (VN != 0 && Rb + 1 < RT_DPWORDS) {
                continue;                       /* the new insn, from the top */
            }
        }

        /* Stores: what goes, then the word written */
        if (Is (E, "sta") || Is (E, "stx") || Is (E, "sty") || Is (E, "stz")) {
            int Byte = T.M8 && (M[2] == 'a' || M[2] == 'z');
            unsigned VN = 0;
            if (Byte) {
                /* a byte: the word it is part of forgotten */
            } else if (M[2] == 'z') {
                VN = RTConst (&T, "$0000");
            } else {
                unsigned* Reg = RTReg (&T, M[2]);
                if (*Reg == 0) {
                    *Reg = RTNew (&T);          /* what it holds, named */
                }
                VN = *Reg;
            }
            if (RTWhere (E, &IsDP, &Key, &T)) {
                if (VN != 0 && !CE_HasLabel (E) && RTPeek (&T, IsDP, Key) == VN) {
                    CS_DelEntry (S, I);
                    ++Changes;
                    continue;
                }
                RTWrite (&T, IsDP, Key, Byte? 1 : 2, VN);
            } else {
                RTForgetMem (&T);
            }
            ++I;
            continue;
        }

        /* Loads */
        if ((Is (E, "lda") || Is (E, "ldx") || Is (E, "ldy")) &&
            (E->AM == AM65_IMM || E->AM == AM65_SR || E->AM == AM65_ZP || E->AM == AM65_ABS)) {
            unsigned* Reg = RTReg (&T, M[2]);
            if (M[2] == 'a' && T.M8) {
                *Reg = RTNew (&T);
            } else {
                unsigned VN = RTSource (&T, E);
                if (!T.M8 && *Reg == VN && !CE_HasLabel (E) && RegsDead (S, I + 1, R_NZ)) {
                    CS_DelEntry (S, I);
                    ++Changes;
                    continue;
                }
                *Reg = VN;
            }
            ++I;
            continue;
        }

        /* Transfers between A, X and Y (16 bits, or into X or Y from C) */
        if (strlen (M) == 3 && M[0] == 't' && strchr ("axy", M[1]) && strchr ("axy", M[2]) &&
            M[1] != M[2]) {
            unsigned* From = RTReg (&T, M[1]);
            unsigned* To   = RTReg (&T, M[2]);
            if (T.M8 && M[2] == 'a') {
                *To = RTNew (&T);
            } else if (!T.M8 && *From != 0 && *To == *From && !CE_HasLabel (E) &&
                       RegsDead (S, I + 1, R_NZ)) {
                CS_DelEntry (S, I);
                ++Changes;
                continue;
            } else {
                *To = *From != 0? *From : RTNew (&T);
                if (*From == 0) {
                    *From = *To;
                }
            }
            ++I;
            continue;
        }

        /* Pushes and pulls */
        if (Is (E, "pha") || Is (E, "phx") || Is (E, "phy") || Is (E, "pea") || Is (E, "php") ||
            Is (E, "phb") || Is (E, "phk") || Is (E, "phd")) {
            unsigned Bytes = (Is (E, "php") || Is (E, "phb") || Is (E, "phk") ||
                              (Is (E, "pha") && T.M8))? 1 : 2;
            unsigned VN = 0;
            if ((Is (E, "pha") && !T.M8) || Is (E, "phx") || Is (E, "phy")) {
                unsigned* Reg = RTReg (&T, M[2]);
                if (*Reg == 0) {
                    *Reg = RTNew (&T);
                }
                VN = *Reg;
            }
            T.Pushed += Bytes;
            RTWrite (&T, 0, 1 - T.Pushed, Bytes, VN);
            ++I;
            continue;
        }
        if (Is (E, "pla") || Is (E, "plx") || Is (E, "ply") || Is (E, "plp")) {
            unsigned Bytes = (Is (E, "plp") || (Is (E, "pla") && T.M8))? 1 : 2;
            if (Bytes == 2) {
                *RTReg (&T, M[2]) = RTGet (&T, 0, 1 - T.Pushed);
            } else if (Is (E, "pla")) {
                T.A = RTNew (&T);
            }
            RTWrite (&T, 0, 1 - T.Pushed, Bytes, 0);
            T.Pushed -= Bytes;
            ++I;
            continue;
        }

        /* Widths */
        if (Is (E, "sep")) {
            T.M8 = 1;
            ++I;
            continue;
        }
        if (Is (E, "rep")) {
            T.M8 = 0;
            T.A = RTNew (&T);
            ++I;
            continue;
        }
        if (Is (E, "tcd") || Is (E, "pld") || Is (E, "plb")) {
            /* D or DBR anew */
            RTForgetAll (&T);
            ++I;
            continue;
        }
        if (Is (E, "tcs")) {
            /* S anew: the slots' keys from here */
            T.Slots = 0;
            T.Pushed = 0;
            ++I;
            continue;
        }

        /* Branches: a conditional one goes on (its target has a label);
        ** anything after a jump is reached by a label or not at all
        */
        if ((E->Info & OF_CBRA) != 0 && E->JumpTo != 0) {
            ++I;
            continue;
        }
        R = Effect (E);
        if (R.Stop || Is (E, "jsl") || Is (E, "rtl") || (E->Info & OF_UBRA) != 0) {
            RTForgetAll (&T);
            ++I;
            continue;
        }

        /* A write to memory other than by a store: inc, dec, a shift */
        if (E->AM != AM65_ACC && E->AM != AM65_IMP &&
            (Is (E, "inc") || Is (E, "dec") || Is (E, "asl") || Is (E, "lsr") ||
             Is (E, "rol") || Is (E, "ror"))) {
            if (RTWhere (E, &IsDP, &Key, &T)) {
                RTWrite (&T, IsDP, Key, T.M8? 1 : 2, 0);
            } else {
                RTForgetMem (&T);
            }
        }

        /* Any register written, new */
        if (R.Writes & R_A) {
            T.A = RTNew (&T);
        }
        if (R.Writes & R_X) {
            T.X = RTNew (&T);
        }
        if (R.Writes & R_Y) {
            T.Y = RTNew (&T);
        }
        ++I;
    }
    return Changes;
}


/*****************************************************************************/
/*           Values kept in r4-r7 (the r0 stage, step 3: plans/r0-loop.md)   */
/*****************************************************************************/



/* PromoteSlots: a stack slot's word moved into the direct page for the whole
** function. A word on the stack (a local's, an argument's, a temporary's) is
** memory only the function's own n,s operands reach, when nothing else does:
** no address of the stack is made (TSC, but for a move of S), and no callee
** reads it as an argument. Moving it is then a renaming of two bytes, and the
** code reads and writes r4-r7 (spec/abi-65816.md section 5: callee-saved)
** in place of the stack:
**
**      lda     14,s            lda     r5              (5 cycles to 4)
**      (14,s),y                (r5),y
**
** and a pointer in r4-r7 is used where it is, in place of its copy into r0
** (RegTrack, then DeadScratch). The function saves each word it uses at its
** entry ("ldy r4; phy") and puts it back before each RTL ("ply; sty r4"), so
** an argument's n,s is that much further (what is pushed after them is where
** it was from S), and an argument moved is copied in at the entry.
**
** The slots are found from the code alone. Each n,s operand is a key, its
** offset less the bytes pushed since the function's entry (the keys from 4 up
** are the stacked arguments; 1-3 the return address); the depth at each insn
** is known from its pushes, pulls and moves of S ("tsc; sec; sbc #n; tcs" and
** "tsc; clc; adc #n; tcs"), the same on every path into it. Operands' bytes
** that overlap are one slot; a slot of exactly two bytes is a word that may
** move. A push of a register into a word (PHA, PHX, PHY, as a local's
** initial value is made) is followed by a store of it to the word's place;
** a pull from one (PLA, PLX, PLY) by a load from it; a PEA by STZ, or LDY
** and STY where Y and N/Z are dead. A word is not moved if any other push or
** pull (PHP, PLP) touches it, a push or pull covers it
** only in part, or a call's arguments (the bytes popped straight after its
** JSL) or the return address include it.
**
** Moved: the words used in a loop (an insn between a backward branch or jump
** and its target), most used first, weighed by their loops' kinds (oocc#101,
** SPLoopWeights: 16 a use in a counted loop, 4 in one that stops on data,
** their product in loops within loops, at most 256; 1 outside them), as two
** words of a long or a pointer (keys k and k+2, used
** within three insns of each other, the pairs so used most often first)
** together, or either word alone where that gains more; a pair in a register
** of 4 bytes of its own, a word alone in half of one, two such words to a
** register (oocc#114), as many as r4-r7's 16 bytes hold; each value only
** where the cycles it saves (one a use; eight
** more for a load copied straight into r0-r3, or pushed and then pulled into
** r0-r3 as a far pointer's store does: oocc#114) beat its save and restore
** (17 a word, and 9 to copy an argument in).
**
** The whole function is left as it is if it is variadic (its arguments are
** reached through the stack's address); its widths aren't AWidths' and
** RTFollows'; it uses r4-r7 already, the direct page other than by r0-r3, or
** a pseudo-register indexed by X or Y; it holds an insn that Effect doesn't
** know, TSC but in a move of S, TCS, TCD, TDC, PHB, PHD, PHK, PLB, PLD, XCE,
** RTI, RTS, JSR, or a jump that isn't to a label here; it calls setjmp (C
** wants its locals as last stored after a longjmp, which puts r4-r7 back as
** they were at the setjmp: libsrc/setjmp.s); a path reaches an insn
** with two depths, an RTL with S not as at the entry, or the end; or an n,s
** operand isn't a number, or an argument's would be past 255 with the saved
** words.
*/

int HighRegs = 0;

/* A depth or key not known: an int's, as the arrays it is kept in are, so that
** a 16-bit int (CC65.816's) holds it as it is (oocc#46: -100000, kept as
** 31,072 and compared as -100000, was never found, and nothing moved)
*/
#define SP_UNK          INT_MIN
#define SP_MAXWORDS     64

typedef struct {
    int      Key;                       /* its first byte's key */
    int      Ok;                        /* may move */
    long     Gain;                      /* the cycles moving it saves, weighed */
    int      InLoop;                    /* used in a loop */
    int      Mate;                      /* the word paired with it, or -1 */
    int      Byte;                      /* its place in the direct page, or -1 */
} SPWord;



static int RegByte (const char* Arg)
/* The direct page byte of a pseudo-register operand (r2+3: 11), or -1 */
{
    long N = 0;
    if (!IsReg (Arg)) {
        return -1;
    }
    if (Arg[2] == '+' && (!RTNumber (Arg + 3, &N) || N < 0 || N > 31)) {
        return -1;
    }
    return (Arg[1] - '0') * 4 + (int) N;
}



static int ScratchOperand (const CodeEntry* E)
/* True if E's operand, if it reaches the direct page, is in r0-r3 and not
** indexed by X or Y: the only direct page the code may use for PromoteSlots
*/
{
    int B;
    if (Is (E, "pea")) {
        return 1;                               /* its operand is a value */
    }
    switch (E->AM) {
        case AM65_ZP:
        case AM65_ABS:
        case AM65_ZP_IND:
        case AM65_ZP_INDY:
            if ((B = RegByte (E->Arg)) >= 0) {
                return B + 2 <= 16;
            }
            /* not a pseudo-register: by name (a static), not by number */
            return E->AM == AM65_ABS;
        case AM65_ZP_INDL:
        case AM65_ZP_INDLY:
            return (B = RegByte (E->Arg)) >= 0 && B + 3 <= 16;
        case AM65_ZPX:
        case AM65_ZPY:
        case AM65_ZPX_IND:
            return 0;
        case AM65_ABSX:
        case AM65_ABSY:
            return !IsReg (E->Arg);
        default:
            return 1;
    }
}



static int StackMove (CodeSeg* S, unsigned I, const unsigned char* M8, long* Bytes)
/* True if entries I to I+3 move S: "tsc; sec; sbc #n; tcs" (*Bytes n, pushed)
** or "tsc; clc; adc #n; tcs" (*Bytes -n), 16 bits wide, no labels after the TSC
*/
{
    CodeEntry* C;
    CodeEntry* Op;
    if (I + 3 >= CS_GetEntryCount (S) || !Is (CS_GetEntry (S, I), "tsc") || M8[I] ||
        CS_RangeHasLabel (S, I + 1, 3) || !Is (CS_GetEntry (S, I + 3), "tcs")) {
        return 0;
    }
    C  = CS_GetEntry (S, I + 1);
    Op = CS_GetEntry (S, I + 2);
    if (Op->AM != AM65_IMM || !CE_IsConstImm (Op)) {
        return 0;
    }
    if (Is (C, "sec") && Is (Op, "sbc")) {
        *Bytes = (long) (Op->Num & 0xFFFF);
    } else if (Is (C, "clc") && Is (Op, "adc")) {
        *Bytes = -(long) (Op->Num & 0xFFFF);
    } else {
        return 0;
    }
    return 1;
}



static int StackBytes (const CodeEntry* E, int A8)
/* The bytes a push (above 0) or pull (below 0) moves S by, A8 if A is 8 bits
** wide; else 0
*/
{
    if (Is (E, "pha")) {
        return A8? 1 : 2;
    }
    if (Is (E, "pla")) {
        return A8? -1 : -2;
    }
    if (Is (E, "phx") || Is (E, "phy") || Is (E, "pea")) {
        return 2;
    }
    if (Is (E, "plx") || Is (E, "ply")) {
        return -2;
    }
    if (Is (E, "php")) {
        return 1;
    }
    if (Is (E, "plp")) {
        return -1;
    }
    return 0;
}



static unsigned CallArgBytes (CodeSeg* S, unsigned I, const unsigned char* M8)
/* The bytes popped straight after the JSL at I: its stacked arguments (PLY,
** PLX or PLA, or a move of S up, the TAY and TYA round it if there)
*/
{
    unsigned Bytes = 0;
    unsigned J = I + 1;
    while (J < CS_GetEntryCount (S)) {
        CodeEntry* E = CS_GetEntry (S, J);
        long N;
        if (CE_HasLabel (E)) {
            break;
        }
        if ((Is (E, "ply") || Is (E, "plx") || Is (E, "pla")) && !M8[J]) {
            Bytes += 2;
            ++J;
        } else if (Is (E, "tay") && StackMove (S, J + 1, M8, &N) && N < 0) {
            Bytes += (unsigned) -N;
            J += 5;
        } else if (StackMove (S, J, M8, &N) && N < 0) {
            Bytes += (unsigned) -N;
            J += 4;
        } else {
            break;
        }
    }
    return Bytes;
}



static CodeEntry* DPEntry (opc_t OPC, am_t AM, int Byte, CodeEntry* Like)
/* An insn on the direct page byte Byte (r4+2 for 18), as Like's line */
{
    char Buf[16];
    if ((Byte & 3) == 0) {
        snprintf (Buf, sizeof (Buf), "r%d", Byte / 4);
    } else {
        snprintf (Buf, sizeof (Buf), "r%d+%d", Byte / 4, Byte & 3);
    }
    return NewCodeEntry (OPC, AM, Buf, 0, Like->LI);
}



static CodeEntry* SREntry (opc_t OPC, long N, CodeEntry* Like)
/* An insn on N,s, as Like's line */
{
    char Buf[16];
    snprintf (Buf, sizeof (Buf), "%ld", N);
    return NewCodeEntry (OPC, AM65_SR, Buf, 0, Like->LI);
}



static int PeaZero (const CodeEntry* E)
/* True if E is "pea $0000" */
{
    long N;
    return RTNumber (E->Arg, &N) && N == 0;
}



static int PushedWord (CodeSeg* S, unsigned P, const int* Key, const int* Width,
                       const int* WordOf, const unsigned char* M8)
/* The word whose value the push at P (PHA, PHX or PHY, 16 bits wide) pushes,
** loaded from it by an n,s operand a few insns before, through TAX, TAY,
** TXA or TYA (no label after the load, nothing else writing the register
** pushed): its index, or -1
*/
{
    unsigned Reg;
    unsigned J = P;
    unsigned Steps = 0;
    CodeEntry* E = CS_GetEntry (S, P);
    if (M8[P]) {
        return -1;
    }
    Reg = Is (E, "pha")? R_A : Is (E, "phx")? R_X : Is (E, "phy")? R_Y : 0;
    while (Reg != 0 && J-- > 0 && Steps++ < 8) {
        RegEffect R;
        if (CE_HasLabel (CS_GetEntry (S, J + 1))) {
            return -1;
        }
        E = CS_GetEntry (S, J);
        R = Effect (E);
        if (R.Stop || M8[J]) {
            return -1;
        }
        if ((R.Writes & Reg) == 0) {
            continue;
        }
        if (Reg == R_A && Is (E, "lda") && E->AM == AM65_SR && Key[J] != SP_UNK && Width[J] == 2) {
            return WordOf[J];
        }
        if (Is (E, "tax") || Is (E, "tay")) {
            Reg = R_A;
        } else if (Is (E, "txa") || Is (E, "txy")) {
            Reg = R_X;
        } else if (Is (E, "tya") || Is (E, "tyx")) {
            Reg = R_Y;
        } else {
            return -1;
        }
    }
    return -1;
}



static int PulledToScratch (CodeSeg* S, unsigned J, const unsigned char* M8)
/* True if the pull at J (PLA, PLX or PLY, 16 bits wide) is stored straight
** into r0-r3 from the register it pulled
*/
{
    CodeEntry* E = CS_GetEntry (S, J);
    CodeEntry* N;
    int B;
    if (M8[J] || J + 1 >= CS_GetEntryCount (S)) {
        return 0;
    }
    N = CS_GetEntry (S, J + 1);
    if (CE_HasLabel (N) || (N->AM != AM65_ABS && N->AM != AM65_ZP) ||
        (B = RegByte (N->Arg)) < 0 || B + 2 > 16) {
        return 0;
    }
    return (Is (E, "pla") && Is (N, "sta") && !M8[J + 1]) ||
           (Is (E, "plx") && Is (N, "stx")) || (Is (E, "ply") && Is (N, "sty"));
}



static int SPWordAt (const SPWord* W, unsigned Words, int Key)
/* The word whose first byte is Key, or -1 */
{
    unsigned K;
    for (K = 0; K < Words; ++K) {
        if (W[K].Key == Key) {
            return (int) K;
        }
    }
    return -1;
}



/* PromoteSlots' loops, by kind (oocc#101): what a use in each is worth, as
** a guess at how often it runs. A loop is a backward branch's or jump's
** target and every insn from it to the last branch or jump back to it: the
** branches back to one target (a loop's continues) are one loop, not loops
** within loops.
**
**      counted         16      a word stepped by a constant each time it is
**                              written in the loop (INC, DEC, or loaded,
**                              stepped by INC A, DEC A, ADC # or SBC # and
**                              stored back), read just before a branch that
**                              leaves the loop or goes back: a decrement to
**                              zero, an index against a bound
**      data-exit        4      any other: a walk until a pointer, a
**                              character or a call says stop, which often
**                              runs once or twice a call (OOCLib's
**                              strtox_main's digits, malloc's free list)
**
** A use in loops within loops is worth their product, at most 256; outside
** every loop, 1.
*/
#define SP_COUNTED      16
#define SP_DATAEXIT     4
#define SP_MAXWEIGHT    256

static int SPMemOperand (const CodeEntry* E)
/* True if E's operand is a word in memory a loop's counter may be in */
{
    return E->AM == AM65_SR || E->AM == AM65_ZP || E->AM == AM65_ABS;
}



static int SPSameVar (CodeSeg* S, const int* Key, unsigned V, unsigned K)
/* True if K's operand is the same as V's: the same stack key, or the same
** direct page or absolute name
*/
{
    const CodeEntry* A = CS_GetEntry (S, V);
    const CodeEntry* B = CS_GetEntry (S, K);
    if (!SPMemOperand (B)) {
        return 0;
    }
    if (A->AM == AM65_SR || B->AM == AM65_SR) {
        return A->AM == B->AM && Key[V] != SP_UNK && Key[V] == Key[K];
    }
    return strcmp (A->Arg, B->Arg) == 0;
}



static int SPWrites (const CodeEntry* E)
/* True if E writes its memory operand */
{
    return SPMemOperand (E) &&
           (Is (E, "sta") || Is (E, "stx") || Is (E, "sty") || Is (E, "stz") ||
            Is (E, "inc") || Is (E, "dec") || Is (E, "asl") || Is (E, "lsr") ||
            Is (E, "rol") || Is (E, "ror") || Is (E, "tsb") || Is (E, "trb"));
}



static int SPStep (CodeSeg* S, const int* Key, unsigned First, unsigned K)
/* True if K, a write to its operand, steps it by a constant: INC or DEC of
** it, or "lda V; inc a | dec a | clc; adc #n | sec; sbc #n; sta V" with no
** label after the load (First: the loop's first insn, not looked past)
*/
{
    const CodeEntry* E = CS_GetEntry (S, K);
    const CodeEntry* P;
    if (Is (E, "inc") || Is (E, "dec")) {
        return 1;
    }
    if (!Is (E, "sta") || K < First + 2 || CE_HasLabel (E)) {
        return 0;
    }
    P = CS_GetEntry (S, K - 1);
    if (((Is (P, "inc") || Is (P, "dec")) && P->AM == AM65_ACC) || Is (P, "ina") || Is (P, "dea")) {
        return !CE_HasLabel (P) && SPSameVar (S, Key, K, K - 2) && Is (CS_GetEntry (S, K - 2), "lda");
    }
    if ((Is (P, "adc") || Is (P, "sbc")) && P->AM == AM65_IMM && K >= First + 3 &&
        !CE_HasLabel (P) && !CE_HasLabel (CS_GetEntry (S, K - 2))) {
        const CodeEntry* F = CS_GetEntry (S, K - 2);
        return (Is (F, Is (P, "adc")? "clc" : "sec")) && Is (CS_GetEntry (S, K - 3), "lda") &&
               SPSameVar (S, Key, K, K - 3);
    }
    return 0;
}



static int SPThrough (const CodeEntry* E)
/* True if E reads memory through an address or an index */
{
    switch (E->AM) {
        case AM65_ZPX:
        case AM65_ZPY:
        case AM65_ABSX:
        case AM65_ABSY:
        case AM65_ZPX_IND:
        case AM65_ZP_INDY:
        case AM65_ZP_IND:
        case AM65_SR_INDY:
        case AM65_ZP_INDL:
        case AM65_ZP_INDLY:
        case AM65_ABSLX:
            return 1;
        default:
            return 0;
    }
}



static int SPStoreCompared (CodeSeg* S, unsigned K, unsigned J)
/* True if A, stored at K, is what a CMP just before the branch at J compares:
** from K to the CMP nothing but a PHA, loads and stores of r0-r3 (the other
** operand's, into the scratch registers) and the PLA that gives A back
*/
{
    unsigned I;
    int Pushed = 0;
    const CodeEntry* C = CS_GetEntry (S, J - 1);
    if (J < K + 2 || !Is (C, "cmp") || CE_HasLabel (C)) {
        return 0;
    }
    for (I = K + 1; I < J - 1; ++I) {
        const CodeEntry* E = CS_GetEntry (S, I);
        if (CE_HasLabel (E)) {
            return 0;
        }
        if (Is (E, "pha") && !Pushed) {
            Pushed = 1;
        } else if (Is (E, "pla") && Pushed == 1) {
            Pushed = 2;
        } else if (Pushed == 1 && (Is (E, "lda") || Is (E, "ldx") || Is (E, "ldy") || Is (E, "tax") ||
                                   Is (E, "txa") || Is (E, "tay") || Is (E, "tya") ||
                                   ((Is (E, "sta") || Is (E, "stx") || Is (E, "sty")) &&
                                    (E->AM == AM65_ZP || E->AM == AM65_ABS) && RegByte (E->Arg) >= 0 && RegByte (E->Arg) < 16)) &&
                   E->AM != AM65_ACC && !SPThrough (E)) {
            /* the other operand, made while A is pushed */
        } else {
            return 0;
        }
    }
    return Pushed != 1;
}



static int SPControls (CodeSeg* S, const int* Key, unsigned V, unsigned First, unsigned J)
/* True if the branch at J tests V's value: an insn of the (at most six, no
** label between) before it reads V, with nothing read through an address
** or an index after it (a pointer or index stepped, and what it reaches
** tested, is a data exit). At -O2 a store of A to V counts as the read too
** (oocc#127) when A is still V's at a compare just before the branch, with
** nothing between but a push of A, a load of the other operand into r0-r3
** and the pull (SPStoreCompared): a loop unrolled by two steps its counter
** and tests it with no label between, so the optimizer has dropped the
** reload ("sta i; pha; lda n; sta r0; pla; cmp r0"). A store to a word the
** branch doesn't test (a do-while's "Shift += 7" before "lda c; and #$80;
** bne") doesn't count. This only weighs the loop for PromoteSlots; what the
** code does is the same either way.
*/
{
    unsigned K = J;
    unsigned N = 0;
    while (K > First && N < 6 && !CE_HasLabel (CS_GetEntry (S, K))) {
        const CodeEntry* E = CS_GetEntry (S, --K);
        int Store = Is (E, "sta") || Is (E, "stx") || Is (E, "sty") || Is (E, "stz");
        ++N;
        if (SPThrough (E) || (E->Info & (OF_CBRA | OF_UBRA)) != 0 || Is (E, "jsl")) {
            return 0;
        }
        if (SPSameVar (S, Key, V, K) &&
            (!Store || (S->Optimize == OPT_2 && Is (E, "sta") && SPStoreCompared (S, K, J)))) {
            return 1;
        }
    }
    return 0;
}



static int SPCounted (CodeSeg* S, const int* Key, const unsigned* Tgt, unsigned First, unsigned Last)
/* True if the loop First..Last is counted (see above); Tgt, each branch's
** target's index (OptPromoteSlots)
*/
{
    unsigned V, K, J;
    for (V = First; V <= Last; ++V) {
        int Ok = 1;
        if (!SPWrites (CS_GetEntry (S, V)) || !SPStep (S, Key, First, V)) {
            continue;
        }
        /* every write to it in the loop a step */
        for (K = First; K <= Last && Ok; ++K) {
            if (SPWrites (CS_GetEntry (S, K)) && SPSameVar (S, Key, V, K) && !SPStep (S, Key, First, K)) {
                Ok = 0;
            }
        }
        if (!Ok) {
            continue;
        }
        /* and a branch out of the loop or back to it reads it */
        for (J = First; J <= Last; ++J) {
            const CodeEntry* B = CS_GetEntry (S, J);
            unsigned To;
            if ((B->Info & OF_CBRA) == 0 || B->JumpTo == 0) {
                continue;
            }
            To = Tgt[J];
            if ((To < First || To > Last || To == First) && SPControls (S, Key, V, First, J)) {
                return 1;
            }
        }
    }
    return 0;
}



static void SPLoopWeights (CodeSeg* S, const int* Key, const unsigned* Tgt, long* LoopW)
/* Each insn's weight, by the kinds of the loops it is in (see above). Tgt is
** each branch's or jump's target's index, Count for any other insn
** (OptPromoteSlots): found once, as CS_GetEntryIndex searches the whole
** function, and asked here for every branch from every insn, it took a
** function of about 140 lines (test/oodos/branches.c) past 40,000 million
** cycles of CC65.816 (oocc#181)
*/
{
    unsigned Count = CS_GetEntryCount (S);
    unsigned First, I, K;
    unsigned* LastTo = xmalloc (Count * sizeof (unsigned));
    for (I = 0; I < Count; ++I) {
        LoopW[I] = 1;
        LastTo[I] = Count;
    }
    /* the last backward branch or jump to each insn, the insn itself or one after it */
    for (I = 0; I < Count; ++I) {
        if (Tgt[I] <= I) {
            LastTo[Tgt[I]] = I;
        }
    }
    for (First = 0; First < Count; ++First) {
        unsigned Last = LastTo[First];
        long Wt;
        if (Last == Count) {
            continue;
        }
        Wt = SPCounted (S, Key, Tgt, First, Last)? SP_COUNTED : SP_DATAEXIT;
        for (K = First; K <= Last; ++K) {
            LoopW[K] = LoopW[K] * Wt > SP_MAXWEIGHT? SP_MAXWEIGHT : LoopW[K] * Wt;
        }
    }
    xfree (LastTo);
}



static unsigned OptPromoteSlots (CodeSeg* S)
/* See above */
{
    unsigned Count = CS_GetEntryCount (S);
    unsigned char* M8;
    int*  Depth;                /* bytes pushed since the entry, as each insn starts */
    int*  Key;                  /* an n,s operand's key, else SP_UNK */
    int*  Width;                /* its bytes */
    int*  PKey;                 /* a push's or pull's lowest key, else SP_UNK */
    int*  PWidth;
    int*  WordOf;               /* the word an operand or a push or pull is in, or -1 */
    long* LoopW;                /* what a use at each insn is worth: its loops' (SPLoopWeights) */
    unsigned* Tgt;              /* a branch's or jump's target's index, else Count (oocc#181) */
    unsigned char* Grp;         /* in a move of S, after its TSC */
    unsigned* Work;
    unsigned Top = 0;
    SPWord W[SP_MAXWORDS];
    unsigned Words = 0;
    unsigned I, K;
    unsigned Changes = 0;
    int SaveBytes = 0;
    int Order[8];               /* the values moved, by first word */
    unsigned char Half[8];      /* r4-r7's words taken: r4, r4+2, r5, ... */
    unsigned Values = 0;
    int Ok = 1;

    if (!HighRegs || S->Func == 0 || Count == 0 ||
        (GetFuncDesc (S->Func->Type)->Flags & FD_VARIADIC) != 0 ||
        !RTFollows (S) || (M8 = AWidths (S)) == 0) {
        return 0;
    }
    Depth  = xmalloc (Count * sizeof (int));
    Key    = xmalloc (Count * sizeof (int));
    Width  = xmalloc (Count * sizeof (int));
    PKey   = xmalloc (Count * sizeof (int));
    PWidth = xmalloc (Count * sizeof (int));
    WordOf = xmalloc (Count * sizeof (int));
    LoopW  = xmalloc (Count * sizeof (long));
    Grp    = xmalloc (Count);
    Work   = xmalloc ((Count + 1) * sizeof (unsigned));
    Tgt    = xmalloc (Count * sizeof (unsigned));
    memset (Grp, 0, Count);
    for (I = 0; I < Count; ++I) {
        Depth[I] = Key[I] = PKey[I] = SP_UNK;
        Width[I] = PWidth[I] = 0;
        WordOf[I] = -1;
        Tgt[I] = Count;
    }

    /* The insns: each one known, and the direct page only by r0-r3 */
    for (I = 0; I < Count && Ok; ++I) {
        CodeEntry* E = CS_GetEntry (S, I);
        long N;
        if (StackMove (S, I, M8, &N)) {
            Grp[I + 1] = Grp[I + 2] = Grp[I + 3] = 1;
            I += 3;
            continue;
        }
        if ((E->Info & (OF_CBRA | OF_UBRA)) != 0) {
            Ok = E->JumpTo != 0;
            if (Ok) {
                Tgt[I] = CS_GetEntryIndex (S, E->JumpTo->Owner);
            }
        } else if (Is (E, "tsc") || Is (E, "tcs") || Is (E, "tcd") || Is (E, "tdc") ||
                   Is (E, "phb") || Is (E, "phd") || Is (E, "phk") || Is (E, "plb") ||
                   Is (E, "pld") || Is (E, "xce") || Is (E, "rti") || Is (E, "rts") ||
                   Is (E, "jsr")) {
            Ok = 0;
        } else if (!Is (E, "sep") && !Is (E, "rep") && Effect (E).Stop) {
            Ok = 0;
        } else if (Is (E, "jsl") && strstr (E->Arg, "setjmp") != 0) {
            Ok = 0;                             /* its locals as last stored, after a longjmp */
        } else {
            Ok = ScratchOperand (E);
        }
    }

    /* The depth at each insn, along every path from the entry */
    if (Ok) {
        Depth[0] = 0;
        Work[Top++] = 0;
    }
    while (Ok && Top > 0) {
        unsigned J = Work[--Top];
        CodeEntry* E = CS_GetEntry (S, J);
        int D = Depth[J];
        unsigned Next[2];
        unsigned Nexts = 0;
        long N;
        if (StackMove (S, J, M8, &N)) {
            /* the move as one: its insns after the TSC aren't reached alone */
            Depth[J + 1] = Depth[J + 2] = Depth[J + 3] = D;
            D += (int) N;
            J += 3;
        } else {
            D += StackBytes (E, M8[J]);
        }
        if (Is (E, "rtl")) {
            Ok = D == 0;
            continue;
        }
        if ((E->Info & OF_UBRA) != 0) {
            Next[Nexts++] = Tgt[J];
        } else {
            if ((E->Info & OF_CBRA) != 0) {
                Next[Nexts++] = Tgt[J];
            }
            Next[Nexts++] = J + 1;
        }
        for (K = 0; K < Nexts && Ok; ++K) {
            if (Next[K] >= Count) {
                Ok = 0;                         /* off the end */
            } else if (Depth[Next[K]] == SP_UNK) {
                Depth[Next[K]] = D;
                Work[Top++] = Next[K];
            } else {
                Ok = Depth[Next[K]] == D;
            }
        }
    }

    /* The operands' keys, and the pushes' and pulls' */
    for (I = 0; I < Count && Ok; ++I) {
        CodeEntry* E = CS_GetEntry (S, I);
        int B;
        long N;
        if (E->AM == AM65_SR || E->AM == AM65_SR_INDY) {
            if (Depth[I] == SP_UNK || !RTNumber (E->Arg, &N) || N < 0 || N > 255) {
                Ok = 0;
                break;
            }
            Key[I] = (int) N - Depth[I];
            Width[I] = (E->AM == AM65_SR && M8[I])? 1 : 2;
        } else if (!Grp[I] && Depth[I] != SP_UNK && (B = StackBytes (E, M8[I])) != 0) {
            PKey[I] = B > 0? 1 - Depth[I] - B : 1 - Depth[I];
            PWidth[I] = B > 0? B : -B;
        }
    }

    /* The words: n,s operands' bytes, those that overlap together */
    for (I = 0; I < Count && Ok; ++I) {
        int Lo, Hi, Grew;
        if (Key[I] == SP_UNK || WordOf[I] >= 0) {
            continue;
        }
        Lo = Key[I];
        Hi = Key[I] + Width[I];
        do {
            Grew = 0;
            for (K = 0; K < Count; ++K) {
                if (Key[K] != SP_UNK && Key[K] < Hi && Key[K] + Width[K] > Lo &&
                    (Key[K] < Lo || Key[K] + Width[K] > Hi)) {
                    Lo = Key[K] < Lo? Key[K] : Lo;
                    Hi = Key[K] + Width[K] > Hi? Key[K] + Width[K] : Hi;
                    Grew = 1;
                }
            }
        } while (Grew);
        if (Words == SP_MAXWORDS) {
            break;                              /* no more followed */
        }
        W[Words].Key    = Lo;
        W[Words].Ok     = Hi - Lo == 2 && (Hi <= 1 || Lo >= 4);
        W[Words].Gain   = 0;
        W[Words].InLoop = 0;
        W[Words].Mate   = -1;
        W[Words].Byte   = -1;
        for (K = 0; K < Count; ++K) {
            if (Key[K] != SP_UNK && Key[K] >= Lo && Key[K] < Hi) {
                WordOf[K] = (int) Words;
            }
        }
        ++Words;
    }

    /* What each word's moving gains, and what stops it */
    if (Ok) {
        SPLoopWeights (S, Key, Tgt, LoopW);
    }
    for (I = 0; I < Count && Ok; ++I) {
        CodeEntry* E = CS_GetEntry (S, I);
        long Weight = LoopW[I];
        if (WordOf[I] >= 0) {
            SPWord* X = &W[WordOf[I]];
            X->Gain += Weight;
            if (Weight > 1) {
                X->InLoop = 1;
            }
            if (Is (E, "lda") && I + 1 < Count && Is (CS_GetEntry (S, I + 1), "sta") &&
                RegByte (CS_GetEntry (S, I + 1)->Arg) >= 0) {
                X->Gain += 8 * Weight;          /* a copy into r0-r3 */
            }
        }
        if (PKey[I] != SP_UNK && PWidth[I] == 2 && StackBytes (E, M8[I]) < 0) {
            /* a copy through the stack (oocc#114): a word read and pushed,
            ** then pulled into r0-r3 as a far pointer's store is made, or
            ** read where it was pushed before it is pulled (PushRead's
            ** form: the push and pull go when the word is in r4-r7);
            ** counted for the word read as a copy into r0-r3 is
            */
            int Scratch = PulledToScratch (S, I, M8);
            int Read = 0;
            unsigned P = I;
            while (P-- > 0 && !CE_HasLabel (CS_GetEntry (S, P + 1))) {
                if (PKey[P] == PKey[I] && PWidth[P] == 2 && StackBytes (CS_GetEntry (S, P), M8[P]) > 0) {
                    int Src = PushedWord (S, P, Key, Width, WordOf, M8);
                    if (Src >= 0 && (Scratch || Read)) {
                        W[Src].Gain += 8 * Weight;
                    }
                    break;
                }
                Read |= Key[P] == PKey[I];
            }
        }
        if (PKey[I] != SP_UNK) {
            for (K = 0; K < Words; ++K) {
                int In = PKey[I] >= W[K].Key && PKey[I] + PWidth[I] <= W[K].Key + 2;
                if (PKey[I] >= W[K].Key + 2 || PKey[I] + PWidth[I] <= W[K].Key) {
                    continue;                   /* not this word's */
                }
                if (!In || Is (E, "php") || Is (E, "plp") ||
                    (Is (E, "pea") && !PeaZero (E) && !RegsDead (S, I + 1, R_Y | R_NZ))) {
                    W[K].Ok = 0;
                } else {
                    unsigned Reg = Is (E, "pla")? R_A : (Is (E, "plx")? R_X : R_Y);
                    WordOf[I] = (int) K;
                    if (StackBytes (E, M8[I]) > 0 || !RegsDead (S, I + 1, Reg | R_NZ)) {
                        W[K].Gain -= 4 * Weight;
                    }
                }
            }
        }
        if (Is (E, "jsl") && Depth[I] != SP_UNK) {
            /* its arguments, read by the callee from the stack */
            int ALo = 1 - Depth[I];
            int AHi = ALo + (int) CallArgBytes (S, I, M8);
            for (K = 0; K < Words; ++K) {
                if (W[K].Key < AHi && W[K].Key + 2 > ALo) {
                    W[K].Ok = 0;
                }
            }
        }
    }

    /* Pairs: the words of a long or a pointer, used near each other (an
    ** operand on one within three insns after one on the other), the pair
    ** used so most often first
    */
    while (Ok) {
        int BestK = -1, BestM = -1;
        unsigned Best = 0;
        for (K = 0; K < Words; ++K) {
            int M = SPWordAt (W, Words, W[K].Key + 2);
            unsigned Near = 0;
            if (!W[K].Ok || W[K].Mate >= 0 || M < 0 || !W[M].Ok || W[M].Mate >= 0) {
                continue;
            }
            for (I = 0; I < Count; ++I) {
                unsigned J;
                if (Key[I] == SP_UNK || (WordOf[I] != (int) K && WordOf[I] != M)) {
                    continue;
                }
                for (J = I + 1; J <= I + 3 && J < Count; ++J) {
                    if (Key[J] != SP_UNK && (WordOf[J] == (int) K || WordOf[J] == M) &&
                        WordOf[J] != WordOf[I]) {
                        ++Near;
                        break;
                    }
                }
            }
            if (Near > Best) {
                Best = Near;
                BestK = (int) K;
                BestM = M;
            }
        }
        if (BestK < 0) {
            break;
        }
        W[BestK].Mate = BestM;
        W[BestM].Mate = BestK;
    }

    /* The values, best first: a word, or a pair by its lower word. A pair's
    ** word may be taken alone, where that gains more than the pair (oocc#114:
    ** a value paired with a temporary pushed below it, which gains nothing);
    ** its pairing is then undone.
    */
    memset (Half, 0, sizeof (Half));
    while (Ok && Values < 8) {
        long Best = 0;
        int  BestK = -1;
        int  BestPair = 0;
        int  FreeHalf = -1;     /* a word of r4-r7 free, one beside a word taken first */
        int  FreeWhole = -1;    /* a register of r4-r7 free */
        for (K = 0; K < 8; K += 2) {
            if (!Half[K] && !Half[K + 1]) {
                if (FreeWhole < 0) {
                    FreeWhole = (int) K;
                }
            } else if (!Half[K] || !Half[K + 1]) {
                if (FreeHalf < 0) {
                    FreeHalf = Half[K]? (int) K + 1 : (int) K;
                }
            }
        }
        if (FreeHalf < 0) {
            FreeHalf = FreeWhole;
        }
        if (FreeHalf < 0) {
            break;                              /* r4-r7 full */
        }
        for (K = 0; K < Words; ++K) {
            long Net;
            int  M = W[K].Mate;
            if (!W[K].Ok || W[K].Byte >= 0) {
                continue;
            }
            Net = W[K].Gain - (W[K].Key >= 4? 26 : 17);
            if (W[K].InLoop && Net > Best) {
                Best = Net;
                BestK = (int) K;
                BestPair = 0;
            }
            if (M >= 0 && W[M].Key > W[K].Key && FreeWhole >= 0) {
                Net += W[M].Gain - (W[M].Key >= 4? 26 : 17);
                if ((W[K].InLoop || W[M].InLoop) && Net > Best) {
                    Best = Net;
                    BestK = (int) K;
                    BestPair = 1;
                }
            }
        }
        if (BestK < 0) {
            break;
        }
        if (!BestPair && W[BestK].Mate >= 0) {
            W[W[BestK].Mate].Mate = -1;
            W[BestK].Mate = -1;
        }
        if (BestPair) {
            /* a pair: a register of its own, a long or a far pointer whole */
            W[BestK].Byte = 16 + 2 * FreeWhole;
            Half[FreeWhole] = Half[FreeWhole + 1] = 1;
            W[W[BestK].Mate].Byte = W[BestK].Byte + 2;
            SaveBytes += 4;
        } else {
            /* a word: half a register, beside another word if one is */
            W[BestK].Byte = 16 + 2 * FreeHalf;
            Half[FreeHalf] = 1;
            SaveBytes += 2;
        }
        Order[Values++] = BestK;
    }
    if (Values == 0) {
        Ok = 0;
    }
    for (K = 0; K < Words && Ok; ++K) {
        if (W[K].Byte >= 0 && W[K].Key >= 4 && W[K].Key + 1 + SaveBytes > 255) {
            Ok = 0;                             /* an argument copied in out of reach */
        }
    }

    /* Every n,s operand left still in reach */
    for (I = 0; I < Count && Ok; ++I) {
        if (Key[I] != SP_UNK && (WordOf[I] < 0 || W[WordOf[I]].Byte < 0) && Key[I] >= 1 &&
            Key[I] + Depth[I] + SaveBytes > 255) {
            Ok = 0;
        }
    }

    if (Ok) {
        /* From the end, so that the indexes before stay */
        I = Count;
        while (I-- > 0) {
            CodeEntry* E = CS_GetEntry (S, I);
            int X = WordOf[I] >= 0? W[WordOf[I]].Byte : -1;
            if (Is (E, "rtl")) {
                /* the saved words back, the last saved first */
                unsigned At = I;
                unsigned V = Values;
                while (V-- > 0) {
                    int Lo = Order[V];
                    int Hi = W[Lo].Mate;
                    if (Hi >= 0) {
                        CS_InsertEntry (S, NewCodeEntry (OP65_PLY, AM65_IMP, 0, 0, E->LI), At++);
                        CS_InsertEntry (S, DPEntry (OP65_STY, AM65_ABS, W[Hi].Byte, E), At++);
                    }
                    CS_InsertEntry (S, NewCodeEntry (OP65_PLY, AM65_IMP, 0, 0, E->LI), At++);
                    CS_InsertEntry (S, DPEntry (OP65_STY, AM65_ABS, W[Lo].Byte, E), At++);
                }
                CS_MoveLabels (S, E, CS_GetEntry (S, I));
            } else if (Key[I] != SP_UNK && X >= 0) {
                /* an operand of a word moved: its place in the direct page */
                CodeEntry* N = DPEntry (E->OPC, E->AM == AM65_SR_INDY? AM65_ZP_INDY : AM65_ABS,
                                        X + (Key[I] - W[WordOf[I]].Key), E);
                CS_InsertEntry (S, N, I + 1);
                CS_MoveLabels (S, E, N);
                CS_DelEntry (S, I);
            } else if (Key[I] != SP_UNK && Key[I] >= 1) {
                /* an argument left on the stack: further by the saved words
                ** (what is pushed after them, at the entry and on, is where
                ** it was from S)
                */
                char Buf[16];
                snprintf (Buf, sizeof (Buf), "%d", Key[I] + Depth[I] + SaveBytes);
                CE_SetArg (E, Buf);
            } else if (PKey[I] != SP_UNK && X >= 0 && Is (E, "pea")) {
                /* a constant pushed into a word moved: stored there too, by
                ** STZ, or by Y (dead after: seen above)
                */
                if (PeaZero (E)) {
                    CS_InsertEntry (S, DPEntry (OP65_STZ, AM65_ABS, X, E), I + 1);
                } else {
                    CS_InsertEntry (S, NewCodeEntry (OP65_LDY, AM65_IMM, E->Arg, 0, E->LI), I + 1);
                    CS_InsertEntry (S, DPEntry (OP65_STY, AM65_ABS, X, E), I + 2);
                }
            } else if (PKey[I] != SP_UNK && X >= 0) {
                /* a push into a word moved, or a pull from one: the
                ** register stored there too, or loaded from there
                */
                int At = X + (PKey[I] - W[WordOf[I]].Key);
                opc_t OPC = Is (E, "pha")? OP65_STA : Is (E, "phx")? OP65_STX :
                            Is (E, "phy")? OP65_STY : Is (E, "pla")? OP65_LDA :
                            Is (E, "plx")? OP65_LDX : OP65_LDY;
                CS_InsertEntry (S, DPEntry (OPC, AM65_ABS, At, E), I + 1);
            }
        }

        /* The entry: the words saved, then the arguments moved copied in
        ** (A, the first argument, kept in Y meanwhile if it is read)
        */
        {
            CodeEntry* First = CS_GetEntry (S, 0);
            unsigned At = 0;
            unsigned V;
            int Args = 0;
            int KeepA;
            for (V = 0; V < Values; ++V) {
                int Lo = Order[V];
                int Hi = W[Lo].Mate;
                CS_InsertEntry (S, DPEntry (OP65_LDY, AM65_ABS, W[Lo].Byte, First), At++);
                CS_InsertEntry (S, NewCodeEntry (OP65_PHY, AM65_IMP, 0, 0, First->LI), At++);
                if (Hi >= 0) {
                    CS_InsertEntry (S, DPEntry (OP65_LDY, AM65_ABS, W[Hi].Byte, First), At++);
                    CS_InsertEntry (S, NewCodeEntry (OP65_PHY, AM65_IMP, 0, 0, First->LI), At++);
                }
                Args |= W[Lo].Key >= 4 || (Hi >= 0 && W[Hi].Key >= 4);
            }
            KeepA = Args && !RegsDead (S, At, R_A);
            if (KeepA) {
                CS_InsertEntry (S, NewCodeEntry (OP65_TAY, AM65_IMP, 0, 0, First->LI), At++);
            }
            for (K = 0; K < Words && Args; ++K) {
                if (W[K].Byte >= 0 && W[K].Key >= 4) {
                    CS_InsertEntry (S, SREntry (OP65_LDA, W[K].Key + SaveBytes, First), At++);
                    CS_InsertEntry (S, DPEntry (OP65_STA, AM65_ABS, W[K].Byte, First), At++);
                }
            }
            if (KeepA) {
                CS_InsertEntry (S, NewCodeEntry (OP65_TYA, AM65_IMP, 0, 0, First->LI), At++);
            }
        }
        Changes = 1;
    }

    xfree (Tgt);
    xfree (Work);
    xfree (Grp);
    xfree (LoopW);
    xfree (WordOf);
    xfree (PWidth);
    xfree (PKey);
    xfree (Width);
    xfree (Key);
    xfree (Depth);
    xfree (M8);
    return Changes;
}



/* The bytes of r0-r3 (bit n, byte n) each runtime helper reads, as
** libsrc/rt816.s has them (oocc#8, F4): the 16-bit ones their right operand
** in r0 and r0+1, the 32-bit ones in r0 to r0+3, and __callr0 its target in
** r0 to r0+2 (the bank byte read with A 8 bits wide). Each writes the r1 and
** r2 it uses before reading them, and none reads r3. oocc#123: the 64-bit
** ones (libsrc/rt816ll.s) read none of them: their value is in rq. test/oocc/run.sh checks
** this table against rt816.s: its names are the helpers rt816.s exports, and
** each helper, run with the bytes outside its entry filled one way and then
** another, gives the same result. A call to any other name not a C
** function's (_name) reads all of them.
*/
static const struct {
    const char* Name;
    unsigned    Reads;
} HelperReads[] = {
    { "__callr0",       0x0007 },
    { "n816_mul16",     0x0003 },
    { "n816_mul32",     0x000F },
    { "n816_mul64",     0x00FF },
    { "n816_sar64",     0x0000 },
    { "n816_sdiv16",    0x0003 },
    { "n816_sdiv32",    0x000F },
    { "n816_sdiv64",    0x00FF },
    { "n816_smod16",    0x0003 },
    { "n816_shl64",     0x0000 },
    { "n816_shr64",     0x0000 },
    { "n816_smod32",    0x000F },
    { "n816_smod64",    0x00FF },
    { "n816_udiv16",    0x0003 },
    { "n816_udiv32",    0x000F },
    { "n816_udiv64",    0x00FF },
    { "n816_umod16",    0x0003 },
    { "n816_umod32",    0x000F },
    { "n816_umod64",    0x00FF },
};



static unsigned CallReads (const char* Name)
/* The bytes of r0-r3 a JSL to Name reads (bit n, byte n) */
{
    unsigned I;
    for (I = 0; I < sizeof (HelperReads) / sizeof (HelperReads[0]); ++I) {
        if (strcmp (Name, HelperReads[I].Name) == 0) {
            return HelperReads[I].Reads;
        }
    }
    return Name[0] == '_'? 0 : 0xFFFF;  /* _name: a C function's, section 3 */
}



/* DeadScratch: a store to r0-r3 whose bytes nothing reads before they are
** written again, on every path (loops followed), goes. What reads them: an
** operand on them (two bytes, three through [rN]), and a call but to a C
** function (_name: section 3 passes nothing in r0-r3): a runtime helper the
** bytes HelperReads gives it, anything else all of them. At an RTL they are
** dead (scratch: section 5). Anything Effect doesn't know (but SEP and REP), an
** operand reaching the direct page other than by r0-r7 by name, or a jump
** that isn't to a label here, ends the scan unproven. A store kills its
** bytes only with its width known (AWidths). PromoteSlots's pointers used in
** place (RegTrack) leave their copies into r0 for this.
*/

static int DPDeadAll (CodeSeg* S, const unsigned char* M8, unsigned I, unsigned Mask)
/* True if the bytes of r0-r3 in Mask (bit n, byte n) are dead at entry I */
{
    unsigned  Count = CS_GetEntryCount (S);
    unsigned* Seen = xmalloc (Count * sizeof (unsigned));
    unsigned* Work = xmalloc (2 * (Count + 1) * sizeof (unsigned));
    unsigned  Top = 0;
    int       Dead = 1;

    memset (Seen, 0, Count * sizeof (unsigned));
    Work[Top++] = I;
    Work[Top++] = Mask;
    while (Top > 0 && Dead) {
        unsigned R = Work[--Top];
        unsigned K = Work[--Top];
        while (R != 0) {
            CodeEntry* E;
            int B;
            unsigned Reads = 0, Writes = 0;
            if (K >= Count) {
                Dead = 0;
                break;
            }
            if ((Seen[K] & R) == R) {
                break;
            }
            Seen[K] |= R;
            E = CS_GetEntry (S, K);
            if ((E->Info & (OF_CBRA | OF_UBRA)) != 0) {
                if (E->JumpTo == 0) {
                    Dead = 0;
                    break;
                }
                if ((E->Info & OF_CBRA) != 0) {
                    if (Top + 2 > 2 * (Count + 1)) {
                        Dead = 0;
                        break;
                    }
                    Work[Top++] = CS_GetEntryIndex (S, E->JumpTo->Owner);
                    Work[Top++] = R;
                    ++K;
                } else {
                    K = CS_GetEntryIndex (S, E->JumpTo->Owner);
                }
                continue;
            }
            if (Is (E, "rtl")) {
                break;                          /* all scratch, dead */
            }
            if (Is (E, "jsl")) {
                Reads = CallReads (E->Arg);
            } else if (!Is (E, "sep") && !Is (E, "rep") && Effect (E).Stop) {
                Dead = 0;
                break;
            }
            switch (E->AM) {
                case AM65_ZP:
                case AM65_ABS:
                case AM65_ZP_IND:
                case AM65_ZP_INDY:
                case AM65_ZP_INDL:
                case AM65_ZP_INDLY:
                    if ((B = RegByte (E->Arg)) < 0) {
                        if (E->AM != AM65_ABS) {
                            Dead = 0;           /* the direct page by number */
                        }
                        break;
                    }
                    if ((E->AM == AM65_ZP || E->AM == AM65_ABS) &&
                        (Is (E, "sta") || Is (E, "stx") || Is (E, "sty") || Is (E, "stz"))) {
                        unsigned Wd = (Is (E, "sta") || Is (E, "stz")) && M8[K]? 1 : 2;
                        Writes = ((1U << Wd) - 1) << B;
                    } else {
                        unsigned Wd = (E->AM == AM65_ZP_INDL || E->AM == AM65_ZP_INDLY)? 3 : 2;
                        Reads |= ((1U << Wd) - 1) << B;
                    }
                    break;
                case AM65_ZPX:
                case AM65_ZPY:
                case AM65_ZPX_IND:
                    Dead = 0;
                    break;
                case AM65_ABSX:
                case AM65_ABSY:
                    if (IsReg (E->Arg)) {
                        Dead = 0;
                    }
                    break;
                default:
                    break;
            }
            if (!Dead || (Reads & R) != 0) {
                Dead = 0;
                break;
            }
            R &= ~Writes;
            ++K;
        }
    }
    xfree (Work);
    xfree (Seen);
    return Dead;
}



static unsigned OptDeadScratch (CodeSeg* S)
/* See above */
{
    unsigned Changes = 0;
    unsigned I = 0;
    unsigned char* M8;

    if (!HighRegs || (M8 = AWidths (S)) == 0) {
        return 0;
    }
    while (I < CS_GetEntryCount (S)) {
        CodeEntry* E = CS_GetEntry (S, I);
        int B;
        unsigned Wd;
        if (!(Is (E, "sta") || Is (E, "stx") || Is (E, "sty") || Is (E, "stz")) ||
            (E->AM != AM65_ZP && E->AM != AM65_ABS) || (B = RegByte (E->Arg)) < 0) {
            ++I;
            continue;
        }
        Wd = (Is (E, "sta") || Is (E, "stz")) && M8[I]? 1 : 2;
        if (B + (int) Wd > 16 || !DPDeadAll (S, M8, I + 1, ((1U << Wd) - 1) << B)) {
            ++I;
            continue;
        }
        memmove (M8 + I, M8 + I + 1, CS_GetEntryCount (S) - I - 1);
        CS_DelEntry (S, I);
        ++Changes;
    }
    xfree (M8);
    return Changes;
}




/* FarIndex (oocc#109, A1): p[i], p a far pointer in a stack slot or a
** pseudo-register and i known to be from 0 to $7FFF, as parseadd and
** FarGetind leave it: p pushed, i computed, the two added on the stack and
** the sum stored to r0 to be read through:
**
**              lda     H               (the pointer: H its bank word,
**              tax                      L its low word)
**              lda     L
**              phx                     (or not: X then keeps the bank)
**              pha
**              (i into A)              (i into A, n,s past the push
**              clc                      made less by it)
**              adc     1,s             tay
**              ply                     lda     H
**              plx                     tax
**              sta     r0              lda     L
**              stx     r0+2            sta     r0
**              lda     [r0]            stx     r0+2
**                                      lda     [r0],y
**
** where p is a pseudo-register (rN: H rN+2, L rN), read in place:
**
**                                      tay
**                                      ldx     rN+2    (if X is read after)
**                                      lda     [rN],y
**
** About 25 cycles less, and p is no longer pushed: it is read where it is,
** after i. The add wrapped in 16 bits, in p's bank; [r0],y adds across all
** 24, so they reach the same byte only while p's low word plus i stays below
** $10000. It does: i is known not negative (OffsetBounded, as TableIndex has
** it: an AND with a constant below $8000, maybe shifted left), and an element
** is within its object, which never crosses a bank (spec/abi-65816.md 9.3).
** An index that may be negative (p[-1]) is added as before.
**
** What the code between (i's) may do: nothing that reads the pushed words or
** the A, X and N/Z the pointer's loads left (it loads its own), no label,
** branch, call, SEP or REP, nor anything Effect doesn't know; its pushes and
** pulls balanced; and no store but to a pseudo-register that isn't p, so that
** H and L read after hold what they held before (a store through a pointer
** might reach a parameter whose address was taken). After: Y holds i, not the
** low word pulled, C is i's (no ADC), and r0 holds p, not p + i (rN: r0 is not
** written), so Y, C and r0's three bytes must be dead. X and A and N/Z are as
** before. With A 16 bits wide throughout (AWidths).
*/

static int FarIndexEnd (CodeSeg* S, unsigned T, int Pushed)
/* True if entries T on are the add and the load: "clc; adc 1,s; ply"
** ("; plx" if Pushed is 4), "sta r0; stx r0+2; lda [r0]", none with a label
*/
{
    unsigned N = Pushed == 4? 7 : 6;
    unsigned K = T + 2;
    CodeEntry* E;
    if (T + N > CS_GetEntryCount (S) || CS_RangeHasLabel (S, T, N)) {
        return 0;
    }
    if (!Is (CS_GetEntry (S, T), "clc")) {
        return 0;
    }
    E = CS_GetEntry (S, T + 1);
    if (!Is (E, "adc") || E->AM != AM65_SR || strcmp (E->Arg, "1") != 0) {
        return 0;
    }
    if (!Is (CS_GetEntry (S, K++), "ply")) {
        return 0;
    }
    if (Pushed == 4 && !Is (CS_GetEntry (S, K++), "plx")) {
        return 0;
    }
    E = CS_GetEntry (S, K++);
    if (!Is (E, "sta") || (E->AM != AM65_ZP && E->AM != AM65_ABS) || strcmp (E->Arg, "r0") != 0) {
        return 0;
    }
    E = CS_GetEntry (S, K++);
    if (!Is (E, "stx") || (E->AM != AM65_ZP && E->AM != AM65_ABS) || strcmp (E->Arg, "r0+2") != 0) {
        return 0;
    }
    E = CS_GetEntry (S, K);
    return Is (E, "lda") && E->AM == AM65_ZP_INDL && strcmp (E->Arg, "r0") == 0;
}



static int WritesMemory (const CodeEntry* E)
/* True if E writes memory (a store, or a read-modify-write not on A) */
{
    if (Is (E, "sta") || Is (E, "stx") || Is (E, "sty") || Is (E, "stz") ||
        Is (E, "tsb") || Is (E, "trb")) {
        return 1;
    }
    return (Is (E, "inc") || Is (E, "dec") || Is (E, "asl") || Is (E, "lsr") ||
            Is (E, "rol") || Is (E, "ror")) && E->AM != AM65_ACC && E->AM != AM65_IMP;
}



static unsigned OptFarIndex (CodeSeg* S)
/* See above */
{
    unsigned Changes = 0;
    unsigned I = 3;
    unsigned char* M8;

    if ((M8 = AWidths (S)) == 0) {
        return 0;
    }
    while (I < CS_GetEntryCount (S)) {
        CodeEntry* P = CS_GetEntry (S, I);
        CodeEntry* H;
        CodeEntry* L;
        unsigned   First;               /* the pointer's first load */
        int        Pushed = 2;
        int        DP;                  /* p is rN, rN+2 */
        int        HB = -1, LB = -1;    /* their bytes, if DP */
        long       HN = 0, LN = 0;      /* their offsets, if n,s */
        unsigned   Written = 0;         /* of A, X, N/Z, by the code between */
        int        Depth = 0;
        unsigned   K, T;
        int        Ok = 1;

        if (!Is (P, "pha") || M8[I]) {
            ++I;
            continue;
        }
        K = I - 1;
        if (Is (CS_GetEntry (S, K), "phx")) {
            Pushed = 4;
            if (K < 3) {
                ++I;
                continue;
            }
            --K;
        }
        L = CS_GetEntry (S, K);
        H = CS_GetEntry (S, K - 2);
        First = K - 2;
        if (!Is (L, "lda") || !Is (CS_GetEntry (S, K - 1), "tax") || !Is (H, "lda") ||
            CS_RangeHasLabel (S, First, I - First + 1) || H->AM != L->AM) {
            ++I;
            continue;
        }
        if (L->AM == AM65_SR) {
            DP = 0;
            Ok = RTNumber (L->Arg, &LN) && RTNumber (H->Arg, &HN) && HN == LN + 2;
        } else if (L->AM == AM65_ZP || L->AM == AM65_ABS) {
            DP = 1;
            LB = RegByte (L->Arg);
            HB = RegByte (H->Arg);
            Ok = LB >= 0 && (LB & 3) == 0 && HB == LB + 2;
        } else {
            Ok = 0;
        }
        if (!Ok) {
            ++I;
            continue;
        }

        /* The code between, up to the add at depth 0 */
        for (T = I + 1; T < CS_GetEntryCount (S); ++T) {
            CodeEntry* E = CS_GetEntry (S, T);
            RegEffect  R = Effect (E);
            int        B = PushBytes (E);
            long       N;
            if (Depth == 0 && FarIndexEnd (S, T, Pushed)) {
                break;
            }
            if (CE_HasLabel (E) || (E->Info & (OF_CBRA | OF_UBRA)) != 0 || R.Stop ||
                Is (E, "jsl") || Is (E, "rtl") || Is (E, "tsc") || Is (E, "tcs") ||
                Is (E, "rep") || Is (E, "sep") || M8[T] ||
                (R.Reads & ~Written & (R_A | R_X | R_NZ)) != 0) {
                Ok = 0;
                break;
            }
            Written |= R.Writes;
            if (E->AM == AM65_SR || E->AM == AM65_SR_INDY) {
                /* not the pushed words */
                if (!RTNumber (E->Arg, &N) || (N <= Depth + Pushed && N + 1 > Depth)) {
                    Ok = 0;
                    break;
                }
            }
            if (WritesMemory (E)) {
                /* only to a pseudo-register, not p's */
                int B0 = (E->AM == AM65_ZP || E->AM == AM65_ABS)? RegByte (E->Arg) : -1;
                if (B0 < 0 || (DP && B0 + 2 > LB && B0 < LB + 4)) {
                    Ok = 0;
                    break;
                }
            }
            Depth += B;
            if (Depth < 0) {
                Ok = 0;
                break;
            }
        }
        if (!Ok || T >= CS_GetEntryCount (S) || !OffsetBounded (S, T)) {
            ++I;
            continue;
        }
        {
            unsigned End = T + (Pushed == 4? 7 : 6);    /* past the load */
            int KeepX = !RegsDead (S, End, R_X);
            if (!RegsDead (S, End, R_Y | R_C) || !DPDeadAll (S, M8, End, 0x0007)) {
                ++I;
                continue;
            }

            /* The new add and load, in place of the old */
            {
                CodeEntry* Like = CS_GetEntry (S, T);
                am_t       StAM = CS_GetEntry (S, End - 3)->AM;     /* sta r0's */
                unsigned At = End;
                CS_InsertEntry (S, NewCodeEntry (OP65_TAY, AM65_IMP, 0, 0, Like->LI), At++);
                if (DP) {
                    if (KeepX) {
                        CS_InsertEntry (S, NewCodeEntry (OP65_LDX, H->AM, H->Arg, 0, Like->LI), At++);
                    }
                    CS_InsertEntry (S, NewCodeEntry (OP65_LDA, AM65_ZP_INDLY, L->Arg, 0, Like->LI), At++);
                } else {
                    CS_InsertEntry (S, NewCodeEntry (OP65_LDA, AM65_SR, H->Arg, 0, Like->LI), At++);
                    CS_InsertEntry (S, NewCodeEntry (OP65_TAX, AM65_IMP, 0, 0, Like->LI), At++);
                    CS_InsertEntry (S, NewCodeEntry (OP65_LDA, AM65_SR, L->Arg, 0, Like->LI), At++);
                    CS_InsertEntry (S, NewCodeEntry (OP65_STA, StAM, "r0", 0, Like->LI), At++);
                    CS_InsertEntry (S, NewCodeEntry (OP65_STX, StAM, "r0+2", 0, Like->LI), At++);
                    CS_InsertEntry (S, NewCodeEntry (OP65_LDA, AM65_ZP_INDLY, "r0", 0, Like->LI), At++);
                }
                CS_DelEntries (S, T, End - T);
            }
            /* The code between: n,s past the push made less by it */
            Depth = 0;
            for (K = I + 1; K < T; ++K) {
                CodeEntry* E = CS_GetEntry (S, K);
                long N;
                if ((E->AM == AM65_SR || E->AM == AM65_SR_INDY) && RTNumber (E->Arg, &N) &&
                    N > Depth + Pushed) {
                    char Buf[32];
                    snprintf (Buf, sizeof (Buf), "%ld", N - Pushed);
                    CE_SetArg (E, Buf);
                }
                Depth += PushBytes (E);
            }
            /* The pointer's loads and push */
            CS_DelEntries (S, First, I - First + 1);
            xfree (M8);
            if ((M8 = AWidths (S)) == 0) {
                return Changes + 1;
            }
            ++Changes;
            I = First + 1;
        }
    }
    xfree (M8);
    return Changes;
}



/* LongAdd (oocc#110, A3): a 32-bit add or subtract of two longs in stack
** slots or pseudo-registers (or a constant), its sum stored to a third or in
** place (frac += step), as the templates leave it: both words through A, the
** high word kept in X and the low in Y between:
**
**              lda     H1              lda     L1
**              tax                     clc
**              lda     L1              adc     L2
**              clc                     sta     L3
**              adc     L2              lda     H1
**              tay                     adc     H2
**              txa                     sta     H3
**              adc     H2
**              tax
**              tya
**              sta     L3
**              txa
**              sta     H3
**
** (and the same with SEC and SBC): a word at a time, 26 cycles where the
** stack's are 5 each, not 45. N/Z are the high word's in both, and C the
** high word's add's; A ends as the high word, not the low, and X and Y as
** they were, so A, X and Y must be dead after. The low word is stored
** before the high words are read, so that store must not overlap them
** (H1, H2); nor anything the stack's offsets wouldn't name, so the operands
** are n,s, a pseudo-register by name, or (L2, H2) a constant. No label but
** on the first.
*/

static int OperandBytes (const CodeEntry* E, int* SR, long* At)
/* True if E's operand is memory named here: n,s (*SR, *At its offset) or a
** pseudo-register (*At its byte)
*/
{
    int B;
    if (E->AM == AM65_SR) {
        *SR = 1;
        return RTNumber (E->Arg, At);
    }
    if ((E->AM == AM65_ZP || E->AM == AM65_ABS) && (B = RegByte (E->Arg)) >= 0) {
        *SR = 0;
        *At = B;
        return 1;
    }
    return 0;
}



static int WordsApart (const CodeEntry* W, const CodeEntry* R)
/* True if the word W writes and the word R reads (a constant reads none)
** don't overlap; both named as OperandBytes has them
*/
{
    int  SW, SR;
    long AW, AR;
    if (R->AM == AM65_IMM) {
        return 1;
    }
    if (!OperandBytes (W, &SW, &AW) || !OperandBytes (R, &SR, &AR)) {
        return 0;
    }
    /* the stack and the direct page are each a process's own, apart */
    return SW != SR || AW + 2 <= AR || AR + 2 <= AW;
}



static unsigned OptLongAdd (CodeSeg* S)
/* See above */
{
    static const char* const Shape[13] = {
        "lda", "tax", "lda", 0, 0, "tay", "txa", 0, "tax", "tya", "sta", "txa", "sta"
    };
    unsigned Changes = 0;
    unsigned I = 0;

    while (I + 13 <= CS_GetEntryCount (S)) {
        CodeEntry* E[13];
        unsigned   K;
        int        Sub, SR;
        long       At;
        int        Ok = !CS_RangeHasLabel (S, I + 1, 12);

        for (K = 0; K < 13 && Ok; ++K) {
            E[K] = CS_GetEntry (S, I + K);
            Ok = Shape[K] == 0 || Is (E[K], Shape[K]);
        }
        if (!Ok) {
            ++I;
            continue;
        }
        Sub = Is (E[3], "sec");
        Ok = (Sub? Is (E[4], "sbc") && Is (E[7], "sbc") : Is (E[3], "clc") && Is (E[4], "adc") && Is (E[7], "adc")) &&
             OperandBytes (E[0], &SR, &At) && OperandBytes (E[2], &SR, &At)        &&
             OperandBytes (E[10], &SR, &At) && OperandBytes (E[12], &SR, &At)      &&
             (E[4]->AM == AM65_IMM) == (E[7]->AM == AM65_IMM)                      &&
             (E[4]->AM == AM65_IMM || (OperandBytes (E[4], &SR, &At) && OperandBytes (E[7], &SR, &At))) &&
             WordsApart (E[10], E[0]) && WordsApart (E[10], E[7])                  &&
             RegsDead (S, I + 13, R_A | R_X | R_Y);
        if (!Ok) {
            ++I;
            continue;
        }
        /* lda L1; clc; adc L2; sta L3; lda H1; adc H2; sta H3 */
        {
            CodeEntry* N = NewCodeEntry (OP65_LDA, E[2]->AM, E[2]->Arg, 0, E[2]->LI);
            CS_InsertEntry (S, N, I);
            CS_MoveLabels (S, E[0], N);
            CS_InsertEntry (S, NewCodeEntry (E[3]->OPC, AM65_IMP, 0, 0, E[3]->LI), I + 1);
            CS_InsertEntry (S, NewCodeEntry (E[4]->OPC, E[4]->AM, E[4]->Arg, 0, E[4]->LI), I + 2);
            CS_InsertEntry (S, NewCodeEntry (OP65_STA, E[10]->AM, E[10]->Arg, 0, E[10]->LI), I + 3);
            CS_InsertEntry (S, NewCodeEntry (OP65_LDA, E[0]->AM, E[0]->Arg, 0, E[0]->LI), I + 4);
            CS_InsertEntry (S, NewCodeEntry (E[7]->OPC, E[7]->AM, E[7]->Arg, 0, E[7]->LI), I + 5);
            CS_InsertEntry (S, NewCodeEntry (OP65_STA, E[12]->AM, E[12]->Arg, 0, E[12]->LI), I + 6);
            CS_DelEntries (S, I + 7, 13);
        }
        ++Changes;
        I += 7;
    }
    return Changes;
}



/* PostStep (oocc#111, A4): a post-decrement or post-increment whose old
** value is tested ("while (count--)"), as the templates leave it: the old
** value loaded, and its flags saved around the subtract and the store, or
** the value itself kept in Y and brought back:
**
**      lda     M           lda     M           lda     M       lda     M
**      php                 dec     a           tay             dec     a
**      sec                 sta     M           sec             sta     M
**      sbc     #$0001      cmp     #$FFFF      sbc     #$0001  inc     a
**      sta     M                               sta     M
**      plp                                     tya
**
** (CLC and ADC #1, INC A first, for an increment): on the direct page 12
** cycles, not 20 or 17. On the left, A is the new value in both, and CMP sets
** N and Z from the new value less the step's opposite, which is the old one:
** Z if it was 0, N its sign; C is the CMP's, not the one PLP put back, so it
** must be dead after. On the right, A is the old value in both, and INC A
** (DEC A) sets N and Z from it as TYA did; C is as before the SBC, not its
** borrow, and Y isn't the old value, so C and Y must be dead after. M is
** n,s (past PHP's byte, the store's one more), a pseudo-register or a static
** by name; it is read and written once, as before. With A 16 bits wide
** throughout, and no label but on the load.
*/

static unsigned OptPostStep (CodeSeg* S)
/* See above */
{
    unsigned Changes = 0;
    unsigned I = 0;
    unsigned char* M8;

    if ((M8 = AWidths (S)) == 0) {
        return 0;
    }
    while (I + 6 <= CS_GetEntryCount (S)) {
        CodeEntry* L  = CS_GetEntry (S, I);
        CodeEntry* Sv = CS_GetEntry (S, I + 1);
        CodeEntry* C  = CS_GetEntry (S, I + 2);
        CodeEntry* Op = CS_GetEntry (S, I + 3);
        CodeEntry* St = CS_GetEntry (S, I + 4);
        CodeEntry* Rs = CS_GetEntry (S, I + 5);
        int        Dec, Flags;
        int        Ok;
        unsigned   K;

        Flags = Is (Sv, "php") && Is (Rs, "plp");
        Ok = Is (L, "lda") && Is (St, "sta") && (Flags || (Is (Sv, "tay") && Is (Rs, "tya"))) &&
             !CS_RangeHasLabel (S, I + 1, 5) && CE_IsKnownImm (Op, 1) && St->AM == L->AM;
        Dec = Ok && Is (C, "sec") && Is (Op, "sbc");
        Ok = Ok && (Dec || (Is (C, "clc") && Is (Op, "adc")));
        for (K = I; K < I + 6 && Ok; ++K) {
            Ok = !M8[K];
        }
        if (Ok) {
            long N, NS;
            if (L->AM == AM65_SR) {
                Ok = RTNumber (L->Arg, &N) && RTNumber (St->Arg, &NS) && NS == N + (Flags? 1 : 0);
            } else if (L->AM == AM65_ZP || L->AM == AM65_ABS) {
                /* a pseudo-register, or a static by name (not a number: a device's) */
                Ok = strcmp (L->Arg, St->Arg) == 0 && L->Arg[0] != '$' && (L->Arg[0] < '0' || L->Arg[0] > '9');
            } else {
                Ok = 0;
            }
        }
        if (!Ok || !RegsDead (S, I + 6, Flags? R_C : (R_C | R_Y))) {
            ++I;
            continue;
        }
        CS_InsertEntry (S, NewCodeEntry (Dec? OP65_DEC : OP65_INC, AM65_ACC, 0, 0, Op->LI), I + 6);
        CS_InsertEntry (S, NewCodeEntry (OP65_STA, L->AM, L->Arg, 0, St->LI), I + 7);
        if (Flags) {
            CS_InsertEntry (S, NewCodeEntry (OP65_CMP, AM65_IMM, Dec? "$FFFF" : "$0001", 0, Op->LI), I + 8);
        } else {
            CS_InsertEntry (S, NewCodeEntry (Dec? OP65_INC : OP65_DEC, AM65_ACC, 0, 0, Op->LI), I + 8);
        }
        CS_DelEntries (S, I + 1, 5);
        ++Changes;
        I += 4;
        xfree (M8);
        if ((M8 = AWidths (S)) == 0) {
            return Changes;
        }
    }
    xfree (M8);
    return Changes;
}



/* BackTransfer (oocc#112, A5): a transfer straight back of what the one
** before it moved ("tay; tya", as a char loaded through a pointer is kept in
** Y over a width change that the optimizer then took out):
**
**              tay                     tay
**              tya
**
** The second goes: its register holds the value already, and the first set
** N and Z from the same 16 bits. Not with A 8 bits wide (TYA would move one
** byte and set N and Z from it, TAY from 16), nor with a label on the second.
** UnusedWrites then takes out the first if its register is dead.
*/

static unsigned OptBackTransfer (CodeSeg* S)
/* See above */
{
    static const char* const Pairs[][2] = {
        { "tay", "tya" }, { "tya", "tay" }, { "tax", "txa" }, { "txa", "tax" }, { "txy", "tyx" }, { "tyx", "txy" }
    };
    unsigned Changes = 0;
    unsigned I = 0;
    unsigned char* M8 = AWidths (S);

    if (M8 == 0) {
        return 0;
    }
    while (I + 1 < CS_GetEntryCount (S)) {
        CodeEntry* E = CS_GetEntry (S, I);
        CodeEntry* N = CS_GetEntry (S, I + 1);
        unsigned   K;
        for (K = 0; K < sizeof (Pairs) / sizeof (Pairs[0]); ++K) {
            if (Is (E, Pairs[K][0]) && Is (N, Pairs[K][1])) {
                break;
            }
        }
        if (K == sizeof (Pairs) / sizeof (Pairs[0]) || CE_HasLabel (N) || M8[I] || M8[I + 1]) {
            ++I;
            continue;
        }
        CS_DelEntry (S, I + 1);
        memmove (M8 + I + 1, M8 + I + 2, CS_GetEntryCount (S) - I - 1);
        ++Changes;
    }
    xfree (M8);
    return Changes;
}



/* DecLong (plans/r0-loop.md): "while (n--)" on a long PromoteSlots keeps in
** r4-r7, as the templates and KeepTest leave it, the test made on the old
** value and the decrement through A:
**
**      L:      lda     X               L:      lda     X
**              ora     X+2                     bne     La
**              tay                             lda     X+2
**              lda     X                       beq     Lx
**              bne     L5                      dec     X+2
**              lda     X+2             La:     dec     X
**              dec     a                       jmp     Lbody
**              sta     X+2             Lx:     dec     X+2
**              lda     #$0000                  dec     X
**      L5:     dec     a
**              sta     X
**              tya
**              bne     Lbody
**
** (17 cycles a pass, not 28). Each path decrements both words as before:
** with the low word 0 the borrow, and on the way out (n was 0) both. A
** is as before on the way out (0) but not into the body, Y not on either,
** and N/Z neither, so A, Y and N/Z must be dead on both paths; C is
** untouched by both. Only with A 16 bits wide throughout, X a register's
** first byte, L5 reached from the BNE alone, and no other labels.
*/

static unsigned OptDecLong (CodeSeg* S)
/* See above */
{
    unsigned Changes = 0;
    unsigned I = 0;
    unsigned char* M8;

    if (!HighRegs || (M8 = AWidths (S)) == 0) {
        return 0;
    }
    while (I + 13 <= CS_GetEntryCount (S)) {
        CodeEntry* E[13];
        CodeLabel* L5;
        CodeLabel* Body;
        CodeLabel* La;
        CodeLabel* Lx;
        CodeEntry* N[8];
        char Hi[16];
        unsigned K;
        int B, Ok = 1;
        for (K = 0; K < 13; ++K) {
            E[K] = CS_GetEntry (S, I + K);
            if (M8[I + K] || (K != 0 && K != 9 && CE_HasLabel (E[K]))) {
                Ok = 0;
            }
        }
        if (!Ok || !Is (E[0], "lda") || (E[0]->AM != AM65_ZP && E[0]->AM != AM65_ABS) ||
            (B = RegByte (E[0]->Arg)) < 16 || (B & 3) != 0) {
            ++I;
            continue;
        }
        snprintf (Hi, sizeof (Hi), "r%d+2", B / 4);
        L5 = E[4]->JumpTo;
        Body = E[12]->JumpTo;
        if (!Is (E[1], "ora") || strcmp (E[1]->Arg, Hi) != 0 || !Is (E[2], "tay") ||
            !Is (E[3], "lda") || strcmp (E[3]->Arg, E[0]->Arg) != 0 || E[3]->AM != E[0]->AM ||
            (E[4]->Info & OF_CBRA) == 0 || GetBranchCond (E[4]->OPC) != BC_NE || L5 == 0 ||
            L5->Owner != E[9] || CL_GetRefCount (L5) != 1 || CE_GetLabelCount (E[9]) != 1 ||
            !Is (E[5], "lda") || strcmp (E[5]->Arg, Hi) != 0 ||
            !Is (E[6], "dec") || E[6]->AM != AM65_ACC ||
            !Is (E[7], "sta") || strcmp (E[7]->Arg, Hi) != 0 ||
            !Is (E[8], "lda") || !CE_IsKnownImm (E[8], 0) ||
            !Is (E[9], "dec") || E[9]->AM != AM65_ACC ||
            !Is (E[10], "sta") || strcmp (E[10]->Arg, E[0]->Arg) != 0 ||
            !Is (E[11], "tya") ||
            (E[12]->Info & OF_CBRA) == 0 || GetBranchCond (E[12]->OPC) != BC_NE || Body == 0 ||
            !RegsDeadAll (S, CS_GetEntryIndex (S, Body->Owner), R_A | R_Y | R_NZ) ||
            !RegsDeadAll (S, I + 13, R_A | R_Y | R_NZ)) {
            ++I;
            continue;
        }
        N[1] = DPEntry (OP65_LDA, AM65_ABS, B + 2, E[0]);
        N[3] = DPEntry (OP65_DEC, AM65_ABS, B + 2, E[0]);
        N[4] = DPEntry (OP65_DEC, AM65_ABS, B, E[0]);
        N[6] = DPEntry (OP65_DEC, AM65_ABS, B + 2, E[0]);
        N[7] = DPEntry (OP65_DEC, AM65_ABS, B, E[0]);
        La = CS_GenLabel (S, N[4]);
        Lx = CS_GenLabel (S, N[6]);
        N[0] = NewCodeEntry (OP65_BNE, AM65_BRA, La->Name, La, E[4]->LI);
        N[2] = NewCodeEntry (OP65_BEQ, AM65_BRA, Lx->Name, Lx, E[4]->LI);
        N[5] = NewCodeEntry (OP65_JMP, AM65_BRA, Body->Name, Body, E[12]->LI);
        for (K = 0; K < 8; ++K) {
            CS_InsertEntry (S, N[K], I + 13 + K);
        }
        CS_DelEntries (S, I + 1, 12);
        xfree (M8);
        if ((M8 = AWidths (S)) == 0) {
            return Changes + 1;
        }
        ++Changes;
        I += 9;
    }
    xfree (M8);
    return Changes;
}



/* IncDP (plans/r0-loop.md): a word of r4-r7 stepped by one through A, as a
** pointer PromoteSlots keeps there is by p++ (its low word, as 9.5 has it),
** or an int by i++:
**
**      lda     X                       inc     X       (13 cycles to 7)
**      clc
**      adc     #$0001
**      sta     X
**
** and "sec; sbc #$0001" to DEC. Only where A and C are dead after: N/Z are the
** result's either way (V, which ADC sets and INC doesn't, is read only by a
** branch straight after a comparison's own SBC). A 16 bits wide throughout,
** and no label but on the LDA.
*/

static unsigned OptIncDP (CodeSeg* S)
/* See above */
{
    unsigned Changes = 0;
    unsigned I = 0;
    unsigned char* M8;

    if (!HighRegs || (M8 = AWidths (S)) == 0) {
        return 0;
    }
    while (I + 4 <= CS_GetEntryCount (S)) {
        CodeEntry* L  = CS_GetEntry (S, I);
        CodeEntry* C  = CS_GetEntry (S, I + 1);
        CodeEntry* Op = CS_GetEntry (S, I + 2);
        CodeEntry* St = CS_GetEntry (S, I + 3);
        int B, Inc;
        if (!Is (L, "lda") || (L->AM != AM65_ZP && L->AM != AM65_ABS) || (B = RegByte (L->Arg)) < 16 ||
            M8[I] || M8[I + 1] || M8[I + 2] || M8[I + 3] || CS_RangeHasLabel (S, I + 1, 3) ||
            !CE_IsKnownImm (Op, 1) || !Is (St, "sta") || St->AM != L->AM || strcmp (St->Arg, L->Arg) != 0) {
            ++I;
            continue;
        }
        if (Is (C, "clc") && Is (Op, "adc")) {
            Inc = 1;
        } else if (Is (C, "sec") && Is (Op, "sbc")) {
            Inc = 0;
        } else {
            ++I;
            continue;
        }
        if (!RegsDead (S, I + 4, R_A | R_C)) {
            ++I;
            continue;
        }
        CS_InsertEntry (S, DPEntry (Inc? OP65_INC : OP65_DEC, AM65_ABS, B, L), I + 4);
        CS_MoveLabels (S, L, CS_GetEntry (S, I + 4));
        CS_DelEntries (S, I, 4);
        memmove (M8 + I + 1, M8 + I + 4, CS_GetEntryCount (S) - I - 1);
        ++Changes;
        ++I;
    }
    xfree (M8);
    return Changes;
}


/* PushRead (oocc#114): a word of r4-r7 pushed and read back from the stack
** before it is pulled, as a near pointer is added to an index or stored
** through, is read where it is:
**
**      lda     r6                      lda     r6
**      pha                             ...
**      ...                             clc
**      clc                             adc     r6      (19 cycles to 6)
**      adc     1,s
**      ply
**
** The push goes; each read of it (an n,s operand on its two bytes, or its
** (n,s),y) reads the register; the n,s operands below it are 2 nearer; and
** the pull goes, or loads its register from the word where that register or
** N/Z is read after it (the same value: the word isn't written between).
** Only with A 16 bits wide at the push, no label after it, no branch, call,
** return or move of S before the pull, every push and pull between matched
** before it, nothing that writes the word's bytes (a store, an increment, a
** shift on it), and no other operand on the pushed bytes.
*/

static int ReadOnly (const CodeEntry* E)
/* True if E only reads its operand */
{
    return Is (E, "lda") || Is (E, "ldx") || Is (E, "ldy") || Is (E, "adc") || Is (E, "sbc") ||
           Is (E, "and") || Is (E, "ora") || Is (E, "eor") || Is (E, "cmp") || Is (E, "cpx") ||
           Is (E, "cpy") || Is (E, "bit");
}



static unsigned OptPushRead (CodeSeg* S)
/* See above */
{
    unsigned Changes = 0;
    unsigned I;
    unsigned char* M8;

    if (!HighRegs || (M8 = AWidths (S)) == 0) {
        return 0;
    }
    for (I = 1; I < CS_GetEntryCount (S); ++I) {
        CodeEntry* L = CS_GetEntry (S, I - 1);
        CodeEntry* E = CS_GetEntry (S, I);
        unsigned Count = CS_GetEntryCount (S);
        unsigned J, P = 0;
        int B, D = 0, Ok = 1, Reads = 0;
        if (!Is (E, "pha") || M8[I] || M8[I - 1] || CE_HasLabel (E) || !Is (L, "lda") ||
            (L->AM != AM65_ZP && L->AM != AM65_ABS) || (B = RegByte (L->Arg)) < 16 || (B & 1) != 0) {
            continue;
        }
        for (J = I + 1; J < Count && J < I + 64 && Ok && P == 0; ++J) {
            CodeEntry* X = CS_GetEntry (S, J);
            int Rb = X->Arg != 0? RegByte (X->Arg) : -1;
            int Bytes;
            long N;
            if (CE_HasLabel (X) || (X->Info & (OF_CBRA | OF_UBRA)) != 0 || Is (X, "jsl") ||
                Is (X, "rtl") || Is (X, "tsc") || Is (X, "tcs") || (Effect (X).Stop && !WidthOnly (X))) {
                Ok = 0;
                break;
            }
            if (Rb >= 0) {
                switch (X->AM) {
                    case AM65_ZP:
                    case AM65_ABS:
                        /* a write to the word's bytes */
                        if (!ReadOnly (X) && Rb < B + 2 &&
                            Rb + ((M8[J] && !Is (X, "stx") && !Is (X, "sty"))? 1 : 2) > B) {
                            Ok = 0;
                        }
                        break;
                    case AM65_ZP_IND:
                    case AM65_ZP_INDY:
                    case AM65_ZP_INDL:
                    case AM65_ZP_INDLY:
                        break;                  /* the register read, as a pointer */
                    default:
                        Ok = 0;                 /* indexed: any of its bytes */
                        break;
                }
            }
            if (X->AM == AM65_SR || X->AM == AM65_SR_INDY) {
                /* the pushed word is at D+1 and D+2 */
                if (!RTNumber (X->Arg, &N) || N < 0 || N > 255) {
                    Ok = 0;
                } else if (N == D + 1 && (X->AM == AM65_SR_INDY || ReadOnly (X))) {
                    Reads = 1;
                } else if (N > D + 2 || N + ((X->AM == AM65_SR && M8[J])? 1 : 2) <= D + 1) {
                    /* below it, or pushed after it */
                } else {
                    Ok = 0;
                }
            }
            Bytes = StackBytes (X, M8[J]);
            if (Bytes < 0 && D == 0) {
                if (Bytes == -2 && !M8[J] && (Is (X, "pla") || Is (X, "plx") || Is (X, "ply"))) {
                    P = J;
                } else {
                    Ok = 0;
                }
            } else if ((D += Bytes) < 0) {
                Ok = 0;
            }
        }
        if (!Ok || P == 0 || !Reads) {
            continue;
        }

        /* From the pull back, so that the indexes before stay */
        {
            CodeEntry* X = CS_GetEntry (S, P);
            unsigned Reg = Is (X, "pla")? R_A : (Is (X, "plx")? R_X : R_Y);
            if (RegsDead (S, P + 1, Reg | R_NZ)) {
                CS_DelEntry (S, P);
            } else {
                opc_t OPC = Reg == R_A? OP65_LDA : (Reg == R_X? OP65_LDX : OP65_LDY);
                CS_InsertEntry (S, DPEntry (OPC, AM65_ABS, B, X), P + 1);
                CS_DelEntry (S, P);
            }
        }
        D = 0;
        for (J = I + 1; J < P; ++J) {
            CodeEntry* X = CS_GetEntry (S, J);
            long N;
            int Bytes = StackBytes (X, M8[J]);
            /* X's own move of S taken now, X may be replaced below: an insn
            ** with an n,s operand pushes and pulls nothing, so D is the same
            ** for its operand either way
            */
            D += Bytes;
            if ((X->AM == AM65_SR || X->AM == AM65_SR_INDY) && RTNumber (X->Arg, &N)) {
                if (N == D + 1) {
                    CodeEntry* Y = DPEntry (X->OPC, X->AM == AM65_SR_INDY? AM65_ZP_INDY : AM65_ABS, B, X);
                    CS_InsertEntry (S, Y, J + 1);
                    CS_DelEntry (S, J);
                } else if (N > D + 2) {
                    char Buf[16];
                    snprintf (Buf, sizeof (Buf), "%d", (int) (N - 2));
                    CE_SetArg (X, Buf);
                }
            }
        }
        CS_DelEntry (S, I);
        ++Changes;
        xfree (M8);
        if ((M8 = AWidths (S)) == 0) {
            return Changes;
        }
        --I;
    }
    xfree (M8);
    return Changes;
}



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



static void MakeLong (CodeSeg* S)
/* Every branch to a local label made long: BRA to JMP, a short conditional
** branch to its long form. OptBranchDist then makes short what is in reach.
** Done this way round, sizes only shrink, so a branch judged in reach stays
** in reach (the templates' BRAs assume their targets near; the steps above
** may move them far).
*/
{
    unsigned I;
    for (I = 0; I < CS_GetEntryCount (S); ++I) {
        CodeEntry* E = CS_GetEntry (S, I);
        if (E->JumpTo == 0) {
            continue;
        }
        if (E->OPC == OP65_BRA) {
            CE_ReplaceOPC (E, OP65_JMP);
        } else if ((E->Info & OF_CBRA) != 0 && (E->Info & OF_LBRA) == 0) {
            CE_ReplaceOPC (E, MakeLongBranch (E->OPC));
        }
    }
}



static unsigned CodeSize (CodeSeg* S)
/* The estimated size of S's code */
{
    unsigned Size = 0;
    unsigned I;
    for (I = 0; I < CS_GetEntryCount (S); ++I) {
        Size += CS_GetEntry (S, I)->Size;
    }
    return Size;
}



int StepOn (const char* Name)
/* A step is on unless OOCC_OPT_OFF or --opt-off (oocc#128) names it (a list,
** any separator), for finding which one a wrong result comes from. No step's
** name is part of another's.
*/
{
    const char* Off = getenv ("OOCC_OPT_OFF");
    return (Off == 0 || strstr (Off, Name) == 0) &&
           (OptOffList == 0 || strstr (OptOffList, Name) == 0);
}



static int BranchDist (CodeSeg* S, unsigned From, CodeEntry* To)
/* The distance a branch at From covers to To, as coptjmp.c counts it: the
** sizes between, negative backward
*/
{
    unsigned TI = CS_GetEntryIndex (S, To);
    int Dist = 0;
    unsigned J;
    if (TI > From) {
        for (J = From + 1; J < TI; ++J) {
            Dist += CS_GetEntry (S, J)->Size;
        }
    } else {
        for (J = TI; J < From; ++J) {
            Dist -= CS_GetEntry (S, J)->Size;
        }
    }
    return Dist;
}



static void FitBranches (CodeSeg* S)
/* Without -O: each branch out of a short branch's reach made long (BRA to
** JMP, a conditional branch to its long form), until none grows; nothing
** else changes. A template's short branch may be moved out of reach by the
** front end (a "?:" moves its true branch's conversion after the false
** branch's code is made: plans/c3d-branch-range.md). The bound is
** coptjmp.c's, +-125, as the sizes are estimates (so a branch at 126 or 127
** is made long too).
**
** The estimates are the code entries' sizes, never less than ca65's for the
** compiler's own code; inline assembly can be more (a 6502 zero-page name
** such as sreg, absolute natively; a number above $FFFF without f:), so a
** branch around it may still be refused: an error, not wrong code. -O's
** OptBranchDist counts the same way.
*/
{
    unsigned Grown;
    do {
        unsigned I;
        Grown = 0;
        for (I = 0; I < CS_GetEntryCount (S); ++I) {
            CodeEntry* E = CS_GetEntry (S, I);
            int Dist;
            if (E->JumpTo == 0 ||
                (E->OPC != OP65_BRA && ((E->Info & OF_CBRA) == 0 || (E->Info & OF_LBRA) != 0))) {
                continue;
            }
            Dist = BranchDist (S, I, E->JumpTo->Owner);
            if (Dist >= -125 && Dist <= 125) {
                continue;
            }
            CE_ReplaceOPC (E, E->OPC == OP65_BRA? OP65_JMP : MakeLongBranch (E->OPC));
            ++Grown;
        }
    } while (Grown > 0);
}



/*****************************************************************************/
/*                 oocc#126: small static functions inlined                  */
/*****************************************************************************/



/* At -O, a call to a static function of this file whose code, less its RTL,
** is at most INLINE_LIMIT bytes is replaced by that code (the owner,
** 2026-12-19, oocc#126). compile.c's FinishCompile optimizes each function's
** callees before it (InlineCallee names them), inlines into it before its own
** RunOpt (InlineCalls), so the steps work across the inlined code, and then
** asks whether it may itself be inlined (InlineMayBe). A larger body is
** oocc#127's (-O2).
**
** What may be inlined is settled on the code, after its RunOpt, so it holds
** whatever the C was. The code is straight: no label, no branch or jump, no
** call (so no recursion, no setjmp, nothing the profiler counts as a call),
** no inline assembly, one RTL, at its end. It doesn't touch the stack: no
** push or pull, nothing reached by n,s, and S neither read nor moved, so its
** one argument is in A (and X) (spec/abi-65816.md section 3) and it has no
** locals; a variadic function (every argument on the stack) is refused by
** its type too. It names no label of its own function (Lnnnn, Mnnnn: a static
** local's is Mnnnn, numbered per function) and no callee-saved r4-r7. The
** convention (section 1) leaves the registers 16 bits and D and DBR as they
** were at its RTL, and a call may change r0-r3, Y and the flags, so what the
** caller has around the call holds around the code.
*/
#define INLINE_LIMIT    16



static int NamesOwnLabel (const char* Arg)
/* True if Arg names a function's own label (Lnnnn, Mnnnn) or r4-r7 */
{
    const char* P = Arg;
    if (Arg == 0) {
        return 0;
    }
    while (*P) {
        if ((P == Arg || !(IsAlNum (P[-1]) || P[-1] == '_')) &&
            (*P == 'L' || *P == 'M') &&
            IsXDigit (P[1]) && IsXDigit (P[2]) && IsXDigit (P[3]) && IsXDigit (P[4]) &&
            !(IsAlNum (P[5]) || P[5] == '_')) {
            return 1;
        }
        if ((P == Arg || !(IsAlNum (P[-1]) || P[-1] == '_')) &&
            P[0] == 'r' && P[1] >= '4' && P[1] <= '7' && !(IsAlNum (P[2]) || P[2] == '_')) {
            return 1;
        }
        ++P;
    }
    return 0;
}



static unsigned InsnBytes (const CodeEntry* E)
/* E's bytes as ca65 makes them: its Size is an upper bound, which counts a
** pseudo-register (r0-r7, on the direct page: spec/abi-65816.md section 5)
** as an absolute address
*/
{
    const char* A = E->Arg;
    if ((E->AM == AM65_ABS || E->AM == AM65_ABSX || E->AM == AM65_ABSY) &&
        A != 0 && A[0] == 'r' && A[1] >= '0' && A[1] <= '7' &&
        (A[2] == '\0' || A[2] == '+') && E->Size > 2) {
        return E->Size - 1;
    }
    return E->Size;
}



SymEntry* InlineCallee (const CodeEntry* E)
/* For a JSL the compiler made to a static function defined in this file and
** output, the function; else 0
*/
{
    SymEntry* Sym;
    if (E->OPC != OP65_JSL || (E->Flags & CEF_ASMLINE) != 0 ||
        E->Arg == 0 || E->Arg[0] != '_' || E->Arg[1] == '_'               ||
        (Sym = FindGlobalSym (E->Arg + 1)) == 0 || !IsTypeFunc (Sym->Type) ||
        Sym->AsmName == 0 || strcmp (Sym->AsmName, E->Arg) != 0          ||
        (Sym->Flags & SC_STORAGEMASK) != SC_STATIC                        ||
        !SymIsOutputFunc (Sym) || Sym->V.F.Seg == 0) {
        return 0;
    }
    return Sym;
}



int InlineMayBe (SymEntry* Func)
/* True if Func, its RunOpt done, may be inlined: as this section's head says */
{
    CodeSeg* S = Func->V.F.Seg->Code;
    unsigned Count = CS_GetEntryCount (S);
    unsigned Size = 0;
    unsigned I;

    if (!S->Optimize || (Func->Flags & SC_STORAGEMASK) != SC_STATIC ||
        (GetFuncDesc (Func->Type)->Flags & FD_VARIADIC) != 0 ||
        Count == 0 || CS_GetEntry (S, Count - 1)->OPC != OP65_RTL) {
        return 0;
    }
    for (I = 0; I < Count; ++I) {
        const CodeEntry* E = CS_GetEntry (S, I);
        if (CE_HasLabel (E) || E->JumpTo != 0 || (E->Flags & CEF_ASMLINE) != 0 ||
            NamesOwnLabel (E->Arg)) {
            return 0;
        }
        if (I == Count - 1) {
            break;
        }
        if ((E->Info & (OF_BRA | OF_RET | OF_CALL)) != 0 ||
            E->AM == AM65_SR || E->AM == AM65_SR_INDY) {
            return 0;
        }
        switch (E->OPC) {
            case OP65_BRK: case OP65_STP: case OP65_JMP: case OP65_JSL:
            case OP65_JSR: case OP65_RTI: case OP65_RTL: case OP65_RTS:
            case OP65_PEA: case OP65_PHA: case OP65_PHB: case OP65_PHD:
            case OP65_PHK: case OP65_PHP: case OP65_PHX: case OP65_PHY:
            case OP65_PLA: case OP65_PLB: case OP65_PLD: case OP65_PLP:
            case OP65_PLX: case OP65_PLY: case OP65_TCD: case OP65_TCS:
            case OP65_TSC: case OP65_TSX: case OP65_TXS: case OP65_XCE:
                return 0;
            default:
                break;
        }
        Size += InsnBytes (E);
        if (Size > INLINE_LIMIT) {
            return 0;
        }
    }
    return 1;
}



unsigned InlineCalls (CodeSeg* S)
/* Each JSL in S to a function InlineMayBe passed (INL_YES) replaced by its
** code less its RTL. The number replaced.
*/
{
    unsigned Count = 0;
    unsigned I = 0;
    while (I < CS_GetEntryCount (S)) {
        CodeEntry* E = CS_GetEntry (S, I);
        SymEntry* G = InlineCallee (E);
        CodeSeg* B;
        unsigned N, J;
        if (G == 0 || G == S->Func || G->V.F.Inline != INL_YES) {
            ++I;
            continue;
        }
        B = G->V.F.Seg->Code;
        N = CS_GetEntryCount (B) - 1;
        if (N == 0 && I + 1 >= CS_GetEntryCount (S)) {
            /* Nothing to take a label: the call stays (never made so) */
            ++I;
            continue;
        }
        for (J = 0; J < N; ++J) {
            const CodeEntry* F = CS_GetEntry (B, J);
            CodeEntry* C = NewCodeEntry (F->OPC, F->AM, F->Arg, 0, F->LI);
            C->Size  = F->Size;
            C->Flags = F->Flags;
            C->Num   = F->Num;
            C->Info  = F->Info;
            CS_InsertEntry (S, C, I + 1 + J);
        }
        if (N > 0 && CE_HasLabel (E)) {
            CS_MoveLabels (S, E, CS_GetEntry (S, I + 1));
        }
        CS_DelEntry (S, I);
        I += N;
        ++Count;
    }
    return Count;
}



static unsigned RunSteps (CodeSeg* S, int Promoted)
/* Each step once over S; Promoted: after PromoteSlots, which DeadScratch
** follows. The number of changes.
*/
{
    unsigned Changes = 0;
    if (StepOn ("BoolBranch"))     Changes += OptBoolBranch (S);
    if (StepOn ("KnownBranch"))    Changes += OptKnownBranch (S);
    if (StepOn ("BranchOverJump")) Changes += OptBranchOverJump (S);
    if (StepOn ("JumpCascades"))   Changes += OptJumpCascades (S);
    if (StepOn ("DeadJumps"))      Changes += OptDeadJumps (S);
    if (StepOn ("DeadCode"))       Changes += OptDeadCode (S);
    if (StepOn ("StoreLoad"))      Changes += OptStoreLoad (S);
    if (StepOn ("LoadStore"))      Changes += OptLoadStore (S);
    if (StepOn ("TableIndex"))     Changes += OptTableIndex (S);
    if (StepOn ("FarIndex"))       Changes += OptFarIndex (S);
    if (StepOn ("LongAdd"))        Changes += OptLongAdd (S);
    if (StepOn ("PostStep"))       Changes += OptPostStep (S);
    if (StepOn ("BackTransfer"))   Changes += OptBackTransfer (S);
    if (StepOn ("CmpZero"))        Changes += OptCmpZero (S);
    if (StepOn ("DupExt"))         Changes += OptDupExt (S);
    if (StepOn ("FarPointer"))     Changes += OptFarPointer (S);
    if (StepOn ("RegTrack"))       Changes += OptRegTrack (S);
    if (StepOn ("ShiftEight"))     Changes += OptShiftEight (S);
    if (StepOn ("KeepTest"))       Changes += OptKeepTest (S);
    if (StepOn ("UnreadPush"))     Changes += OptUnreadPush (S, Promoted);
    if (Promoted && StepOn ("IncDP"))       Changes += OptIncDP (S);
    if (Promoted && StepOn ("DecLong"))     Changes += OptDecLong (S);
    if (Promoted && StepOn ("PushRead"))    Changes += OptPushRead (S);
    if (Promoted && StepOn ("DeadScratch")) Changes += OptDeadScratch (S);
    if (StepOn ("UnusedWrites"))   Changes += OptUnusedWrites (S);
    if (StepOn ("DeadBank"))       Changes += OptDeadBank (S);
    return Changes;
}



void RunOpt (CodeSeg* S)
/* Run the optimizer: oocc's native one, over S until nothing changes (cc65's
** 6502 steps went with the 6502 back end: plans/clean-fork.md, unit 3).
** Without -O, branches out of reach are still made long (C3(d)): ca65 doesn't
** choose a branch's size.
*/
{
    unsigned Pass = 0;
    unsigned Changes;

    if (!S->Optimize) {
        FitBranches (S);
        return;
    }

    /* What the function's RTL reads (oocc#110) */
    RetReads = R_A | R_X;
    if (S->Func != 0 && IsTypeFunc (S->Func->Type)) {
        const Type* R = GetFuncReturnType (S->Func->Type);
        if (IsTypeVoid (R)) {
            RetReads = 0;
        } else if (!IsClassStruct (R) && SizeOf (R) <= 2) {
            RetReads = R_A;
        }
    }

    do {
        Changes = RunSteps (S, 0);
        if (++Pass > 50) {
            Internal ("The native optimizer doesn't settle");
        }
    } while (Changes > 0);

    /* Then, once, words of the stack moved into r4-r7, and the steps again
    ** (plans/r0-loop.md)
    */
    if (StepOn ("PromoteSlots") && OptPromoteSlots (S)) {
        Pass = 0;
        do {
            Changes = RunSteps (S, 1);
            if (++Pass > 50) {
                Internal ("The native optimizer doesn't settle");
            }
        } while (Changes > 0);
    }

    /* Last, each branch long or short as its distance needs: all made long,
    ** then shortened where in reach until the code stops shrinking (as no
    ** distance grows, OptBranchDist only shortens here; its count isn't the
    ** test, as it counts a BRA it leaves a BRA)
    */
    MakeLong (S);
    {
        unsigned Size = CodeSize (S), Before;
        do {
            Before = Size;
            OptBranchDist (S);
            Size = CodeSize (S);
        } while (Size < Before);
    }
}
