/*****************************************************************************/
/*                                                                           */
/*                                  o816.c                                   */
/*                                                                           */
/*          OODOS 2.x's .816 program format for the ld65 linker              */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* oocc: written for oocc, stage C6(a)                                       */
/* (plans/c6-oodos-programs.md, the owner's answer 1): ld65 writes .816      */
/* itself, in one link, as oocc's native replacement for oodos's mk816.py.  */
/*                                                                           */
/* (C) 2026, Jefferson J Hunt @ OOE                                          */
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



/* The format is the OODOS 2.x Programmer's Guide's chapter 6. A file is a
** 32-byte header, a 16-byte entry per segment, the segments' bytes, and the
** relocations, 4 bytes each.
**
** Each memory area of the output file is one segment of the program: its
** bytes in memory are its ld65 segments, in order, and its bytes in the file
** are those up to the end of its last segment that isn't BSS (the loader
** zeroes the rest). A memory area of type ro is a code segment (kind 1), one
** of type rw a data segment (kind 3), or a BSS segment (kind 4) if nothing of
** it is in the file; the one holding the entry is a code segment, whatever
** its type. An empty memory area is left out, as mk816.py leaves an empty
** segment out.
**
** A segment is page-aligned, or bank-aligned when it is a whole bank or its
** memory area's first ld65 segment is aligned to a bank (the config's
** `align = $10000' or the source's `.align $10000'). Any other alignment
** above a page is refused, since the loader wouldn't keep it.
**
** The relocations come from the expressions themselves, in the way mk816.py
** finds them from whole links, but one field at a time and in one link: every
** expression a segment holds is evaluated with every segment at base 0, then
** again with one segment moved to the bases the loader may give it (BasesOf).
** A page-aligned segment is moved a page, a bank, and to the last page it may
** start on in its bank. A bank-aligned one is moved only a bank and two banks
** (the second so that a carry can't hide a change), since the loader puts it
** at a bank's start and nowhere else. A field that doesn't change is a
** constant. One that changes with exactly one segment, as an address's high
** byte (1, high), its bank byte (2, bank) or a 24-bit address (3, long) does,
** is relocated against that segment, and holds its value at base 0: the
** address less the segment's base, as the format has it. Anything else is
** refused, with the reason and the module and line it comes from.
**
** So a 16-bit address into a bank-aligned segment, and its high byte, are
** constants, written with no relocation: wherever the loader puts the segment
** they hold the same (plans/o816-bank-relocs.md, oodos's ask). Its bank byte
** is still relocated (bank), and so is a 24-bit address into it (long). A
** page-aligned segment's fields are relocated as they always were. A value
** that a bank-aligned segment changes only above its field (a branch to
** another segment, an unmasked difference) is constant for that segment
** alone, but with a second segment it is refused, as a field that moves with
** two is.
**
** That is a test at those few bases, not a proof: a field that uses an
** address other than linearly can look constant at all of them and be
** written as it is, unrelocated. `^sym >> 1` is one: a bank of 0 or 1 gives
** 0 either way. mk816.py, comparing whole links at its own bases, has the same
** limit. No compiler output does this; hand-written assembly should not.
**
** A data segment (rw) whose bytes in memory are whole pages gets one byte of
** BSS more (spec/abi-65816.md 9.3: see SetupSegments), but for a BSS segment
** of exactly a bank that holds no C module's bytes (hand-written assembly's).
*/



#include <stdio.h>
#include <string.h>
#include <errno.h>

/* common */
#include "coll.h"
#include "print.h"
#include "xmalloc.h"
#include "xsprintf.h"

/* ld65 */
#include "config.h"
#include "error.h"
#include "exports.h"
#include "expr.h"
#include "fileio.h"
#include "global.h"
#include "memarea.h"
#include "o816.h"
#include "objdata.h"
#include "segments.h"
#include "spool.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* The format's numbers (chapter 6) */
#define HDR_SIZE        32u
#define SEG_SIZE        16u
#define REL_SIZE        4u
#define VERSION         1u
#define CPU_65816       1u
#define SEGS_MAX        16u
#define KIND_CODE       1u
#define KIND_DATA       3u
#define KIND_BSS        4u
#define SF_ONEBANK      0x01u
#define ALIGN_PAGE      8u
#define ALIGN_BANK      16u
#define R_HIGH          1u
#define R_BANK          2u
#define R_LONG          3u
#define BANK            0x10000UL
#define PAGE            0x100UL

/* One segment of the program: a memory area of the output file */
typedef struct O816Seg O816Seg;
struct O816Seg {
    MemoryArea*     M;          /* Its memory area */
    unsigned long   Start;      /* The area's start as ld65 placed it */
    unsigned long   FileBytes;  /* Its bytes in the file */
    unsigned long   MemBytes;   /* Its bytes in memory */
    unsigned long   FileOffs;   /* Where they are in the file */
    unsigned        Kind;       /* KIND_xxx */
    unsigned        Align;      /* ALIGN_PAGE or ALIGN_BANK */
};

/* One relocation */
typedef struct O816Reloc O816Reloc;
struct O816Reloc {
    unsigned        Offs;       /* The field's offset in its segment */
    unsigned char   Seg;        /* Its segment */
    unsigned char   Kind;       /* R_xxx */
    unsigned char   Target;     /* The segment whose address it holds */
};

/* The format's description */
struct O816Desc {
    Import*         Entry;      /* The symbol the program starts at, or 0 */
    unsigned        DataBank;   /* The data bank's memory area's name, or INVALID_STRING_ID */
    ExprNode*       Stack;      /* The stack's bytes, or 0 */
    ExprNode*       DP;         /* The direct page's bytes, or 0 */

    /* While a file is written */
    FILE*           F;
    const char*     Filename;
    unsigned        Undef;      /* Unresolved externals */
    unsigned        Count;      /* Segments */
    O816Seg         Segs[SEGS_MAX];
    unsigned        Cur;        /* The segment being written */
    unsigned long   SegOffs;    /* The ld65 segment's offset in it */
    O816Reloc*      Relocs;
    unsigned        RelocCount;
    unsigned        RelocMax;
};



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



O816Desc* NewO816Desc (void)
/* Create a new .816 format descriptor */
{
    O816Desc* D = xmalloc (sizeof (O816Desc));
    memset (D, 0, sizeof (O816Desc));
    D->DataBank = INVALID_STRING_ID;
    return D;
}



void FreeO816Desc (O816Desc* D)
/* Free a .816 format descriptor */
{
    xfree (D->Relocs);
    xfree (D);
}



void O816SetEntry (O816Desc* D, Import* Entry)
/* Set the symbol the program starts at */
{
    D->Entry = Entry;
}



void O816SetDataBank (O816Desc* D, unsigned MemName)
/* Set the memory area whose bank is the data bank at the start */
{
    D->DataBank = MemName;
}



void O816SetStack (O816Desc* D, ExprNode* Stack)
/* Set the expression giving the stack's bytes */
{
    D->Stack = Stack;
}



void O816SetDirectPage (O816Desc* D, ExprNode* DP)
/* Set the expression giving the direct page's bytes */
{
    D->DP = DP;
}



static void Shift (MemoryArea* M, long Delta)
/* Move a memory area and the segments that run in it by Delta */
{
    unsigned I;
    M->Start = (unsigned long) ((long) M->Start + Delta);
    for (I = 0; I < CollCount (&M->SegList); ++I) {
        SegDesc* S = CollAtUnchecked (&M->SegList, I);
        if (S->Run == M) {
            S->Seg->PC = (unsigned long) ((long) S->Seg->PC + Delta);
        }
    }
}



static unsigned long FieldAt (O816Desc* D, unsigned Seg, long Base, ExprNode* E, unsigned long Mask)
/* E's value, truncated to its field, with segment Seg at Base (the others at 0) */
{
    unsigned long V;
    Shift (D->Segs[Seg].M, Base);
    V = (unsigned long) GetExprVal (E) & Mask;
    Shift (D->Segs[Seg].M, -Base);
    return V;
}



static unsigned PagesOf (unsigned long Bytes)
/* The pages that hold Bytes */
{
    return (unsigned) ((Bytes + PAGE - 1) / PAGE);
}



static long LastPage (const O816Seg* S)
/* The last page a segment may start on in its bank, as an offset in it */
{
    return (long) ((256 - PagesOf (S->MemBytes)) * PAGE);
}



static unsigned BasesOf (const O816Seg* S, int Find, long* Bases)
/* The bases besides 0 at which a segment is tried, in Bases; returns their
** count. A bank-aligned segment, which the loader puts only at a bank's
** start: a bank up, and two (so that a carry into a byte can't hide). A
** page-aligned one, to find whether a field moves with it (Find): a page up,
** a bank up and its last page; to find how: a page up, its last page, a bank
** up, and both.
*/
{
    long Last = LastPage (S);
    if (S->Align == ALIGN_BANK) {
        Bases[0] = (long) BANK;
        Bases[1] = 2 * (long) BANK;
        return 2;
    }
    if (Find) {
        Bases[0] = (long) PAGE;
        Bases[1] = (long) BANK;
        Bases[2] = Last;
        return 3;
    }
    Bases[0] = (long) PAGE;
    Bases[1] = Last;
    Bases[2] = (long) BANK;
    Bases[3] = (long) BANK + Last;
    return 4;
}



static unsigned long Predict (unsigned long F0, unsigned Size, unsigned Kind, unsigned Byte, long Base)
/* The field a relocation of Kind at Byte gives, from F0 at base 0, with its
** target at Base
*/
{
    unsigned long Mask = (Size == 4)? 0xFFFFFFFFUL : ((1UL << (8 * Size)) - 1);
    unsigned long Add;
    unsigned Shift8 = 8 * Byte;
    unsigned long B;

    switch (Kind) {
        case R_HIGH:
            /* The byte gains the page; its sum keeps 8 bits */
            Add = ((unsigned long) Base >> 8) & 0xFF;
            B = ((F0 >> Shift8) + Add) & 0xFF;
            return ((F0 & ~(0xFFUL << Shift8)) | (B << Shift8)) & Mask;
        case R_BANK:
            Add = ((unsigned long) Base >> 16) & 0xFF;
            B = ((F0 >> Shift8) + Add) & 0xFF;
            return ((F0 & ~(0xFFUL << Shift8)) | (B << Shift8)) & Mask;
        case R_LONG:
            /* The 24 bits gain the address, the carry going into the bank */
            B = ((F0 & 0xFFFFFFUL) + (unsigned long) Base) & 0xFFFFFFUL;
            return ((F0 & ~0xFFFFFFUL) | B) & Mask;
        default:
            Internal ("O816 Predict: kind %u", Kind);
            return 0;
    }
}



static void AddReloc (O816Desc* D, unsigned long Offs, unsigned Kind, unsigned Target)
/* Remember a relocation in the segment being written */
{
    O816Reloc* R;
    if (D->RelocCount == D->RelocMax) {
        D->RelocMax = D->RelocMax? D->RelocMax * 2 : 256;
        D->Relocs = xrealloc (D->Relocs, D->RelocMax * sizeof (O816Reloc));
    }
    R = D->Relocs + D->RelocCount++;
    R->Offs   = (unsigned) Offs;
    R->Seg    = (unsigned char) D->Cur;
    R->Kind   = (unsigned char) Kind;
    R->Target = (unsigned char) Target;
}



static unsigned O816WriteExpr (ExprNode* E, int Signed, unsigned Size,
                               unsigned long Offs, void* Data)
/* Called from SegWrite for an expression: write its field, and its relocation
** if it has one
*/
{
    /* The relocations a field of each size may have, tried in order, each a
    ** kind at a byte, one or two: a byte that is a high byte or a bank byte; a
    ** word that is an address (its high byte relocated), a bank (its low byte:
    ** LDY #^x with 16-bit Y), a high byte (its low byte: LDX #>x), or a high
    ** byte and the bank above it (PEA ^x * $100 + >x, farmove.inc's JML); three
    ** or four bytes that are a 24-bit address (a fourth byte stays as it is)
    */
    static const unsigned char Kinds[4][4][2][2] = {
        { { { R_HIGH, 0 } }, { { R_BANK, 0 } } },
        { { { R_HIGH, 1 } }, { { R_BANK, 0 } }, { { R_HIGH, 0 } }, { { R_HIGH, 0 }, { R_BANK, 1 } } },
        { { { R_LONG, 0 } } },
        { { { R_LONG, 0 } } },
    };
    static char     Why[200];
    O816Desc*       D = Data;
    unsigned long   Mask = (Size == 4)? 0xFFFFFFFFUL : ((1UL << (8 * Size)) - 1);
    unsigned long   F0;
    unsigned long   V0;
    unsigned        Target = SEGS_MAX;
    unsigned        Moves = SEGS_MAX;
    unsigned        I;
    unsigned        K;

    CHECK (Size >= 1 && Size <= 4);

    /* Which segments it moves with: each moved to the bases the loader may
    ** give it. A bank-aligned segment moved a bank may change the value only
    ** above the field (a branch or a difference to another segment, where
    ** the field holds the low bits of a value that also moves with it): the
    ** field stays as it is for that segment alone, but not with another
    ** that moves too, so the value as a whole is compared for it, and a
    ** value that moves with two segments, in its field or above, is refused
    */
    F0 = (unsigned long) GetExprVal (E) & Mask;
    V0 = (unsigned long) GetExprVal (E) & 0xFFFFFFFFUL;
    for (I = 0; I < D->Count; ++I) {
        long     Bases[4];
        unsigned N = BasesOf (D->Segs + I, 1, Bases);
        unsigned B;
        int      InField;
        for (B = 0; B < N; ++B) {
            if (FieldAt (D, I, Bases[B], E, Mask) != F0) {
                break;
            }
        }
        InField = (B < N);
        if (!InField && D->Segs[I].Align == ALIGN_BANK) {
            for (B = 0; B < N; ++B) {
                if (FieldAt (D, I, Bases[B], E, 0xFFFFFFFFUL) != V0) {
                    break;
                }
            }
        }
        if (B < N) {
            if (Moves != SEGS_MAX) {
                xsprintf (Why, sizeof (Why), "it moves with the addresses of two segments, %s and %s",
                          GetString (D->Segs[Moves].M->Name), GetString (D->Segs[I].M->Name));
                SegExprWhy = Why;
                return SEG_EXPR_NOT_RELOCATABLE;
            }
            Moves = I;
            if (InField) {
                Target = I;
            }
        }
    }

    /* A constant: written as ld65 writes any, its range checked */
    if (Target == SEGS_MAX) {
        return SegWriteConstExpr (D->F, E, Signed, Size);
    }

    /* The first kind that gives the field at every base the loader may choose
    ** for its segment (BasesOf)
    */
    for (K = 0; K < 4 && Kinds[Size-1][K][0][0] != 0; ++K) {
        const unsigned char (*R)[2] = Kinds[Size-1][K];
        long     Bases[4];
        unsigned N = BasesOf (D->Segs + Target, 0, Bases);
        unsigned B;
        for (B = 0; B < N; ++B) {
            unsigned long P = Predict (F0, Size, R[0][0], R[0][1], Bases[B]);
            if (R[1][0] != 0) {
                P = Predict (P, Size, R[1][0], R[1][1], Bases[B]);
            }
            if (FieldAt (D, Target, Bases[B], E, Mask) != P) {
                break;
            }
        }
        if (B == N) {
            WriteVal (D->F, F0, Size);
            if (R[1][0] != 0 && D->SegOffs + Offs > 0) {
                /* A high byte with the bank above it is a 24-bit address
                ** whose low byte is the byte before, as mk816.py and the
                ** format's chapter 6 see it: a long relocation there gives
                ** the same bytes (the base's low byte is 0, and the carry
                ** never reaches the bank within one), and one record
                */
                AddReloc (D, D->SegOffs + Offs - 1, R_LONG, Target);
            } else {
                /* A high byte with the bank above it at a segment's first
                ** byte: both, but for a bank-aligned target, whose high
                ** byte the loader can't change
                */
                if (R[0][0] != R_HIGH || D->Segs[Target].Align != ALIGN_BANK) {
                    AddReloc (D, D->SegOffs + Offs + R[0][1], R[0][0], Target);
                }
                if (R[1][0] != 0) {
                    AddReloc (D, D->SegOffs + Offs + R[1][1], R[1][0], Target);
                }
            }
            return SEG_EXPR_OK;
        }
    }
    xsprintf (Why, sizeof (Why), "a %u-byte field that moves with segment %s, but not as an address's "
              "high byte, bank byte or 24 bits do", Size, GetString (D->Segs[Target].M->Name));
    SegExprWhy = Why;
    return SEG_EXPR_NOT_RELOCATABLE;
}



static int O816Unresolved (unsigned Name attribute ((unused)), void* D)
/* Called if an unresolved symbol is encountered */
{
    ((O816Desc*) D)->Undef++;
    return 0;
}



static void CheckAlign (const SegDesc* SD, const MemoryArea* M, unsigned long Rel, unsigned long A,
                        unsigned* Align)
/* An alignment of a segment (the config's or its objects'), which the loader
** must keep wherever it puts the memory area: one that divides a page, kept
** by every placement, or a bank, at the area's first byte, which makes the
** .816 segment bank-aligned. Anything else is refused, and so is a segment
** that isn't on its alignment in its area (a source's `.align' that the
** config doesn't give: ld65 only warns).
*/
{
    if (A <= 1) {
        return;
    }
    if (PAGE % A != 0 && A != BANK) {
        Error ("Segment `%s' is aligned to $%lX: the loader keeps a page's alignment at most, "
               "or a bank's at a memory area's start", GetString (SD->Name), A);
    }
    if (A == BANK && Rel != 0) {
        Error ("Segment `%s' is aligned to a bank, $%lX bytes into memory area `%s': the loader keeps "
               "a bank's alignment only at a memory area's start", GetString (SD->Name), Rel,
               GetString (M->Name));
    }
    if (Rel % A != 0) {
        Error ("Segment `%s' is aligned to $%lX, but starts $%lX bytes into memory area `%s', "
               "not on its alignment", GetString (SD->Name), A, Rel, GetString (M->Name));
    }
    if (A == BANK) {
        *Align = ALIGN_BANK;
    }
}



static int HoldsC (const MemoryArea* M)
/* Whether a module compiled from C has bytes in a memory area: cc65's native
** output imports its model's marker, __oocc_model_medium or
** __oocc_model_large (spec/abi-65816.md 9.1; 1.0's MEDIUM objects
** __oocc_model_small), in every module, whatever it holds (a library's
** assembly may too, which only makes this stricter)
*/
{
    unsigned Small = GetStringId ("__oocc_model_small");
    unsigned Medium = GetStringId ("__oocc_model_medium");
    unsigned Large = GetStringId ("__oocc_model_large");
    unsigned J, K, L;

    for (J = 0; J < CollCount (&M->SegList); ++J) {
        const SegDesc* SD = CollConstAt (&M->SegList, J);
        for (K = 0; K < CollCount (&SD->Seg->Sections); ++K) {
            const Section* Sec = CollConstAt (&SD->Seg->Sections, K);
            if (Sec->Obj == 0 || Sec->Size == 0) {
                continue;
            }
            for (L = 0; L < CollCount (&Sec->Obj->Imports); ++L) {
                const Import* I = CollConstAt (&Sec->Obj->Imports, L);
                if (I->Name == Small || I->Name == Medium || I->Name == Large) {
                    return 1;
                }
            }
        }
    }
    return 0;
}



static void SetupSegments (O816Desc* D, File* F)
/* Each memory area of the file a segment, its sizes and its kind */
{
    unsigned I, J;

    D->Count = 0;
    for (I = 0; I < CollCount (&F->MemoryAreas); ++I) {
        MemoryArea*     M = CollAtUnchecked (&F->MemoryAreas, I);
        unsigned long   FileEnd = 0;
        unsigned long   MemEnd = 0;
        unsigned        Align = ALIGN_PAGE;
        O816Seg*        S;

        if ((M->Start & (PAGE - 1)) != 0) {
            Error ("Memory area `%s' starts at $%06lX: a .816 segment starts on a page",
                   GetString (M->Name), M->Start);
        }
        if (M->Flags & MF_FILL) {
            Error ("Memory area `%s' has `fill': a .816 segment's end is zeroed by the loader",
                   GetString (M->Name));
        }
        for (J = 0; J < CollCount (&M->SegList); ++J) {
            SegDesc*        SD = CollAtUnchecked (&M->SegList, J);
            unsigned long   Rel = SD->Seg->PC - M->Start;
            if (SD->Load != SD->Run) {
                Error ("Segment `%s' loads in one memory area and runs in another: a .816 segment is "
                       "loaded where it runs", GetString (SD->Name));
            }
            CheckAlign (SD, M, Rel, SD->RunAlignment, &Align);
            CheckAlign (SD, M, Rel, SD->Seg->Alignment, &Align);
            if (Rel < MemEnd) {
                Error ("Segment `%s' overlaps the one before it in memory area `%s'",
                       GetString (SD->Name), GetString (M->Name));
            }
            MemEnd = Rel + SD->Seg->Size;
            if ((SD->Flags & SF_BSS) == 0 && SD->Seg->Size > 0) {
                FileEnd = MemEnd;
            }
        }
        if (MemEnd == 0) {
            /* Empty: no segment, and nothing can point into it */
            for (J = 0; J < CollCount (&M->SegList); ++J) {
                SegDesc* SD = CollAtUnchecked (&M->SegList, J);
                SD->Seg->Dumped = 1;
            }
            continue;
        }
        if ((M->Flags & MF_RO) == 0 && (MemEnd & (PAGE - 1)) == 0 &&
            !(MemEnd == BANK && FileEnd == 0 && !HoldsC (M))) {
            /* The loader may put a segment on any page of a bank, its last
            ** page too. A data segment of whole pages could then end on the
            ** bank's last byte, and its last C object with it, which
            ** spec/abi-65816.md 9.3 forbids (a pointer one past it would wrap
            ** to the bank's start, 9.5). One byte of BSS more keeps every
            ** object off that byte. A code segment (ro) isn't padded: oodos.cfg
            ** puts RODATA, like all C data, in the rw data area.
            **
            ** A BSS segment of exactly a bank (nothing of it in the file) of
            ** hand-written assembly isn't padded: it can only be loaded as a
            ** whole bank, and a byte more wouldn't fit (oodos's BLKT.816 has
            ** one, its BUF). One with a C module's bytes is, and so refused
            ** below: its last object's end would wrap.
            */
            ++MemEnd;
        }
        if (MemEnd > BANK) {
            Error ("Memory area `%s' holds %lu bytes: a .816 segment is at most 65,536, within a bank, "
                   "and a data segment's last byte is kept free (but for a whole bank of assembly's BSS)",
                   GetString (M->Name), MemEnd);
        }
        if (D->Count == SEGS_MAX) {
            Error ("More than %u segments with bytes in `%s'", SEGS_MAX, D->Filename);
        }
        S = D->Segs + D->Count++;
        S->M         = M;
        S->Start     = M->Start;
        S->FileBytes = FileEnd;
        S->MemBytes  = MemEnd;
        S->Kind      = (M->Flags & MF_RO)? KIND_CODE : (FileEnd? KIND_DATA : KIND_BSS);
        S->Align     = (PagesOf (MemEnd) == 256)? ALIGN_BANK : Align;
    }
    if (D->Count == 0) {
        Error ("Nothing to write to `%s'", D->Filename);
    }
}



static void WriteSegment (O816Desc* D, unsigned I)
/* Write a segment's bytes in the file */
{
    O816Seg*        S = D->Segs + I;
    MemoryArea*     M = S->M;
    unsigned long   Addr = 0;
    unsigned        J;

    D->Cur = I;
    Print (stdout, 1, "  Dumping `%s'\n", GetString (M->Name));
    for (J = 0; J < CollCount (&M->SegList) && Addr < S->FileBytes; ++J) {
        SegDesc*        SD = CollAtUnchecked (&M->SegList, J);
        unsigned long   Rel = SD->Seg->PC - M->Start;

        Print (stdout, 1, "    Writing `%s'\n", GetString (SD->Name));
        WriteMult (D->F, M->FillVal, Rel - Addr);
        if (SD->Flags & SF_BSS) {
            /* BSS before a segment with bytes: zeroes in the file */
            WriteMult (D->F, 0, SD->Seg->Size);
        } else {
            D->SegOffs = Rel;
            SegWrite (D->Filename, D->F, SD->Seg, O816WriteExpr, D);
        }
        SD->Seg->Dumped = 1;
        Addr = Rel + SD->Seg->Size;
    }
    for (; J < CollCount (&M->SegList); ++J) {
        SegDesc* SD = CollAtUnchecked (&M->SegList, J);
        SD->Seg->Dumped = 1;
    }
}



static unsigned SegmentOf (O816Desc* D, ExprNode* E, const char* What)
/* The one segment an address moves with */
{
    unsigned I;
    unsigned Seg = SEGS_MAX;
    unsigned long V = (unsigned long) GetExprVal (E);
    for (I = 0; I < D->Count; ++I) {
        if (FieldAt (D, I, (long) BANK, E, 0xFFFFFFFFUL) != V) {
            if (Seg != SEGS_MAX) {
                Error ("%s moves with two segments' addresses", What);
            }
            Seg = I;
        }
    }
    if (Seg == SEGS_MAX) {
        Error ("%s isn't an address in a segment of `%s'", What, D->Filename);
    }
    return Seg;
}



static int CmpReloc (const void* A, const void* B)
/* Relocations in the order of their segments and fields */
{
    const O816Reloc* L = A;
    const O816Reloc* R = B;
    if (L->Seg != R->Seg) {
        return L->Seg < R->Seg? -1 : 1;
    }
    return (L->Offs < R->Offs)? -1 : (L->Offs > R->Offs);
}



void O816WriteTarget (O816Desc* D, File* F)
/* Write a .816 output file */
{
    unsigned        I;
    unsigned long   Offs;
    unsigned        EntrySeg;
    unsigned long   EntryOffs;
    unsigned        DBR;
    long            Stack = 0;
    long            DP = 0;
    unsigned long   RelocOffs;

    D->Filename = GetString (F->Name);
    D->RelocCount = 0;

    /* Every symbol resolved */
    D->Undef = 0;
    CheckUnresolvedImports (O816Unresolved, D);
    if (D->Undef > 0) {
        Error ("%u unresolved external(s) found - cannot create output file", D->Undef);
    }
    if (D->Entry == 0) {
        Error ("No entry for `%s': the config's FORMATS needs `o816: entry = SYMBOL'", D->Filename);
    }

    /* The segments, and where their bytes go in the file */
    SetupSegments (D, F);
    Offs = HDR_SIZE + SEG_SIZE * D->Count;
    for (I = 0; I < D->Count; ++I) {
        D->Segs[I].FileOffs = D->Segs[I].FileBytes? Offs : 0;
        Offs += D->Segs[I].FileBytes;
    }
    RelocOffs = Offs;

    /* The header's numbers, which don't depend on where the segments are */
    if (D->Stack) {
        Stack = GetExprVal (D->Stack);
        if (Stack < O816_STACK_MIN || Stack > O816_STACK_MAX) {
            Error ("The stack's size, %ld bytes, is outside %u to %u", Stack, O816_STACK_MIN, O816_STACK_MAX);
        }
    }
    if (D->DP) {
        DP = GetExprVal (D->DP);
        if (DP < 1 || DP > 256) {
            Error ("The direct page's size, %ld bytes, is outside 1 to 256", DP);
        }
    }

    /* Every segment at base 0 while the file is written, so that every field
    ** holds its address less its segment's base
    */
    for (I = 0; I < D->Count; ++I) {
        Shift (D->Segs[I].M, -(long) D->Segs[I].Start);
    }

    /* Where it starts, and the data bank */
    {
        ExprNode* Entry = D->Entry->Exp->Expr;
        if (Entry == 0) {
            Error ("The entry isn't an address in `%s'", D->Filename);
        }
        EntrySeg = SegmentOf (D, Entry, "The entry");
        EntryOffs = (unsigned long) GetExprVal (Entry);
        /* The memory area holding the entry is code, whatever its type: one
        ** rw area may hold a program's code and its data, with the data bank
        ** its own (oodos's prog1.cfg; plans/o816-layouts.md, answer 2)
        */
        D->Segs[EntrySeg].Kind = KIND_CODE;
        if (EntryOffs >= D->Segs[EntrySeg].FileBytes) {
            Error ("The entry, `%s' + $%04lX, isn't in a code segment's bytes",
                   GetString (D->Segs[EntrySeg].M->Name), EntryOffs);
        }
    }
    DBR = SEGS_MAX;
    if (D->DataBank != INVALID_STRING_ID) {
        for (I = 0; I < D->Count; ++I) {
            if (D->Segs[I].M->Name == D->DataBank) {
                DBR = I;
            }
        }
        if (DBR == SEGS_MAX) {
            Error ("The data bank, `%s', isn't a memory area with bytes in `%s'",
                   GetString (D->DataBank), D->Filename);
        }
    } else {
        /* As mk816.py's default: the first data segment, else BSS, else the first */
        static const unsigned Pref[] = { KIND_DATA, KIND_BSS, KIND_CODE };
        unsigned P;
        for (P = 0; P < 3 && DBR == SEGS_MAX; ++P) {
            for (I = 0; I < D->Count && DBR == SEGS_MAX; ++I) {
                if (D->Segs[I].Kind == Pref[P]) {
                    DBR = I;
                }
            }
        }
    }

    /* The file */
    D->F = fopen (D->Filename, "wb");
    if (D->F == 0) {
        Error ("Cannot open `%s': %s", D->Filename, strerror (errno));
    }
    Print (stdout, 1, "Opened `%s'...\n", D->Filename);
    WriteMult (D->F, 0, HDR_SIZE + SEG_SIZE * D->Count);
    for (I = 0; I < D->Count; ++I) {
        WriteSegment (D, I);
    }
    if ((unsigned long) ftell (D->F) != RelocOffs) {
        Internal ("O816: the segments' bytes end at %ld, not %lu", ftell (D->F), RelocOffs);
    }
    qsort (D->Relocs, D->RelocCount, sizeof (O816Reloc), CmpReloc);
    for (I = 0; I < D->RelocCount; ++I) {
        const O816Reloc* R = D->Relocs + I;
        Write16 (D->F, R->Offs);
        Write8 (D->F, R->Seg);
        Write8 (D->F, (unsigned) (R->Kind << 6) | R->Target);
    }

    /* The header and the segment table */
    fseek (D->F, 0, SEEK_SET);
    WriteData (D->F, "O816", 4);
    Write16 (D->F, HDR_SIZE);
    Write16 (D->F, VERSION);
    Write16 (D->F, 0);                          /* flags */
    Write8 (D->F, CPU_65816);
    Write8 (D->F, D->Count);
    Write8 (D->F, EntrySeg);
    Write8 (D->F, DBR);
    Write16 (D->F, (unsigned) EntryOffs);
    Write16 (D->F, (unsigned) Stack);
    Write16 (D->F, (unsigned) DP);
    Write32 (D->F, D->RelocCount);
    Write32 (D->F, D->RelocCount? RelocOffs : 0);
    Write32 (D->F, 0);                          /* reserved */
    for (I = 0; I < D->Count; ++I) {
        const O816Seg* S = D->Segs + I;
        Write8 (D->F, S->Kind);
        Write8 (D->F, SF_ONEBANK);
        Write8 (D->F, S->Align);
        Write8 (D->F, 0);
        Write32 (D->F, S->MemBytes);
        Write32 (D->F, S->FileBytes);
        Write32 (D->F, S->FileOffs);
    }
    if (fclose (D->F) != 0) {
        Error ("Cannot write to `%s': %s", D->Filename, strerror (errno));
    }
    D->F = 0;

    /* The segments back where ld65 placed them, for the map and the labels */
    for (I = 0; I < D->Count; ++I) {
        Shift (D->Segs[I].M, (long) D->Segs[I].Start);
    }
    Print (stdout, 1, "  %u segments, %u relocations\n", D->Count, D->RelocCount);
    D->Filename = 0;
}
