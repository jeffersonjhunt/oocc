/*****************************************************************************/
/*                                                                           */
/*                               codeopt816.c                                */
/*                                                                           */
/*          oocc: the optimizer for the native 65816 back end (C3(c))        */
/*                                                                           */
/*****************************************************************************/



/* oocc C3(c) (plans/c3-optimiser.md): a peephole pass over the native back
** end's code, run with -O in place of cc65's optimizer, whose steps assume the
** 6502's 8-bit registers. It runs cc65's steps that know nothing of register
** widths (jumps to the next insn, dead code, jump cascades, branch distance)
** and steps of its own on what crosses codegen816.c's templates.
**
** The native steps change what a register or a flag holds only where a scan
** forward (RegsDead) shows nothing reads it first. Their assumptions, from
** codegen816.c and spec/abi-65816.md: between templates A, X and Y are 16 bits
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
** for a static object's element (n816_addaddr_static's data bank form, then
** n816_getind with CF_DATABANK): "adc #.loword(sym)", and sym is in the data
** bank, which is DBR (9.3). The step changes no bank: before and after, the
** load is through DBR. What it changes is where 16 bits wrap (ADC at $FFFF,
** an index into the next bank), the same as in the small model, and the same
** bound (OffsetBounded) settles it: an offset not negative, and an element
** within its object, which never crosses a bank. Inline assembly with the
** pattern is read through DBR either way, as in the small model.
*/



#include <stdlib.h>
#include <string.h>

/* common */
#include "xmalloc.h"

/* cc65 */
#include "codeent.h"
#include "codeinfo.h"
#include "codeopt.h"
#include "codeopt816.h"
#include "codeseg.h"
#include "coptjmp.h"
#include "error.h"
#include "global.h"
#include "opcodes.h"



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
        /* A return: the result in A and X; nothing else is the caller's */
        R.Reads = R_A | R_X;  R.Writes = R_Y | R_NZ | R_C;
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

        R = Effect (E);
        if (R.Reads & Regs) {
            return 0;
        }
        Regs &= ~R.Writes;
        if (Regs == 0) {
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
** end of the code ends it unproven.
*/
{
    return RegsDeadAt (S, I, Regs, 4);
}



/*****************************************************************************/
/*                               The native steps                            */
/*****************************************************************************/



static unsigned OptBoolBranch (CodeSeg* S)
/* A comparison made into 0 or 1 only to be branched on (codegen816.c's Compare
** and Bool, then n816_falsejump or n816_truejump):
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
** A long, stored by n816_putlocal and loaded back by n816_getlocal:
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
** (codegen816.c's n816_addstatic or add of an address, then n816_getind):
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



static unsigned OptFarPointer (CodeSeg* S)
/* C4(e), the large data model: a pointer's high word stored to a
** pseudo-register's bank through X (n816_getlocal's or n816_getstatic's long
** load, then FarGetind's or n816_addeqind's STA, STX):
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
*/
{
    unsigned Changes = 0;
    unsigned I = 0;

    while (I + 2 < CS_GetEntryCount (S)) {
        CodeEntry* T = CS_GetEntry (S, I);
        unsigned   J = I + 1;
        int        NZ = 0;
        CodeEntry* Lo;
        CodeEntry* Hi;
        char       Buf[64];

        if (!Is (T, "tax")) {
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
        ++Changes;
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



static unsigned OptUnusedWrites (CodeSeg* S)
/* A transfer, or a load of a constant, a stack slot or a pseudo-register,
** whose every result (the register, N and Z) is dead: it goes. Loads from
** other memory stay, as reading it may matter: so does a load through a
** pseudo-register ([r0],y in the large data model; (r0),y), which reads what
** it points to, and an indexed one (as SameSlot has it).
*/
{
    unsigned Changes = 0;
    unsigned I = 0;

    while (I + 1 < CS_GetEntryCount (S)) {

        CodeEntry* E = CS_GetEntry (S, I);
        int Candidate =
            Is (E, "tax") || Is (E, "tay") || Is (E, "txa") || Is (E, "tya")   ||
            Is (E, "txy") || Is (E, "tyx")                                     ||
            ((Is (E, "lda") || Is (E, "ldx") || Is (E, "ldy"))              &&
             (E->AM == AM65_IMM || E->AM == AM65_SR                          ||
              ((E->AM == AM65_ZP || E->AM == AM65_ABS) && IsReg (E->Arg))));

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
** A by one (codegen816.c's ShiftConst), the first eight made a byte swap and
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



static int RegsDeadAll (CodeSeg* S, unsigned I, unsigned Regs)
/* RegsDead, but following every branch and jump, loops too: an insn reached
** again with no register more than it was reached with before adds no path
** that reads one (a loop that never writes Y, nor reads it, leaves Y dead).
** Anything Effect doesn't know, an indirect jump or the end of the code ends
** it unproven, as in RegsDead.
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
            F = Effect (E);
            if ((F.Reads & R) != 0) {
                Dead = 0;
                break;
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



static unsigned OptUnreadPush (CodeSeg* S)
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
** it: they keep what they held before it.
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
            unsigned J;
            if (!RegsDead (S, K + 1, Reg | R_NZ)) {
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
        if ((E->Info & (OF_CBRA | OF_UBRA)) != 0 || E->JumpTo != 0) {
            if (E->JumpTo == 0) {
                Ok = Stretch[I] == 0;
            } else {
                Ok = Stretch[CS_GetEntryIndex (S, E->JumpTo->Owner)] == Stretch[I];
            }
        }
        if (Stretch[I] != 0) {
            for (L = 0; L < CE_GetLabelCount (E) && Ok; ++L) {
                CodeLabel* Lab = CE_GetLabel (E, L);
                for (R = 0; R < CL_GetRefCount (Lab) && Ok; ++R) {
                    Ok = Stretch[CS_GetEntryIndex (S, CL_GetRef (Lab, R))] == Stretch[I];
                }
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



int StepOn816 (const char* Name)
/* A step is on unless OOCC_OPT816_OFF names it (a list, any separator), for
** finding which one a wrong result comes from. No step's name is part of
** another's.
*/
{
    const char* Off = getenv ("OOCC_OPT816_OFF");
    return Off == 0 || strstr (Off, Name) == 0;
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



void FitBranches816 (CodeSeg* S)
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



void RunOpt816 (CodeSeg* S)
/* Run the native 65816 optimizer over S, until nothing changes */
{
    unsigned Pass = 0;
    unsigned Changes;

    do {
        Changes = 0;
        if (StepOn816 ("BoolBranch"))     Changes += OptBoolBranch (S);
        if (StepOn816 ("BranchOverJump")) Changes += OptBranchOverJump (S);
        if (StepOn816 ("JumpCascades"))   Changes += OptJumpCascades (S);
        if (StepOn816 ("DeadJumps"))      Changes += OptDeadJumps (S);
        if (StepOn816 ("DeadCode"))       Changes += OptDeadCode (S);
        if (StepOn816 ("StoreLoad"))      Changes += OptStoreLoad (S);
        if (StepOn816 ("LoadStore"))      Changes += OptLoadStore (S);
        if (StepOn816 ("TableIndex"))     Changes += OptTableIndex (S);
        if (StepOn816 ("CmpZero"))        Changes += OptCmpZero (S);
        if (StepOn816 ("FarPointer"))     Changes += OptFarPointer (S);
        if (StepOn816 ("RegTrack"))       Changes += OptRegTrack (S);
        if (StepOn816 ("ShiftEight"))     Changes += OptShiftEight (S);
        if (StepOn816 ("KeepTest"))       Changes += OptKeepTest (S);
        if (StepOn816 ("UnreadPush"))     Changes += OptUnreadPush (S);
        if (StepOn816 ("UnusedWrites"))   Changes += OptUnusedWrites (S);
        if (++Pass > 50) {
            Internal ("The native optimizer doesn't settle");
        }
    } while (Changes > 0);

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
