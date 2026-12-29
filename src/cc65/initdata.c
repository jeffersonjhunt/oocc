/*****************************************************************************/
/*                                                                           */
/*                                initdata.c                                 */
/*                                                                           */
/*                    Parse and generate initializer data                    */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 1998-2015, Ullrich von Bassewitz                                      */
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



#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

/* common */
#include "addrsize.h"
#include "coll.h"
#include "mmodel.h"
#include "shift.h"
#include "xmalloc.h"

/* cc65 */
#include "anonname.h"
#include "asmcode.h"
#include "asmlabel.h"
#include "codegen.h"
#include "datatype.h"
#include "declattr.h"
#include "error.h"
#include "expr.h"
#include "exprdesc.h"
#include "funcdesc.h"
#include "function.h"
#include "global.h"
#include "litpool.h"
#include "objcclass.h"
#include "loadexpr.h"
#include "pragma.h"
#include "scanner.h"
#include "segments.h"
#include "seqpoint.h"
#include "shift.h"
#include "stackptr.h"
#include "standard.h"
#include "symtab.h"
#include "typeconv.h"
#include "initdata.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



typedef struct StructInitData StructInitData;
struct StructInitData {
    unsigned    Size;                   /* Size of struct */
    unsigned    Offs;                   /* Current offset in struct */
    uint32_t    BitVal;                 /* Summed up bit-field value (oocc: the
                                        ** host's 32 bits, an unsigned's 16 on
                                        ** the 65816)
                                        */
    unsigned    ValBits;                /* Valid bits in Val */
    unsigned    SkipBits;               /* oocc#122: low bits of the first
                                        ** byte that aren't this run's (a
                                        ** bit-field designated in the middle
                                        ** of its byte)
                                        */
};



/* oocc#122: an initializer's image. Designators ({ [3] = 3, [1] = 1 }, .y
** before .x, a later one over an earlier one) give an object's elements out
** of order, so an initializer is held, piece by piece at its offset, until
** its last '}', and then written out in offset order by the calls that
** output each piece: g_defdata, g_defbytes and g_zerobytes, as they were made
** before. An initializer without designators gives its pieces in order with
** none over another, so it is written exactly as when each was output as it
** was read.
*/
typedef enum {
    IP_DATA,                            /* An address: g_defdata's label */
    IP_CONSTS,                          /* A run of constants of 1, 2, 4 or 8 bytes */
    IP_BYTES,                           /* A row of bytes: g_defbytes */
    IP_ZERO,                            /* Zeros: g_zerobytes */
    IP_BITS                             /* A byte of bit-fields */
} IPKind;

typedef struct InitPiece InitPiece;
struct InitPiece {
    unsigned long   Offs;               /* Where in the object */
    unsigned long   Size;               /* Its bytes */
    unsigned char   Kind;               /* IPKind */
    unsigned char   Weak;               /* IP_ZERO: a fill, never over another */
    unsigned char   Mask;               /* IP_BITS: the bits it gives */
    unsigned char   Store;              /* IP_ZERO: an element stored by code */
    union {
        struct {                        /* IP_DATA, as g_defdata takes it; */
            CGFlags     Flags;          /* IP_BITS, its byte in Val */
            uintptr_t   Val;
            long        Offs;
        } D;
        struct {                        /* IP_CONSTS, IP_BYTES */
            unsigned char* Bytes;       /* Low byte first */
            unsigned char* Sizes;       /* IP_CONSTS: each constant's bytes,
                                        ** 2 bits each (RunSize)
                                        */
            unsigned    Count;          /* IP_CONSTS: its constants */
            unsigned    Cap;            /* Room in Bytes and Sizes */
        } B;
        struct {                        /* A store: its code */
            CodeMark    From;
            CodeMark    To;
        } S;
    } U;
};

typedef struct InitImage InitImage;
struct InitImage {
    Collection      Pieces;             /* In offset order, none over another */
    unsigned long   Cur;                /* Where the next piece goes */
    Collection      Dropped;            /* Code of stores given over (CodeMark*) */
    InitImage*      Prev;               /* The image this one is within */
};

/* The most bytes a run of constants holds: a large table is held in runs of
** this size, so that no block of CC65.816's heap grows past it
*/
#define RUN_MAX         256

/* The image being made, or none */
static InitImage* Image = 0;

/* oocc#122: compound literals' data written while an image was being made,
** to be written after it (its own data comes first, between its label and
** what follows)
*/
typedef struct PendingLit PendingLit;
struct PendingLit {
    InitImage*      Img;                /* Its data */
    segment_t       Seg;                /* Its segment */
    unsigned        Label;              /* Its label */
    unsigned long   Size;               /* Its bytes: if Img is null, BSS's */
};
static Collection Pending = STATIC_COLLECTION_INITIALIZER;

/* The store piece last made, for its code's end (StoreEnd) */
static InitPiece* LastStore = 0;

/* The code position where the element being parsed began (InitExpr) */
static CodeMark ElemStart;



/*****************************************************************************/
/*                                 Forwards                                  */
/*****************************************************************************/



static unsigned ParseInitInternal (Type* T, int* Braces, int AllowFlexibleMembers, int Desig);
/* Parse initialization of variables. Return the number of data bytes.
** oocc#122: with Desig, the current token continues a designator into T
** (.a then .x, [1] then [2]): T's level is entered without a brace at the
** element it names
*/



/* oocc 1.5: an automatic aggregate's initialiser (ParseAutoInit), whose
** elements need not be constant: each that isn't is stored into the object
** by code, after the copy of the constant ones (zero in its place).
** oocc#122: or a block-scope compound literal's, a static object (Label)
*/
static struct {
    int           Active;       /* An automatic aggregate is initialised */
    int           Offs;         /* cc65's stack offset of the object */
    unsigned      Label;        /* oocc#122: or a static's label (Static) */
    int           Static;
    int           Tmp;          /* oocc#213: or a compound literal's object */
    unsigned      Id;           /* in the frame of temporaries (g_tmplitbegin) */
} AutoInit;



/*****************************************************************************/
/*                          The initializer's image                          */
/*****************************************************************************/



static InitPiece* NewPiece (IPKind Kind, unsigned long Offs, unsigned long Size)
{
    InitPiece* P = xmalloc (sizeof (InitPiece));
    memset (P, 0, sizeof (InitPiece));
    P->Kind = Kind;
    P->Offs = Offs;
    P->Size = Size;
    return P;
}



static void FreePiece (InitPiece* P)
{
    if (P->Kind == IP_CONSTS || P->Kind == IP_BYTES) {
        xfree (P->U.B.Bytes);
        xfree (P->U.B.Sizes);
    }
    xfree (P);
}



static void RunRoom (InitPiece* P, unsigned Need)
/* Room for Need bytes in a run of constants or a row of bytes */
{
    if (Need > P->U.B.Cap) {
        /* Exact at first; a run that grows, doubled, to RUN_MAX at most */
        if (P->U.B.Cap == 0 || Need > RUN_MAX) {
            P->U.B.Cap = Need;
        } else {
            P->U.B.Cap = (2 * Need > RUN_MAX)? RUN_MAX : 2 * Need;
        }
        P->U.B.Bytes = xrealloc (P->U.B.Bytes, P->U.B.Cap);
        if (P->Kind == IP_CONSTS) {
            P->U.B.Sizes = xrealloc (P->U.B.Sizes, (P->U.B.Cap + 3) / 4);
        }
    }
}



static unsigned RunSize (const InitPiece* P, unsigned K)
/* A run's constant K's bytes: 1, 2, 4 or 8 */
{
    return 1U << ((P->U.B.Sizes[K / 4] >> (2 * (K % 4))) & 3);
}



static void SetRunSize (InitPiece* P, unsigned K, unsigned Size)
{
    unsigned Shift = 2 * (K % 4);
    unsigned Code  = (Size == 1)? 0 : (Size == 2)? 1 : (Size == 4)? 2 : 3;
    P->U.B.Sizes[K / 4] = (unsigned char) ((P->U.B.Sizes[K / 4] & ~(3U << Shift)) | (Code << Shift));
}



static unsigned char PieceByte (const InitPiece* P, unsigned long Offs)
/* The byte a piece gives at Offs, in it: an address's 0 */
{
    switch (P->Kind) {
        case IP_CONSTS:
        case IP_BYTES:  return P->U.B.Bytes[Offs - P->Offs];
        case IP_BITS:   return (unsigned char) P->U.D.Val;
        default:        return 0;
    }
}



static InitPiece* PartOf (const InitPiece* P, unsigned long Lo, unsigned long Hi)
/* A new piece for the part of P from Lo to Hi: a run of constants cut at its
** elements stays one; cut within one, or a row of bytes, is bytes; a part of
** an address, or of an element stored by code, is zeros
*/
{
    InitPiece* N;
    unsigned long I;
    unsigned First = 0, Last = 0;
    if (P->Store || P->Kind == IP_DATA || P->Kind == IP_ZERO) {
        N = NewPiece (IP_ZERO, Lo, Hi - Lo);
        N->Weak = P->Weak;
        return N;
    }
    if (P->Kind == IP_CONSTS) {
        /* Its constants from Lo to Hi, if it is cut between them */
        unsigned long At = P->Offs;
        unsigned K;
        int LoCut = 0, HiCut = 0;
        for (K = 0; K <= P->U.B.Count; ++K) {
            if (At == Lo) {
                First = K;
                LoCut = 1;
            }
            if (At == Hi) {
                Last = K;
                HiCut = 1;
            }
            if (K < P->U.B.Count) {
                At += RunSize (P, K);
            }
        }
        if (!LoCut || !HiCut) {
            First = Last = 0;
        }
    }
    N = NewPiece ((First < Last)? IP_CONSTS : IP_BYTES, Lo, Hi - Lo);
    RunRoom (N, (unsigned) (Hi - Lo));
    for (I = Lo; I < Hi; ++I) {
        N->U.B.Bytes[I - Lo] = PieceByte (P, I);
    }
    if (First < Last) {
        unsigned K;
        N->U.B.Count = Last - First;
        for (K = First; K < Last; ++K) {
            SetRunSize (N, K - First, RunSize (P, K));
        }
    }
    return N;
}



static void DropStore (InitPiece* P)
/* An element stored by code is given over: its code is dropped at the end
** (C99 6.7.8p19 leaves an overridden initializer's side effects unspecified)
*/
{
    if (P->Store) {
        CodeMark* M = xmalloc (2 * sizeof (CodeMark));
        M[0] = P->U.S.From;
        M[1] = P->U.S.To;
        CollAppend (&Image->Dropped, M);
        P->Store = 0;
        if (LastStore == P) {
            LastStore = 0;
        }
    }
}



static unsigned FirstAfter (unsigned long Offs)
/* The index of the first piece that ends after Offs */
{
    unsigned Lo = 0, Hi = CollCount (&Image->Pieces);
    while (Lo < Hi) {
        unsigned Mid = (Lo + Hi) / 2;
        const InitPiece* P = CollAtUnchecked (&Image->Pieces, Mid);
        if (P->Offs + P->Size <= Offs) {
            Lo = Mid + 1;
        } else {
            Hi = Mid;
        }
    }
    return Lo;
}



static void ClearRange (unsigned long Lo, unsigned long Hi)
/* Take away what the pieces give from Lo to Hi */
{
    unsigned I = FirstAfter (Lo);
    while (I < CollCount (&Image->Pieces)) {
        InitPiece* P = CollAtUnchecked (&Image->Pieces, I);
        unsigned long End = P->Offs + P->Size;
        if (P->Offs >= Hi) {
            break;
        }
        CollDelete (&Image->Pieces, I);
        DropStore (P);
        if (P->Offs < Lo) {
            CollInsert (&Image->Pieces, PartOf (P, P->Offs, Lo), I++);
        }
        if (End > Hi) {
            CollInsert (&Image->Pieces, PartOf (P, Hi, End), I++);
        }
        FreePiece (P);
    }
}



static int JoinRun (InitPiece* Run, InitPiece* P, int Front)
/* Put a run of constants into one it meets (of any sizes: g_defdata's output
** of a constant is by its size alone): at
** the run's end, or with Front before its start. Return true if it did (and
** P is freed).
*/
{
    unsigned Size, Count, K;
    if (Run == 0 || P->Kind != IP_CONSTS || Run->Kind != IP_CONSTS || Run->Size + P->Size > RUN_MAX ||
        (Front? P->Offs + P->Size != Run->Offs : Run->Offs + Run->Size != P->Offs)) {
        return 0;
    }
    Size  = (unsigned) (Run->Size + P->Size);
    Count = Run->U.B.Count + P->U.B.Count;
    RunRoom (Run, Size);
    if (Front) {
        memmove (Run->U.B.Bytes + P->Size, Run->U.B.Bytes, Run->Size);
        memcpy (Run->U.B.Bytes, P->U.B.Bytes, P->Size);
        for (K = Run->U.B.Count; K > 0; --K) {
            SetRunSize (Run, K - 1 + P->U.B.Count, RunSize (Run, K - 1));
        }
        for (K = 0; K < P->U.B.Count; ++K) {
            SetRunSize (Run, K, RunSize (P, K));
        }
        Run->Offs = P->Offs;
    } else {
        memcpy (Run->U.B.Bytes + Run->Size, P->U.B.Bytes, P->Size);
        for (K = 0; K < P->U.B.Count; ++K) {
            SetRunSize (Run, Run->U.B.Count + K, RunSize (P, K));
        }
    }
    Run->Size     = Size;
    Run->U.B.Count = Count;
    FreePiece (P);
    return 1;
}



static void AddPiece (InitPiece* P)
/* Put a piece at its offset, over what was there (a later initializer
** overrides an earlier: C99 6.7.8p19), and move the image's place past it.
** A weak zero piece fills only what nothing gives.
*/
{
    unsigned Count = CollCount (&Image->Pieces);
    InitPiece* Last = Count? CollAtUnchecked (&Image->Pieces, Count - 1) : 0;
    unsigned long Hi = P->Offs + P->Size;

    Image->Cur = Hi;
    if (P->Size == 0) {
        FreePiece (P);
        return;
    }

    /* In order, as without designators: at the end */
    if (Last == 0 || Last->Offs + Last->Size <= P->Offs) {
        if (!JoinRun (Last, P, 0)) {
            CollAppend (&Image->Pieces, P);
        }
        return;
    }

    if (P->Kind == IP_ZERO && P->Weak) {
        /* Only where nothing is */
        unsigned long At = P->Offs;
        unsigned I = FirstAfter (At);
        while (At < Hi) {
            InitPiece* Q = I < CollCount (&Image->Pieces)? CollAtUnchecked (&Image->Pieces, I) : 0;
            unsigned long To = (Q && Q->Offs < Hi)? Q->Offs : Hi;
            if (To > At) {
                InitPiece* Z = NewPiece (IP_ZERO, At, To - At);
                Z->Weak = 1;
                CollInsert (&Image->Pieces, Z, I++);
            }
            if (Q == 0 || Q->Offs >= Hi) {
                break;
            }
            At = Q->Offs + Q->Size;
            ++I;
        }
        FreePiece (P);
        return;
    }

    if (P->Kind == IP_BITS) {
        /* Into the byte as it was: its other bits kept */
        unsigned I = FirstAfter (P->Offs);
        InitPiece* Q = I < CollCount (&Image->Pieces)? CollAtUnchecked (&Image->Pieces, I) : 0;
        if (Q && Q->Offs <= P->Offs) {
            unsigned char Old = PieceByte (Q, P->Offs);
            unsigned char Had = (Q->Kind == IP_BITS)? Q->Mask : 0xFF;
            P->U.D.Val = (Old & ~P->Mask) | (P->U.D.Val & P->Mask);
            P->Mask = (unsigned char) (P->Mask | Had);
        }
    }

    ClearRange (P->Offs, Hi);
    {
        /* Into a run of constants it meets, or between the pieces */
        unsigned I = FirstAfter (P->Offs);
        InitPiece* Prev = I > 0? CollAtUnchecked (&Image->Pieces, I - 1) : 0;
        InitPiece* Next = I < CollCount (&Image->Pieces)? CollAtUnchecked (&Image->Pieces, I) : 0;
        if (!JoinRun (Prev, P, 0) && !JoinRun (Next, P, 1)) {
            CollInsert (&Image->Pieces, P, I);
        }
    }
}



static void PushImage (unsigned long Cur)
{
    InitImage* I = xmalloc (sizeof (InitImage));
    InitCollection (&I->Pieces);
    InitCollection (&I->Dropped);
    I->Cur  = Cur;
    I->Prev = Image;
    Image   = I;
}



static int CompareMarks (void* Data, const void* A, const void* B)
/* The later code first */
{
    const CodeMark* MA = A;
    const CodeMark* MB = B;
    (void) Data;
    return (MA->Pos < MB->Pos) - (MA->Pos > MB->Pos);
}



static InitImage* PopImage (void)
/* The image made, off the stack, with the code of its stores given over
** dropped, the later first so that the earlier ranges stay where they were
*/
{
    InitImage* I = Image;
    unsigned K;
    CollSort (&I->Dropped, CompareMarks, 0);
    for (K = 0; K < CollCount (&I->Dropped); ++K) {
        CodeMark* M = CollAtUnchecked (&I->Dropped, K);
        RemoveCodeRange (&M[0], &M[1]);
        xfree (M);
    }
    DoneCollection (&I->Dropped);
    Image = I->Prev;
    return I;
}



static void WriteImage (InitImage* I, unsigned long Size)
/* Output an image's pieces in their order, zeros where none is, to Size
** bytes, and free it
*/
{
    unsigned long At = 0;
    unsigned K;
    for (K = 0; K < CollCount (&I->Pieces); ++K) {
        InitPiece* P = CollAtUnchecked (&I->Pieces, K);
        unsigned long N;
        unsigned E;
        if (P->Offs > At) {
            g_zerobytes (P->Offs - At);
        }
        switch (P->Kind) {
            case IP_DATA:
                g_defdata (P->U.D.Flags, P->U.D.Val, P->U.D.Offs);
                break;
            case IP_CONSTS:
                N = 0;
                for (E = 0; E < P->U.B.Count; ++E) {
                    unsigned Size = RunSize (P, E);
                    UIValT V = 0;
                    unsigned B;
                    for (B = Size; B > 0; --B) {
                        V = (V << 8) | P->U.B.Bytes[N + B - 1];
                    }
                    g_defdata (CF_CONST | ((Size == 1)? CF_CHAR : (Size == 2)? CF_INT :
                                           (Size == 4)? CF_LONG : CF_LLONG), V, 0);
                    N += Size;
                }
                break;
            case IP_BYTES:
                g_defbytes (P->U.B.Bytes, P->Size);
                break;
            case IP_ZERO:
                g_zerobytes (P->Size);
                break;
            case IP_BITS:
                g_defdata (CF_CHAR | CF_UNSIGNED | CF_CONST, P->U.D.Val, 0);
                break;
        }
        At = P->Offs + P->Size;
        FreePiece (P);
    }
    if (Size > At) {
        g_zerobytes (Size - At);
    }
    DoneCollection (&I->Pieces);
    xfree (I);
}



static void WritePending (void)
/* The compound literals' data held while an image was being made */
{
    segment_t Seg = CS->CurDSeg;
    unsigned K;
    for (K = 0; K < CollCount (&Pending); ++K) {
        PendingLit* L = CollAtUnchecked (&Pending, K);
        UseDataSeg (L->Seg);
        g_defdatalabel (L->Label);
        if (L->Img) {
            WriteImage (L->Img, L->Size);
        } else {
            g_res (L->Size);
        }
        xfree (L);
    }
    CollDeleteAll (&Pending);
    UseDataSeg (Seg);
}



static void DiscardImage (InitImage* I)
/* An image not written (an unevaluated compound literal's: sizeof) */
{
    unsigned K;
    for (K = 0; K < CollCount (&I->Pieces); ++K) {
        FreePiece (CollAtUnchecked (&I->Pieces, K));
    }
    DoneCollection (&I->Pieces);
    xfree (I);
}



static void AddPending (InitImage* Img, segment_t Seg, unsigned Label, unsigned long Size)
/* A compound literal's data: written now, or after the image being made */
{
    PendingLit* L = xmalloc (sizeof (PendingLit));
    L->Img   = Img;
    L->Seg   = Seg;
    L->Label = Label;
    L->Size  = Size;
    CollAppend (&Pending, L);
    if (Image == 0) {
        WritePending ();
    }
}



/*****************************************************************************/
/*                                   code                                    */
/*****************************************************************************/



static void SkipInitializer (int BracesExpected)
/* Skip the remainder of an initializer in case of errors. Try to be somewhat
** smart so we don't have too many following errors.
*/
{
    while (CurTok.Tok != TOK_CEOF && CurTok.Tok != TOK_SEMI && BracesExpected >= 0) {
        switch (CurTok.Tok) {
            case TOK_RCURLY:    --BracesExpected;   break;
            case TOK_LCURLY:    ++BracesExpected;   break;
            default:                                break;
        }
        if (BracesExpected >= 0) {
            NextToken ();
        }
    }
}



static unsigned OpeningCurlyBraces (unsigned BracesNeeded)
/* Accept any number of opening curly braces around an initialization, skip
** them and return the number. If the number of curly braces is less than
** BracesNeeded, issue a warning.
*/
{
    unsigned BraceCount = 0;
    while (CurTok.Tok == TOK_LCURLY) {
        ++BraceCount;
        NextToken ();
    }
    if (BraceCount < BracesNeeded) {
        Error ("'{' expected");
    }
    return BraceCount;
}



static void ClosingCurlyBraces (unsigned BracesExpected)
/* Accept and skip the given number of closing curly braces together with
** an optional comma. Output an error messages, if the input does not contain
** the expected number of braces.
*/
{
    while (BracesExpected) {
        /* TODO: Skip all excess initializers until next closing curly brace */
        if (CurTok.Tok == TOK_RCURLY) {
            NextToken ();
        } else if (CurTok.Tok == TOK_COMMA && NextTok.Tok == TOK_RCURLY) {
            NextToken ();
            NextToken ();
        } else {
            Error ("'}' expected");
            return;
        }
        --BracesExpected;
    }
}



static CGFlags AddrType (const ExprDesc* Expr)
/* oocc: natively, an address is stored in its type's size: 4 bytes in a
** function pointer or a long. Upstream stores every address in 2 bytes.
** And an address whose offset lies outside its object (E_OBJ_BANK) is
** CF_OBJBANK's, so that its bank is the object's as at run time (the upstream
** fixes, the second review's N2).
*/
{
    return (CG_TypeOf (Expr->Type) & CF_TYPEMASK) |
           (((Expr->Flags & E_OBJ_BANK) != 0)? CF_OBJBANK : 0);
}



static void AddConst (CGFlags Flags, UIValT Val)
/* oocc#122: a constant, of the size its flags give (1, 2, 4 or, a long long,
** 8 bytes), into the image
*/
{
    unsigned Size = ((Flags & CF_TYPEMASK) == CF_CHAR)? 1 : ((Flags & CF_TYPEMASK) == CF_INT)? 2 :
                    ((Flags & CF_TYPEMASK) == CF_LLONG)? 8 : 4;
    unsigned Count = CollCount (&Image->Pieces);
    InitPiece* P = Count? CollAtUnchecked (&Image->Pieces, Count - 1) : 0;
    unsigned B;
    if ((Flags & CF_TYPEMASK) == CF_FLOAT) {
        /* Refused as before, by g_defdata: "Floating point type is currently
        ** unsupported"
        */
        g_defdata (Flags, Val, 0);
        return;
    }
    if (P && P->Kind == IP_CONSTS && P->Offs + P->Size == Image->Cur && P->Size + Size <= RUN_MAX) {
        /* The next of the run at the image's end, as AddPiece would join it,
        ** without a piece of its own
        */
        RunRoom (P, (unsigned) P->Size + Size);
        SetRunSize (P, P->U.B.Count++, Size);
        for (B = 0; B < Size; ++B) {
            P->U.B.Bytes[P->Size + B] = (unsigned char) (Val >> (8 * B));
        }
        P->Size    += Size;
        Image->Cur += Size;
        return;
    }
    P = NewPiece (IP_CONSTS, Image->Cur, Size);
    RunRoom (P, Size);
    P->U.B.Count = 1;
    SetRunSize (P, 0, Size);
    for (B = 0; B < Size; ++B) {
        P->U.B.Bytes[B] = (unsigned char) (Val >> (8 * B));
    }
    AddPiece (P);
}



static void AddLabel (CGFlags Flags, uintptr_t Val, long Offs)
/* oocc#122: an address, in the bytes g_defdata gives it, into the image */
{
    InitPiece* P = NewPiece (IP_DATA, Image->Cur, ((Flags & CF_TYPEMASK) == CF_LONG)? 4 : 2);
    P->U.D.Flags = Flags;
    P->U.D.Val   = Val;
    P->U.D.Offs  = Offs;
    AddPiece (P);
}



static void AddZeros (unsigned long Count, int Weak)
/* oocc#122: zeros into the image; weak ones only where nothing is */
{
    InitPiece* P = NewPiece (IP_ZERO, Image->Cur, Count);
    P->Weak = (unsigned char) Weak;
    AddPiece (P);
}



static void DefineData (ExprDesc* Expr)
/* Output a data definition for the given expression (oocc#122: into the
** initializer's image)
*/
{
    switch (ED_GetLoc (Expr)) {

        case E_LOC_NONE:
            /* Immediate numeric value with no storage */
            AddConst (CF_IMM | CG_TypeOf (Expr->Type) | CF_CONST, Expr->IVal);
            break;

        case E_LOC_ABS:
            /* Absolute numeric address */
            AddConst (CF_ABSOLUTE | CG_TypeOf (Expr->Type) | CF_CONST, Expr->IVal);
            break;

        case E_LOC_GLOBAL:
            /* Global variable */
            AddLabel (CF_EXTERNAL | AddrType (Expr), Expr->Name, Expr->IVal);
            break;

        case E_LOC_STATIC:
            /* Static variable */
            AddLabel (CF_STATIC | AddrType (Expr), Expr->Name, Expr->IVal);
            break;

        case E_LOC_LITERAL:
            /* Literal in the literal pool */
            AddLabel (CF_LITERAL | AddrType (Expr), Expr->Name, Expr->IVal);
            break;

        case E_LOC_CODE:
            /* Code label location */
            AddLabel (CF_CODE, Expr->Name, Expr->IVal);
            break;

        case E_LOC_STACK:
        case E_LOC_PRIMARY:
        case E_LOC_EXPR:
            Error ("Non constant initializer");
            break;

        default:
            Internal ("Unknown constant type: 0x%04lX", (unsigned long) ED_GetLoc (Expr));
    }
}



static void DefineBitFieldData (StructInitData* SI)
/* Output bit field data (oocc#122: a byte of them into the image, with the
** bits it gives: a designated bit-field's byte keeps the others)
*/
{
    /* Ignore if we have no data */
    if (SI->ValBits > 0) {

        /* Output the data */
        unsigned Bits = (SI->ValBits >= CHAR_BITS)? CHAR_BITS : SI->ValBits;
        InitPiece* P = NewPiece (IP_BITS, Image->Cur, 1);
        P->U.D.Val = SI->BitVal & 0xFF;
        P->Mask = (unsigned char) (((1U << Bits) - 1U) & ~((1U << SI->SkipBits) - 1U));
        SI->SkipBits = 0;
        AddPiece (P);

        /* Update the data from SI and account for the size */
        if (SI->ValBits >= CHAR_BITS) {
            SI->BitVal >>= CHAR_BITS;
            SI->ValBits -= CHAR_BITS;
        } else {
            SI->BitVal  = 0;
            SI->ValBits = 0;
        }
        SI->Offs += SIZEOF_CHAR;
    }
}



static void DefineStrData (Literal* Lit, unsigned Count)
{
    /* Output the data (oocc#122: into the image) */
    InitPiece* P = NewPiece (IP_BYTES, Image->Cur, Count);
    if (Count > 0) {
        RunRoom (P, Count);
        memcpy (P->U.B.Bytes, GetLiteralStr (Lit), Count);
    }
    AddPiece (P);
}



static ExprDesc InitExpr (int* Run)
/* An initialiser's element: a constant expression, as NoCodeConstExpr gives;
** or, in an automatic aggregate's initialiser (AutoInit), any expression,
** *Run set if it isn't a constant without code, its code then kept
*/
{
    ExprDesc Expr;
    *Run = 0;
    if (!AutoInit.Active) {
        return NoCodeConstExpr (hie1);
    }
    GetCodePos (&ElemStart);
    ED_Init (&Expr);
    Expr.Flags |= E_EVAL_C_CONST;
    MarkedExprWithCheck (hie1, &Expr);
    if (!ED_IsConst (&Expr) || !ED_CodeRangeIsEmpty (&Expr)) {
        *Run = 1;
    }
    return Expr;
}



static void DefineOrStore (ExprDesc* Expr, const Type* T, int Run)
/* An initialiser's element of type T: its data, or if Run, zeros, and code
** that stores it into the automatic object at its place (oocc#122: the
** image's; or into a block-scope compound literal, a static)
*/
{
    if (Run) {
        unsigned long At = Image->Cur;
        InitPiece* P = NewPiece (IP_ZERO, At, SizeOf (T));
        LoadExpr (CF_NONE, Expr);
        if (AutoInit.Tmp) {
            g_puttmp (CG_TypeOf (T) | CF_NOKEEP, AutoInit.Id, (unsigned) At);
        } else if (AutoInit.Static) {
            ExprDesc To;
            ED_Init (&To);
            To.Flags = E_LOC_STATIC | E_RTYPE_LVAL;
            To.Name  = AutoInit.Label;
            To.IVal  = (long) At;
            To.Type  = T;
            Store (&To, T);
        } else {
            g_putlocal (CG_TypeOf (T) | CF_STACK | CF_NOKEEP, AutoInit.Offs + (int) At, 0);
        }
        P->Store    = 1;
        P->U.S.From = ElemStart;
        GetCodePos (&P->U.S.To);
        LastStore = P;
        AddPiece (P);
    } else {
        DefineData (Expr);
    }
}



static void StoreEnd (void)
/* oocc#122: the store just made ends here, its deferred code included */
{
    if (LastStore) {
        GetCodePos (&LastStore->U.S.To);
        LastStore = 0;
    }
}



static ExprDesc ParseScalarInitInternal (const Type* T, int* Run)
/* Parse initializaton for scalar data types. This function will not output the
** data but return it in ED. oocc 1.5: Run as InitExpr's, or null for a
** constant only (a bit-field's)
*/
{
    /* Optional opening brace */
    unsigned BraceCount = OpeningCurlyBraces (0);

    /* We warn if an initializer for a scalar contains braces, because this is
    ** quite unusual and often a sign for some problem in the input.
    */
    if (BraceCount > 0) {
        Warning ("Braces around scalar initializer");
    }

    /* Get the expression and convert it to the target type */
    ExprDesc ED;
    if (Run) {
        ED = InitExpr (Run);
    } else {
        ED = NoCodeConstExpr (hie1);
    }
    TypeConversion (&ED, T);

    /* Close eventually opening braces */
    ClosingCurlyBraces (BraceCount);

    return ED;
}



static unsigned ParseScalarInit (const Type* T)
/* Parse initializaton for scalar data types. Return the number of data bytes. */
{
    /* Parse initialization */
    int Run;
    ExprDesc ED = ParseScalarInitInternal (T, &Run);

    /* Output the data (oocc 1.5: or the code that stores it) */
    DefineOrStore (&ED, T, Run);

    /* Do this anyways for safety */
    DoDeferred (SQP_KEEP_NONE, &ED);
    StoreEnd ();

    /* Done */
    return SizeOf (T);
}



static unsigned ParsePointerInit (const Type* T)
/* Parse initializaton for pointer data types. Return the number of data bytes. */
{
    /* Optional opening brace */
    unsigned BraceCount = OpeningCurlyBraces (0);

    /* We warn if an initializer for a scalar contains braces, because this is
    ** quite unusual and often a sign for some problem in the input.
    */
    if (BraceCount > 0) {
        Warning ("Braces around scalar initializer");
    }

    /* Expression */
    int Run;
    ExprDesc ED = InitExpr (&Run);
    TypeConversion (&ED, T);

    /* Output the data (oocc 1.5: or the code that stores it) */
    DefineOrStore (&ED, T, Run);

    /* Do this anyways for safety */
    DoDeferred (SQP_KEEP_NONE, &ED);
    StoreEnd ();

    /* Close eventually opening braces */
    ClosingCurlyBraces (BraceCount);

    /* Done: 2 bytes, or 4 for a function pointer natively */
    return SizeOf (T);
}



/*****************************************************************************/
/*                               Designators                                 */
/*****************************************************************************/



int DesignatorAhead (const Token* T)
/* oocc#122: true if an initializer's element beginning with T begins with a
** designator: in C a '[' (an array's index) or a '.' (a member's name),
** neither of which can begin an expression. This is the one place that
** decides whether a '[' at the start of an element is a designator: in
** Objective-C (oocc#117, the owner's rule on issue 117) a '[' may also begin
** a message expression, decided by the one token after it, all the scanner
** sees (ObjCMessageAhead): a '[' or a name that is a variable, a parameter,
** a function, a class, self or super begins a message; anything else, a
** designator. A receiver that begins with '(' is a designator by that rule,
** and so is a '[' after a comma where the braces are elided (T is NextTok,
** past which nothing is seen): such a message is written in parentheses.
*/
{
    if (T == &CurTok && ObjCMessageAhead ()) {
        return 0;
    }
    return T->Tok == TOK_LBRACK || T->Tok == TOK_DOT;
}



static int ElidedLBrack;        /* oocc#117: a level left a '[' after a comma for the braced one */



static void ElidedMessage (void)
/* oocc#117 (R243-2): at the braced level that takes it, the '[' a level whose
** braces are elided left to it as a designator's (it sees no further than the
** '['), if it begins a message instead: an error, since the message would be
** taken as this level's element, not that level's
*/
{
    if (ElidedLBrack && CurTok.Tok == TOK_LBRACK && !DesignatorAhead (&CurTok)) {
        Error ("A message after ',' where an initializer's braces are elided is written in parentheses: ([...])");
    }
    ElidedLBrack = 0;
}



static void DesignatorStandard (void)
/* oocc#122: designators are C99's, not C89's */
{
    if (IS_Get (&Standard) == STD_C89) {
        Error ("Designated initializers are C99, not C89");
    }
}



static long ArrayDesignator (long ElementCount, unsigned ElementSize)
/* oocc#122: '[' index ']', the index checked against the array's size, or
** for an array of unknown size against the largest object; -1 on an error
*/
{
    ExprDesc Index;
    DesignatorStandard ();
    NextToken ();
    Index = NoCodeConstAbsIntExpr (hie1);
    ConsumeRBrack ();
    if (Index.IVal < 0) {
        Error ("Array designator index is negative");
        return -1;
    }
    if (ElementCount != UNSPECIFIED && ElementCount != FLEXIBLE && Index.IVal >= ElementCount) {
        Error ("Array designator index %s is past the array's end", IValStr (Index.IVal));
        return -1;
    }
    if (ElementSize > 0 && Index.IVal >= (IValT) (0x10000 / ElementSize)) {
        /* An object is less than 64 KB (declare.c's limit), checked before
        ** the index is cut to a long
        */
        Error ("Array designator index %s makes the array too large", IValStr (Index.IVal));
        return -1;
    }
    return (long) Index.IVal;
}



static unsigned DesignatedElement (Type* T, int* Braces, int AllowFlexibleMembers)
/* oocc#122: after a designator's first step, what it names: more steps into
** it, or '=' and its initializer
*/
{
    if (DesignatorAhead (&CurTok)) {
        if (!IsTypeArray (T) && !IsClassStruct (T)) {
            Error ("Designator into a type that has no elements or members");
            SkipInitializer (0);
            return SizeOf (T);
        }
        return ParseInitInternal (T, Braces, AllowFlexibleMembers, 1);
    }
    if (CurTok.Tok == TOK_ASSIGN) {
        NextToken ();
    } else {
        Error ("'=' expected after the designator");
    }
    return ParseInitInternal (T, Braces, AllowFlexibleMembers, 0);
}



static unsigned ParseArrayInit (Type* T, int* Braces, int AllowFlexibleMembers, int Desig)
/* Parse initializaton for arrays. Return the number of data bytes. */
{
    long Count;
    long Max;
    int HasCurly = 0;
    unsigned long Start = Image->Cur;

    /* Get the array data */
    Type* ElementType    = GetElementTypeModifiable (T);
    unsigned ElementSize = SizeOf (ElementType);
    long ElementCount    = GetElementCount (T);

    /* Special handling for a character array initialized by a literal */
    if (!Desig && IsDeclRankChar (ElementType) &&
        (CurTok.Tok == TOK_SCONST || CurTok.Tok == TOK_WCSCONST ||
        (CurTok.Tok == TOK_LCURLY &&
         (NextTok.Tok == TOK_SCONST || NextTok.Tok == TOK_WCSCONST)))) {

        /* Char array initialized by string constant */
        int NeedParen;

        /* If the initializer is enclosed in curly braces, remember this fact
        ** and skip the opening one.
        */
        NeedParen = (CurTok.Tok == TOK_LCURLY);
        if (NeedParen) {
            NextToken ();
        }

        /* If the array is one too small for the string literal, omit the
        ** trailing zero.
        */
        Count = GetLiteralSize (CurTok.SVal);
        if (ElementCount != UNSPECIFIED &&
            ElementCount != FLEXIBLE    &&
            Count        == ElementCount + 1) {
            /* Omit the trailing zero */
            --Count;
        }

        /* oocc#122: a string replaces all of an array given before (C99
        ** 6.7.8p19: what it doesn't give is 0, not what was there)
        */
        if (ElementCount != UNSPECIFIED && ElementCount != FLEXIBLE) {
            ClearRange (Start, Start + (unsigned long) ElementCount * ElementSize);
        }

        /* Output the data */
        DefineStrData (CurTok.SVal, Count);

        /* Skip the string */
        NextToken ();

        /* If the initializer was enclosed in curly braces, we need a closing
        ** one.
        */
        if (NeedParen) {
            ConsumeRCurly ();
        }
        Max = Count;

    } else {

        /* An array can be initialized without a pair of enclosing curly braces
        ** if it is itself a member of a struct/union or an element of an array.
        ** oocc#122: or entered by a designator's step, without one
        */
        if (!Desig && (*Braces == 0 || CurTok.Tok == TOK_LCURLY)) {
            /* Consume the opening curly brace */
            HasCurly = ConsumeLCurly ();
            *Braces += HasCurly;
            /* oocc#122: a braced list replaces all of an array given before,
            ** what it doesn't give then 0, and drops the stores of its
            ** computed elements (C99 6.7.8p19)
            */
            if (HasCurly && ElementCount != UNSPECIFIED && ElementCount != FLEXIBLE) {
                ClearRange (Start, Start + (unsigned long) ElementCount * ElementSize);
            }
        }

        /* Initialize the array members */
        Count = 0;
        Max   = 0;
        while (CurTok.Tok != TOK_RCURLY) {
            /* oocc#117 (R243-2): a message after a comma an inner level left
            ** for this one, seen as a designator there
            */
            if (HasCurly) {
                ElidedMessage ();
            }
            /* Flexible array members cannot be initialized within an array.
            ** (Otherwise the size of each element may differ.)
            */
            if ((Desig || (HasCurly && DesignatorAhead (&CurTok))) && CurTok.Tok != TOK_LBRACK) {
                /* oocc#122: '.' name into an array */
                Error ("Member designator into '%s'", GetFullTypeName (T));
                SkipInitializer (0);
                break;
            } else if (Desig || (HasCurly && DesignatorAhead (&CurTok))) {
                /* oocc#122: [index], then what it names */
                long Index = ArrayDesignator (ElementCount, ElementSize);
                Desig = 0;
                if (Index >= 0) {
                    Count = Index;
                }
                Image->Cur = Start + (unsigned long) Count * ElementSize;
                DesignatedElement (ElementType, Braces, 0);
            } else {
                ParseInitInternal (ElementType, Braces, 0, 0);
            }
            ++Count;
            Image->Cur = Start + (unsigned long) Count * ElementSize;
            if (Count > Max) {
                Max = Count;
            }
            if (CurTok.Tok != TOK_COMMA) {
                break;
            }

            if (!HasCurly && ElementCount > 0 && Count >= ElementCount) {
                /* If the array is initialized without enclosing curly braces,
                ** it only accepts how many elements initializers up to its
                ** count of elements, leaving any following initializers out.
                */
                break;
            }
            if (!HasCurly && DesignatorAhead (&NextTok)) {
                /* oocc#122: a designator is the braced level's */
                ElidedLBrack = NextTok.Tok == TOK_LBRACK;
                break;
            }
            NextToken ();
        }

        if (HasCurly) {
            /* Closing curly braces */
            ConsumeRCurly ();
        }
    }

    /* Size of 'void' elements are determined after initialization */
    if (ElementSize == 0) {
        ElementSize = SizeOf (ElementType);
    }

    if (ElementCount == UNSPECIFIED) {
        /* Number of elements determined by initializer */
        SetElementCount (T, Max);
        ElementCount = Max;
    } else if (ElementCount == FLEXIBLE) {
        if (AllowFlexibleMembers) {
            /* In non ANSI mode, allow initialization of flexible array
            ** members.
            */
            ElementCount = Max;
        } else {
            /* Forbid */
            Error ("Initializing flexible array member is forbidden");
            ElementCount = Max;
        }
    } else if (Count < ElementCount) {
        /* (oocc#122: zeros only where nothing is) */
        Image->Cur = Start + (unsigned long) Count * ElementSize;
        AddZeros ((unsigned long) (ElementCount - Count) * ElementSize, 1);
    } else if (Max > ElementCount && HasCurly) {
        Error ("Excess elements in array initializer");
    }
    Image->Cur = Start + (unsigned long) ElementCount * ElementSize;
    return ElementCount * ElementSize;
}



static SymEntry* AnonMemberOf (SymTable* Tab, const SymEntry* Alias)
/* oocc#221: the anonymous member of Tab whose type's table holds the field
** that Alias is made for (declare.c's AliasAnonStructFields), or null
*/
{
    SymEntry* A;
    for (A = Tab->SymHead; A; A = A->NextSym) {
        if ((A->Flags & SC_ALIAS) != SC_ALIAS && IsAnonName (A->Name) &&
            IsClassStruct (A->Type) && !SymIsBitField (A)) {
            SymTable* Inner = GetESUTagSym (A->Type)->V.S.SymTab;
            SymEntry* F;
            for (F = Inner? Inner->SymHead : 0; F; F = F->NextSym) {
                if (F == Alias->V.A.Field) {
                    return A;
                }
            }
        }
    }
    return 0;
}



static SymEntry* MemberDesignator (Type* T, SymEntry** Inner)
/* oocc#122: '.' name, the member of T it names, or null on an error.
** oocc#221: a name of a member of an anonymous struct or union gives the
** anonymous member, and *Inner the member named, in its type (else null)
*/
{
    SymEntry* M = 0;
    *Inner = 0;
    DesignatorStandard ();
    NextToken ();
    if (CurTok.Tok != TOK_IDENT) {
        Error ("Identifier expected after '.' in a designator");
        return 0;
    }
    if (!IsClassStruct (T)) {
        Error ("Member designator '.%s' into a type that has no members", CurTok.Ident);
    } else {
        SymEntry* TagSym = GetESUTagSym (T);
        SymEntry* Alias  = 0;
        if (TagSym->V.S.SymTab) {
            for (M = TagSym->V.S.SymTab->SymHead; M; M = M->NextSym) {
                if (strcmp (M->Name, CurTok.Ident) == 0) {
                    if ((M->Flags & SC_ALIAS) != SC_ALIAS) {
                        break;
                    }
                    Alias = M;
                }
            }
            if (M == 0 && Alias != 0) {
                M = AnonMemberOf (TagSym->V.S.SymTab, Alias);
                if (M != 0) {
                    *Inner = Alias->V.A.Field;
                }
            }
        }
        if (M == 0) {
            Error ("'%s' has no member named '%s'", GetFullTypeName (T), CurTok.Ident);
        }
    }
    NextToken ();
    return M;
}



static unsigned ParseStructInit (Type* T, int* Braces, int AllowFlexibleMembers, int Desig,
                                 SymEntry* Named)
/* Parse initialization of a struct or union. Return the number of data bytes.
** oocc#221: with Named, Desig is set and the designator into T was a name of
** its member Named, read already (a member of an anonymous struct or union,
** whose level this is)
*/
{
    SymEntry*       TagSym;
    SymTable*       Tab;
    StructInitData  SI;
    int             HasCurly  = 0;
    int             SkipComma = 0;
    unsigned long   Start     = Image->Cur;
    unsigned        MaxOffs   = 0;


    /* Fields can be initialized without a pair of curly braces (oocc#122:
    ** and are when entered by a designator's step)
    */
    if (!Desig && (*Braces == 0 || CurTok.Tok == TOK_LCURLY)) {
        /* Consume the opening curly brace */
        HasCurly = ConsumeLCurly ();
        *Braces += HasCurly;
    }

    /* Get a pointer to the struct entry from the type */
    TagSym = GetESUTagSym (T);

    /* Get the size of the struct from the symbol table entry */
    SI.Size = TagSym->V.S.Size;

    /* oocc#122: a braced list replaces all of a struct or union given before,
    ** as an array's does
    */
    if (HasCurly) {
        ClearRange (Start, Start + SI.Size);
    }

    /* Check if this struct definition has a field table. If it doesn't, it
    ** is an incomplete definition.
    */
    Tab = TagSym->V.S.SymTab;
    if (Tab == 0) {
        Error ("Cannot initialize variables with incomplete type");
        /* Try error recovery */
        SkipInitializer (HasCurly);
        /* Nothing initialized */
        return 0;
    }

    /* Get a pointer to the list of symbols */
    TagSym = Tab->SymHead;

    /* Initialize fields */
    SI.Offs     = 0;
    SI.BitVal   = 0;
    SI.ValBits  = 0;
    SI.SkipBits = 0;
    while (Desig || CurTok.Tok != TOK_RCURLY) {

        /* oocc#122: a designator: '.' name, at the braced level (or the
        ** level a designator's step entered), then what it names
        */
        int Designated = 0;
        if (Desig) {
            Designated = 1;
            Desig = 0;
        } else if (SkipComma && CurTok.Tok == TOK_COMMA && DesignatorAhead (&NextTok)) {
            if (!HasCurly) {
                /* The braced level's */
                ElidedLBrack = NextTok.Tok == TOK_LBRACK;
                break;
            }
            NextToken ();
            SkipComma  = 0;
            /* oocc#117 (R243-1): past the comma, the token after a '[' is
            ** seen: a message is a member's value, not a designator
            */
            ElidedMessage ();
            Designated = DesignatorAhead (&CurTok);
        } else if (!SkipComma && HasCurly && DesignatorAhead (&CurTok)) {
            Designated = 1;
        }
        if (Designated) {
            SymEntry* M;
            SymEntry* Inner = 0;
            if (Named != 0) {
                /* oocc#221: the member named, in the anonymous member's type */
                M = Named;
                Named = 0;
                if ((M->Flags & SC_ALIAS) == SC_ALIAS) {
                    /* Itself in an anonymous member, one level further */
                    SymEntry* Alias = M;
                    M = AnonMemberOf (GetESUTagSym (T)->V.S.SymTab, Alias);
                    CHECK (M != 0);
                    Inner = Alias->V.A.Field;
                }
            } else if (CurTok.Tok != TOK_DOT) {
                Error ("Array designator '[' into '%s'", GetFullTypeName (T));
                SkipInitializer (0);
                break;
            } else {
                M = MemberDesignator (T, &Inner);
            }
            if (M == 0) {
                SkipInitializer (0);
                break;
            }
            /* What is waiting of a bit-field's byte first, then at the member */
            while (SI.ValBits > 0) {
                DefineBitFieldData (&SI);
            }
            /* oocc#232: a member of a union designated overrides what was
            ** given before for the whole union (C11 6.7.9p17-19, gcc): its
            ** bytes are zero again, then the member is stored
            */
            if (IsTypeUnion (T)) {
                ClearRange (Start, Start + SI.Size);
            }
            if (SI.Offs > MaxOffs) {
                MaxOffs = SI.Offs;
            }
            TagSym     = M;
            SI.Offs    = TagSym->V.Offs;
            SI.BitVal  = 0;
            SI.ValBits = 0;
            if (SymIsBitField (TagSym)) {
                /* At the byte of its first bit, the bits before it not its */
                SI.Offs    += TagSym->Type->A.B.Offs / CHAR_BITS;
                SI.ValBits  = TagSym->Type->A.B.Offs % CHAR_BITS;
                SI.SkipBits = SI.ValBits;
            }
            Image->Cur = Start + SI.Offs;
            if (Inner != 0) {
                /* oocc#221: the anonymous member's level, at the member named */
                SI.Offs += ParseStructInit (TagSym->Type, Braces,
                                            AllowFlexibleMembers && TagSym->NextSym == 0, 1, Inner);
                Image->Cur = Start + SI.Offs;
                goto Member;
            }
            if (DesignatorAhead (&CurTok)) {
                if (SymIsBitField (TagSym) || (!IsTypeArray (TagSym->Type) && !IsClassStruct (TagSym->Type))) {
                    Error ("Designator into a type that has no elements or members");
                    SkipInitializer (0);
                    break;
                }
                SI.Offs += ParseInitInternal (TagSym->Type, Braces,
                                              AllowFlexibleMembers && TagSym->NextSym == 0, 1);
                Image->Cur = Start + SI.Offs;
                goto Member;
            }
            if (CurTok.Tok != TOK_ASSIGN) {
                /* oocc#221 (R229-1): no value read in its place, so that one
                ** error is said, not the value's too
                */
                Error ("'=' expected after the designator");
                SkipInitializer (0);
                break;
            }
            NextToken ();
            goto Value;
        }

        /* Check for excess elements */
        if (TagSym == 0) {
            /* Is there just one trailing comma before a closing curly? */
            if (NextTok.Tok == TOK_RCURLY && CurTok.Tok == TOK_COMMA) {
                /* Skip comma and exit scope */
                NextToken ();
                break;
            }

            if (HasCurly) {
                Error ("Excess elements in %s initializer", GetBasicTypeName (T));
                SkipInitializer (0);
            }
            break;
        }

        /* Check for special members that don't consume the initializer */
        if ((TagSym->Flags & SC_ALIAS) == SC_ALIAS) {
            /* Just skip */
            goto NextMember;
        }

        /* This may be an anonymous bit-field, in which case it doesn't
        ** have an initializer.
        */
        if (SymIsBitField (TagSym) && IsAnonName (TagSym->Name)) {
            if (!IsTypeUnion (T)) {
                /* Account for the data and output it if we have at least a full
                ** byte. We may have more if there was storage unit overlap, for
                ** example two consecutive 7 bit fields. Those would be packed
                ** into 2 bytes.
                */
                SI.ValBits += TagSym->Type->A.B.Width;
                CHECK (SI.ValBits <= CHAR_BIT * sizeof(SI.BitVal));
                /* TODO: Generalize this so any type can be used. */
                CHECK (SI.ValBits <= LONG_BITS);
                while (SI.ValBits >= CHAR_BITS) {
                    DefineBitFieldData (&SI);
                }
            }
            /* Avoid consuming the comma if any */
            goto NextMember;
        }

        /* Skip comma this round */
        if (SkipComma) {
            NextToken ();
            SkipComma = 0;
        }

Value:
        if (SymIsBitField (TagSym)) {

            /* Parse initialization of one field. Bit-fields need a special
            ** handling.
            */
            ExprDesc Field;
            ED_Init (&Field);
            unsigned long Val;
            unsigned Shift;

            /* Calculate the bitmask from the bit-field data */
            unsigned long Mask = shl_l (1UL, TagSym->Type->A.B.Width) - 1UL;

            /* Safety ... */
            CHECK (TagSym->V.Offs * CHAR_BITS + TagSym->Type->A.B.Offs ==
                   SI.Offs     * CHAR_BITS + SI.ValBits);

            /* Read the data, check for a constant integer, do a range check */
            /* (oocc#176: a _Bool field's value made 0 or 1 by its type) */
            Field = ParseScalarInitInternal (IsBoolTarget (TagSym->Type)? type_c99bool : IntPromotion (TagSym->Type), 0);
            if (!ED_IsConstAbsInt (&Field)) {
                Error ("Constant initializer expected");
                ED_MakeConstAbsInt (&Field, 1);
            }

            /* Truncate the initializer value to the width of the bit-field and check if we lost
            ** any useful bits.
            */
            Val = (unsigned long) (Field.IVal & (IValT) Mask);
            if (IsSignUnsigned (TagSym->Type)) {
                if (Field.IVal < 0 || (UIValT) Field.IVal != Val) {
                    /* (oocc#123: the value printed as its type has it) */
                    Warning ("Implicit truncation from '%s' to '%s : %u' in bit-field initializer"
                             " changes value from %s to %lu",
                             GetFullTypeName (Field.Type), GetFullTypeName (TagSym->Type),
                             TagSym->Type->A.B.Width,
                             IsSignUnsigned (Field.Type)? UIValStr ((UIValT) Field.IVal) :
                                                          IValStr (Field.IVal), Val);
                }
            } else {
                /* Sign extend back to 64 bits (oocc#123: IValT, on every
                ** host; the field is at most 32 bits wide)
                */
                unsigned W = TagSym->Type->A.B.Width;
                IValT RestoredVal = (IValT) Val;
                if ((Val & (1UL << (W - 1))) != 0) {
                    RestoredVal = (IValT) ((UIValT) Val | (UIVAL_MAX << W));
                }
                if (Field.IVal != RestoredVal) {
                    Warning ("Implicit truncation from '%s' to '%s : %u' in bit-field initializer"
                             " changes value from %s to %s",
                             GetFullTypeName (Field.Type), GetFullTypeName (TagSym->Type),
                             TagSym->Type->A.B.Width,
                             IsSignUnsigned (Field.Type)? UIValStr ((UIValT) Field.IVal) :
                                                          IValStr (Field.IVal), IValStr (RestoredVal));
                }
            }

            /* Add the value to the currently stored bit-field value */
            Shift = (TagSym->V.Offs - SI.Offs) * CHAR_BITS + TagSym->Type->A.B.Offs;
            SI.BitVal |= (Val << Shift);

            /* Account for the data and output any full bytes we have. */
            SI.ValBits += TagSym->Type->A.B.Width;
            /* Make sure unsigned is big enough to hold the value, 32 bits.
            ** This cannot be more than 32 bits because a 16-bit or 32-bit
            ** bit-field will always be byte-aligned with padding before it
            ** if there are bits from prior fields that haven't been output
            ** yet.
            */
            CHECK (SI.ValBits <= CHAR_BIT * sizeof(SI.BitVal));
            /* TODO: Generalize this so any type can be used. */
            CHECK (SI.ValBits <= LONG_BITS);
            while (SI.ValBits >= CHAR_BITS) {
                DefineBitFieldData (&SI);
            }

        } else {

            /* Standard member. We should never have stuff from a
            ** bit-field left because an anonymous member was added
            ** for padding by ParseStructSpec.
            */
            CHECK (SI.ValBits == 0);

            /* Flexible array members may only be initialized if they are
            ** the last field (or part of the last struct field).
            */
            SI.Offs += ParseInitInternal (TagSym->Type, Braces, AllowFlexibleMembers && TagSym->NextSym == 0, 0);
            Image->Cur = Start + SI.Offs;
        }

Member:
        /* More initializers? */
        if (CurTok.Tok != TOK_COMMA) {
            break;
        }

        /* Skip the comma next round */
        SkipComma = 1;

        /* For unions, only the first named member can be initialized */
        if (IsTypeUnion (T)) {
            TagSym = 0;
            continue;
        }

NextMember:
        /* Next member */
        TagSym = TagSym->NextSym;
    }

    if (HasCurly) {
        /* Consume the closing curly brace */
        ConsumeRCurly ();
    }

    /* If we have data from a bit-field left, output it now */
    CHECK (SI.ValBits < CHAR_BITS);
    DefineBitFieldData (&SI);

    /* If there are struct fields left, reserve additional storage (oocc#122:
    ** zeros only where nothing is)
    */
    if (SI.Offs < SI.Size) {
        Image->Cur = Start + SI.Offs;
        AddZeros (SI.Size - SI.Offs, 1);
        SI.Offs = SI.Size;
    }
    if (MaxOffs > SI.Offs) {
        SI.Offs = MaxOffs;
    }
    Image->Cur = Start + SI.Offs;

    /* Return the actual number of bytes initialized. This number may be
    ** larger than sizeof (Struct) if flexible array members are present and
    ** were initialized (possible in non ANSI mode).
    */
    return SI.Offs;
}



static unsigned ParseVoidInit (Type* T)
/* Parse an initialization of a void variable (special cc65 extension).
** Return the number of bytes initialized.
*/
{
    unsigned Size;

    /* Opening brace */
    ConsumeLCurly ();

    /* Allow an arbitrary list of values */
    Size = 0;
    do {
        ExprDesc Expr = NoCodeConstExpr (hie1);
        switch (GetUnderlyingTypeCode (&Expr.Type[0])) {

            case T_SCHAR:
            case T_UCHAR:
                if (ED_IsConstAbsInt (&Expr)) {
                    /* Make it byte sized */
                    Expr.IVal &= 0xFF;
                }
                DefineData (&Expr);
                Size += SIZEOF_CHAR;
                break;

            case T_PTR:
            case T_ARRAY:
                /* oocc: natively an address is stored in its type's size
                ** (AddrType): 4 bytes for a function pointer, and for any
                ** address in the large data model. Counted as stored.
                */
                if ((CG_TypeOf (Expr.Type) & CF_TYPEMASK) == CF_LONG) {
                    DefineData (&Expr);
                    Size += SIZEOF_LONG;
                    break;
                }
                /* FALLTHROUGH */

            case T_SHORT:
            case T_USHORT:
            case T_INT:
            case T_UINT:
                if (ED_IsConstAbsInt (&Expr)) {
                    /* Make it word sized */
                    Expr.IVal &= 0xFFFF;
                }
                DefineData (&Expr);
                Size += SIZEOF_INT;
                break;

            case T_LONG:
            case T_ULONG:
                if (ED_IsConstAbsInt (&Expr)) {
                    /* Make it dword sized */
                    Expr.IVal &= 0xFFFFFFFF;
                }
                DefineData (&Expr);
                Size += SIZEOF_LONG;
                break;

            default:
                Error ("Illegal type in initialization");
                break;

        }

        if (CurTok.Tok != TOK_COMMA) {
            break;
        }
        NextToken ();

    } while (CurTok.Tok != TOK_RCURLY);

    /* Closing brace */
    ConsumeRCurly ();

    /* Number of bytes determined by initializer */
    if (T->A.U != 0 && T->A.U != Size) {
        Error ("'void' array initialized with elements of variant sizes");
    } else {
        T->A.U = Size;
    }

    /* Return the number of bytes initialized */
    return Size;
}


static unsigned ParseInitInternal (Type* T, int *Braces, int AllowFlexibleMembers, int Desig)
/* Parse initialization of variables. Return the number of data bytes. */
{
    switch (GetUnderlyingTypeCode (T)) {

        case T_SCHAR:
        case T_UCHAR:
        case T_SHORT:
        case T_USHORT:
        case T_INT:
        case T_UINT:
        case T_LONG:
        case T_ULONG:
        case T_LONGLONG:        /* oocc#123 */
        case T_ULONGLONG:
        case T_FLOAT:
        case T_DOUBLE:
            return ParseScalarInit (T);

        case T_PTR:
            return ParsePointerInit (T);

        case T_ARRAY:
            return ParseArrayInit (T, Braces, AllowFlexibleMembers, Desig);

        case T_STRUCT:
        case T_UNION:
            return ParseStructInit (T, Braces, AllowFlexibleMembers, Desig, 0);

        case T_ENUM:
            /* Incomplete enum type must have already raised errors.
            ** Just proceed to consume the value.
            */
            return ParseScalarInit (T);

        case T_VOID:
            if (IS_Get (&Standard) == STD_CC65) {
                /* Special cc65 extension in non-ANSI mode */
                return ParseVoidInit (T);
            }
            /* FALLTHROUGH */

        default:
            Error ("Illegal type");
            return SIZEOF_CHAR;

    }
}



unsigned ParseAutoInit (Type* T, int Offs)
/* oocc 1.5: ParseInit for an automatic aggregate at cc65's stack offset Offs,
** its space made already: an element that isn't constant is stored by code
** made here, which must run after the copy of the data (the caller's)
*/
{
    unsigned Size;
    AutoInit.Active = 1;
    AutoInit.Offs   = Offs;
    AutoInit.Static = 0;
    AutoInit.Label  = 0;
    AutoInit.Tmp    = 0;
    AutoInit.Id     = 0;
    Size = ParseInit (T);
    AutoInit.Active = 0;
    return Size;
}



unsigned ParseInit (Type* T)
/* Parse initialization of variables. Return the number of data bytes. */
{
    /* Current curly braces layers */
    int Braces = 0;
    unsigned Size;

    /* oocc#122: the initializer is held in its image until its end, then
    ** written out in offset order; then any compound literals' data held
    ** while it was made
    */
    PushImage (0);

    /* Parse the initialization. Flexible array members can only be initialized
    ** in cc65 mode.
    */
    Size = ParseInitInternal (T, &Braces, IS_Get (&Standard) == STD_CC65, 0);

    WriteImage (PopImage (), Size);
    if (Image == 0) {
        WritePending ();
    }

    /* The initialization may not generate code on global level, because code
    ** outside function scope will never get executed.
    */
    if (HaveGlobalCode ()) {
        Error ("Non constant initializers");
        RemoveGlobalCode ();
    }

    /* Return the size needed for the initialization */
    return Size;
}



static unsigned LiteralInit (Type* T, int AllowFlexibleMembers)
/* A compound literal's list: a scalar's in its braces, as an aggregate's */
{
    int Braces = 0;
    unsigned Size;
    if (IsTypeArray (T) || IsClassStruct (T)) {
        return ParseInitInternal (T, &Braces, AllowFlexibleMembers, 0);
    }
    NextToken ();
    Size = ParseInitInternal (T, &Braces, 0, 0);
    if (CurTok.Tok == TOK_COMMA) {
        NextToken ();
    }
    ConsumeRCurly ();
    return Size;
}



void ParseCompoundLiteral (const Type* Spec, ExprDesc* Expr)
/* oocc#122: a compound literal, ( type-name ) { initializer-list } (C99
** 6.5.2.5), the current token its '{'. Expr is made the object, an lvalue:
** an array of unknown size takes its size from the list. At file scope, or
** in a static's initializer, the object is static and its elements must be
** constant. oocc#213: in a function it is automatic, as C has it: its object
** is a place of its own in the function's frame of temporaries, made at the
** function's entry with a size put in at its exit, so each call has its own,
** and a literal anywhere in an expression (an argument after others pushed)
** has one (g_tmplit). It is set at each evaluation by a copy of its constant
** elements, then a store of each that isn't.
*/
{
    Type*       T     = TypeDup (Spec);
    unsigned    Size;

    /* What the literal's parse changes of an initializer it is within */
    CodeMark    SavedStart = ElemStart;
    InitPiece*  SavedStore = LastStore;
    int         SavedActive = AutoInit.Active;
    int         SavedOffs   = AutoInit.Offs;
    unsigned    SavedLabel  = AutoInit.Label;
    int         SavedStatic = AutoInit.Static;
    int         SavedTmp    = AutoInit.Tmp;
    unsigned    SavedId     = AutoInit.Id;

    /* In sizeof, its type alone: no data is written, and its code goes */
    int         Uneval = ED_IsUneval (Expr);

    if (IS_Get (&Standard) == STD_C89) {
        Error ("Compound literals are C99, not C89");
    }
    if (IsTypeFunc (T) || IsTypeVoid (T)) {
        Error ("A compound literal of type '%s'", GetFullTypeName (T));
    }

    if (CurrentFunc == 0 || (Image != 0 && !AutoInit.Active)) {

        /* Static, its elements constant: its data after anything being made */
        unsigned  Label = GetLocalDataLabel ();
        segment_t Seg = IsQualConst (GetBaseElementType (T))? SEG_RODATA : SEG_DATA;
        AutoInit.Active = 0;
        AutoInit.Tmp    = 0;
        PushImage (0);
        Size = LiteralInit (T, IS_Get (&Standard) == STD_CC65);
        if (Uneval) {
            DiscardImage (PopImage ());
        } else {
            AddPending (PopImage (), Seg, Label, Size);
        }

        /* The object: a static's lvalue */
        Expr->Flags    = (Expr->Flags & E_MASK_EVAL) | E_LOC_STATIC | E_RTYPE_LVAL;
        Expr->Name     = Label;

    } else {

        /* Set at each evaluation: its constant elements' image copied (the
        ** copy put before the stores of those that aren't, as for a local
        ** aggregate: locals.c). Its size, so its place, is known once its
        ** list is read (an array of unknown size): the stores made in it
        ** have a placeholder for the place, put in then. Its object is made
        ** after anything the list's elements made in the frame.
        */
        unsigned InitLabel = GetLocalDataLabel ();
        unsigned At;
        int      SP;
        CodeMark AfterSpace, BeforeCopy, AfterCopy;
        InitImage* I;
        AutoInit.Active = 1;
        AutoInit.Static = 0;
        AutoInit.Tmp    = 1;
        AutoInit.Offs   = 0;
        AutoInit.Label  = 0;
        AutoInit.Id     = g_tmplitbegin ();
        GetCodePos (&AfterSpace);
        SP = StackPtr;
        PushImage (0);
        Size = LiteralInit (T, 0);
        I = PopImage ();
        if (Uneval) {
            DiscardImage (I);
            At = 0;
        } else {
            AddPending (I, SEG_RODATA, InitLabel, Size);
            At = g_tmplit (Size);
        }
        g_tmplitplace (AutoInit.Id, At);
        /* (The copy's operand is made here for the place it moves to) */
        CHECK (StackPtr == SP);
        GetCodePos (&BeforeCopy);
        g_inittmp (InitLabel, At, Size);
        GetCodePos (&AfterCopy);
        MoveCodeAhead (&BeforeCopy, &AfterCopy, &AfterSpace);

        /* The object: an lvalue at the address in the primary */
        g_tmpspaceaddr (At);
        Expr->Flags    = (Expr->Flags & E_MASK_EVAL) | E_LOC_EXPR | E_RTYPE_LVAL;
        Expr->Name     = 0;
    }

    ElemStart       = SavedStart;
    LastStore       = SavedStore;
    AutoInit.Active = SavedActive;
    AutoInit.Offs   = SavedOffs;
    AutoInit.Label  = SavedLabel;
    AutoInit.Static = SavedStatic;
    AutoInit.Tmp    = SavedTmp;
    AutoInit.Id     = SavedId;

    Expr->IVal     = 0;
    Expr->Type     = T;
    Expr->Sym      = 0;
    Expr->StoreSym = 0;
    if (IsTypeArray (T)) {
        ED_AddrExpr (Expr);
    }
}
