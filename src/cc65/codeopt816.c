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
