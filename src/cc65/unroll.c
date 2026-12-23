/*****************************************************************************/
/*                                                                           */
/*                                 unroll.c                                  */
/*                                                                           */
/*        oocc: -O2's counted loops, unrolled by two (oocc#127)              */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



/* At -O2 a counted loop's body is made twice, and the loop tests once for
** the two: half its tests and jumps gone, for the bytes of a second body.
** It is done in the front end, where the loop's shape is known from its
** source (which variable counts, to what, by what step, and that nothing
** else changes them), not guessed from the code; the code optimizer then
** works on both bodies as on any code.
**
** The loops (V an auto variable or parameter of a 1- or 2-byte integer type,
** not volatile; E such a variable, an integer constant or an enumerator; each
** clause exactly these tokens):
**
**      for (...; V < E; ++V or V++)      for (...; V > E; --V or V--)
**      for (...; V != E; any of the four)
**      while (V--)
**
** None is unrolled whose body has a break or continue of its own, a goto, a C
** label, a case or default label, inline assembly or no code, or whose body
** stores to V or E, or whose code is more than UNROLL_LIMIT bytes (before the
** code optimizer, scaled by --codesize: 16 at its least, 10). V's or E's
** address made anywhere in the function (& or an address load, before the
** loop or after) keeps a test before each body (UnrollFuncEnd), which is
** always right. A return in the body is: it leaves both copies alike, and V
** dies with the frame. A goto into the body needs a label in it.
**
** The loop runs (E - V) times, or V times for while (V--): once the first
** test passes, V steps by one to E (or to 0) and the test fails first there,
** so the trip count's parity is bit 0 of V ^ E (of V before the first
** decrement). With < and > that needs V's values, converted to the
** comparison's type, to step by one there too until the test fails: V's own
** wrap must not jump towards E. It does only where V is signed, narrower than
** the comparison's type, and that type is unsigned (a signed char against an
** unsigned int, 127 to -128 that is 127 to 65408): such a loop is left as it
** was (Wraps). Every other wrap jumps away from E, so the loop runs on (it
** would at -O too, the same bodies in the same order). != fails only at E,
** and the conversions keep bit 0. The code, for:
**
**          init
**      T:  test, to Bd; else to Brk         (as it was: the first test)
**      Bd: if (V ^ E) & 1, to Mid           (an odd count: one body first)
**      Top: body
**          step
**      Mid: body (a copy)
**          step
**          test, to Top; else to Brk        (once a pair)
**      Brk:
**
** and while (V--):
**
**          test (V--), to P; else to Brk    (the first test)
**      P:  if (V & 1) == 0, to Mid          (V = the count less one)
**      Top: body
**          V--
**      Mid: body (a copy)
**          test (V--), to Top               (once a pair)
**      Brk:
**
** or, where the body never names V, V counts the pairs, halved, and the
** bodies have no V-- between them:
**
**          jmp C0
**      PM: V >>= 1, to Mid                  (an odd count: one body first)
**      C0: test (V--), to P; else to Brk
**      P:  if (V & 1) == 0, to PM
**          V >>= 1
**      Top: body
**      Mid: body (a copy)
**          test (V--), to Top
**      Brk:
**
** After the first test V is the count less one. Halved (as unsigned, its own
** width), it is the number of tests still to pass, and after the last V is
** all ones as C leaves it. Only while (V--) is halved: a for loop's step and
** test name V, and its V must end at E.
**
** Both copies are the same code at the same stack depth, their labels made
** anew in the copy. Where a counter's address is made the parity's branch
** (and while's V--, or its halving) is taken out at the function's end, and
** a test put between the bodies; the other way it is made at the loop's end.
*/



#include <string.h>

/* common */
#include "check.h"
#include "coll.h"
#include "xmalloc.h"

/* cc65 */
#include "asmcode.h"
#include "asmlabel.h"
#include "codegen.h"
#include "codeent.h"
#include "codelab.h"
#include "codeopt.h"
#include "datatype.h"
#include "error.h"
#include "expr.h"
#include "function.h"
#include "global.h"
#include "scanner.h"
#include "segments.h"
#include "stackptr.h"
#include "symtab.h"
#include "unroll.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* The most code a body may have to be made twice, in bytes before the code
** optimizer (its own estimate, CodeEntry's Size), at --codesize 100
*/
#define UNROLL_LIMIT    160

unsigned UnrollLabels = 0;

/* The writes watched: one a loop whose body is being parsed, nested */
#define MAX_WATCHES     16
typedef struct {
    int         Lo[2];                  /* cc65's offsets of V and E */
    int         Hi[2];                  /* and past their ends (Lo == Hi: none) */
    int         Hit;                    /* one was stored to */
    SymEntry*   V;                      /* V */
    int         Named;                  /* V was named */
} Watch;
static Watch     Watches[MAX_WATCHES];
static unsigned  WatchCount = 0;

/* The function's locals whose addresses are made */
static Collection AddrTaken = STATIC_COLLECTION_INITIALIZER;

/* A loop unrolled: which of its two forms it keeps is chosen at the
** function's end. P to Top is the parity's branch (and a halving's V >>= 1);
** X to XEnd, while's V-- between the bodies or a halving's PM; M to Mid, the
** test between the bodies.
*/
typedef struct {
    SymEntry*   V;
    SymEntry*   E;
    CodeEntry*  P;
    CodeEntry*  Top;
    CodeEntry*  X;                      /* or 0 (for) */
    CodeEntry*  XEnd;
    CodeEntry*  M;
    CodeEntry*  Mid;
} Unrolled;
static Collection Done = STATIC_COLLECTION_INITIALIZER;



/*****************************************************************************/
/*                              What is watched                              */
/*****************************************************************************/



void UnrollAddrTaken (SymEntry* Sym)
/* Sym's address is made: a loop counting with it (or to it) isn't unrolled.
** Sym may be 0.
*/
{
    if (Sym != 0 && CollIndex (&AddrTaken, Sym) < 0) {
        CollAppend (&AddrTaken, Sym);
    }
}



void UnrollNamed (SymEntry* Sym)
/* An expression names Sym */
{
    unsigned I;
    for (I = 0; I < WatchCount; ++I) {
        if (Watches[I].V == Sym) {
            Watches[I].Named = 1;
        }
    }
}



void UnrollWrite (int Offs, unsigned Size)
/* The code generator stores Size bytes to the local at cc65's offset Offs */
{
    unsigned I, J;
    long Lo = Offs;
    long Hi = (long) Offs + (long) Size;
    for (I = 0; I < WatchCount; ++I) {
        for (J = 0; J < 2; ++J) {
            if (Watches[I].Lo[J] < Watches[I].Hi[J] &&
                Lo < Watches[I].Hi[J] && Watches[I].Lo[J] < Hi) {
                Watches[I].Hit = 1;
            }
        }
    }
}



static int Counter (const SymEntry* Sym)
/* True if Sym may count or bound a loop: an auto (or a parameter) of a 1- or
** 2-byte integer type, not volatile
*/
{
    unsigned long S = Sym->Flags & SC_STORAGEMASK;
    unsigned Size;
    if ((S != SC_AUTO && S != SC_REGISTER) || (Sym->Flags & SC_TYPEMASK) != 0 ||
        (Sym->Flags & SC_CONST) == SC_CONST || !IsClassInt (Sym->Type) ||
        IsQualVolatile (Sym->Type)) {
        return 0;
    }
    Size = SizeOf (Sym->Type);
    return Size == 1 || Size == 2;
}



/*****************************************************************************/
/*                              The loop's shape                             */
/*****************************************************************************/



void UnrollBegin (UnrollLoop* U, int Kind, unsigned JumpPos)
/* A for or while statement begins (JumpPos: while's "jmp" to its test, the
** code's entry count before it is made)
*/
{
    memset (U, 0, sizeof (*U));
    U->Kind    = Kind;
    U->Code    = CS->Code;
    U->Watch   = -1;
    U->Up      = -1;
    U->JumpPos = JumpPos;
    U->Try     = IS_Get (&Optimize) == OPT_2 && StepOn ("Unroll") &&
                 IS_Get (&CodeSizeFactor) > 0 && ErrorCount == 0;
}



void UnrollTestBegin (UnrollLoop* U)
/* The test (for: its second clause; while: its parenthesis) begins */
{
    U->Tok     = CurTokNum;
    U->TestPos = CS_GetEntryCount (CS->Code);
}



static int Tok (const UnrollLoop* U, unsigned N, token_t T, const SeenTok** Out)
/* True if the test's (or step's) token N was T; *Out (if Out) is it */
{
    const SeenTok* S = TokSeen (U->Tok + N);
    if (Out != 0) {
        *Out = S;
    }
    return S != 0 && S->Tok == T;
}



static int Wraps (const Type* V, const Type* E)
/* True if counter V's wrap jumps towards bound E in their comparison: V
** signed, narrower than the comparison's type, which is unsigned (after the
** usual conversions: int, unsigned int, long or unsigned long)
*/
{
    unsigned VSize = SizeOf (V);
    unsigned CSize, ESize = SizeOf (E);
    int CUnsigned;
    if (IsSignUnsigned (V)) {
        return 0;
    }
    /* Both promoted: to int if narrower, or a 2-byte unsigned stays unsigned */
    CSize = (ESize > 2)? ESize : 2;
    if (ESize > 2) {
        CUnsigned = IsSignUnsigned (E);
    } else {
        CUnsigned = ESize == 2 && IsSignUnsigned (E);
    }
    return CUnsigned && VSize < CSize;
}



void UnrollTestEnd (UnrollLoop* U)
/* The test is parsed: for, up to the ';' (CurTok); while, the ')' too */
{
    const SeenTok* T;
    const SeenTok* Op;
    const Type* ET;
    if (!U->Try) {
        return;
    }
    U->Try = 0;
    if (U->Kind == UNROLL_WHILE) {
        /* ( V -- ) */
        if (CurTokNum != U->Tok + 4 || !Tok (U, 0, TOK_LPAREN, 0) || !Tok (U, 1, TOK_IDENT, &T) ||
            !Tok (U, 2, TOK_DEC, 0) || !Tok (U, 3, TOK_RPAREN, 0)) {
            return;
        }
        U->V = FindSym (T->Ident);
        U->Try = U->V != 0 && Counter (U->V);
        return;
    }
    /* V op E ; */
    if (CurTokNum != U->Tok + 3 || CurTok.Tok != TOK_SEMI || !Tok (U, 0, TOK_IDENT, &T)) {
        return;
    }
    U->V = FindSym (T->Ident);
    if (U->V == 0 || !Counter (U->V)) {
        return;
    }
    Op = TokSeen (U->Tok + 1);
    if (Op == 0) {
        return;
    }
    switch (Op->Tok) {
        case TOK_LT: U->Up = 1;  break;
        case TOK_GT: U->Up = 0;  break;
        case TOK_NE: U->Up = -1; break;
        default:     return;
    }
    T = TokSeen (U->Tok + 2);
    if (T == 0) {
        return;
    }
    if (T->Tok == TOK_ICONST || T->Tok == TOK_CCONST) {
        U->EVal = T->IVal;
        ET = T->Tok == TOK_ICONST && T->Type != 0? T->Type : type_int;
    } else if (T->Tok == TOK_IDENT) {
        SymEntry* E = FindSym (T->Ident);
        if (E == 0) {
            return;
        }
        if ((E->Flags & SC_CONST) == SC_CONST) {
            U->EVal = E->V.ConstVal;
        } else if (Counter (E) && E != U->V) {
            U->E = E;
        } else {
            return;
        }
        ET = E->Type;
    } else {
        return;
    }
    if (U->Up >= 0 && Wraps (U->V->Type, ET)) {
        return;
    }
    U->Try = 1;
}



void UnrollStepBegin (UnrollLoop* U)
/* for: the third clause begins */
{
    U->Tok = CurTokNum;
}



void UnrollStepEnd (UnrollLoop* U)
/* for: the third clause is parsed, up to the ')' (CurTok) */
{
    const SeenTok* A;
    const SeenTok* B;
    const SeenTok* Id;
    int Inc;
    if (!U->Try) {
        return;
    }
    U->Try = 0;
    A = TokSeen (U->Tok);
    B = TokSeen (U->Tok + 1);
    if (CurTokNum != U->Tok + 2 || CurTok.Tok != TOK_RPAREN || A == 0 || B == 0) {
        return;
    }
    /* ++V, V++, --V or V-- */
    if (A->Tok == TOK_IDENT && (B->Tok == TOK_INC || B->Tok == TOK_DEC)) {
        Id = A;
        Inc = B->Tok == TOK_INC;
    } else if (B->Tok == TOK_IDENT && (A->Tok == TOK_INC || A->Tok == TOK_DEC)) {
        Id = B;
        Inc = A->Tok == TOK_INC;
    } else {
        return;
    }
    if (FindSym (Id->Ident) != U->V || (U->Up >= 0 && U->Up != Inc)) {
        return;
    }
    U->Try = 1;
}



void UnrollBodyBegin (UnrollLoop* U, LoopDesc* Loop)
/* The body begins (its code from here) */
{
    U->Loop    = Loop;
    U->Labels  = UnrollLabels;
    U->BodyPos = CS_GetEntryCount (CS->Code);
    if (!U->Try || WatchCount >= MAX_WATCHES) {
        U->Try = 0;
        return;
    }
    /* Watch the stores to V and E */
    U->Watch = (int) WatchCount++;
    Watches[U->Watch].Lo[0] = U->V->V.Offs;
    Watches[U->Watch].Hi[0] = U->V->V.Offs + (int) SizeOf (U->V->Type);
    if (U->E != 0) {
        Watches[U->Watch].Lo[1] = U->E->V.Offs;
        Watches[U->Watch].Hi[1] = U->E->V.Offs + (int) SizeOf (U->E->Type);
    } else {
        Watches[U->Watch].Lo[1] = Watches[U->Watch].Hi[1] = 0;
    }
    Watches[U->Watch].Hit = 0;
    Watches[U->Watch].V = U->V;
    Watches[U->Watch].Named = 0;
}



void UnrollBodyEnd (UnrollLoop* U, unsigned StepPos, unsigned StepEnd)
/* The body is parsed, its code not yet moved (for: the step's code is from
** StepPos up to StepEnd; while: the test's). Always called once the body
** began.
*/
{
    CodeSeg* S = CS->Code;
    unsigned End = CS_GetEntryCount (S);
    if (U->Watch >= 0) {
        /* (the watches nest as the loops do) */
        if (Watches[U->Watch].Hit) {
            U->Try = 0;
        }
        U->Halve = U->Kind == UNROLL_WHILE && !Watches[U->Watch].Named;
        WatchCount = (unsigned) U->Watch;
        U->Watch = -1;
    }
    if (!U->Try) {
        return;
    }
    U->Try = 0;
    if (S != U->Code || U->Loop == 0 || U->Loop->Exits != 0 || UnrollLabels != U->Labels ||
        End <= U->BodyPos || StepEnd <= StepPos || StepEnd > U->BodyPos) {
        return;
    }
    U->BodyFirst = CS_GetEntry (S, U->BodyPos);
    if (U->Kind == UNROLL_FOR) {
        if (StepPos <= U->TestPos) {
            return;
        }
        U->TestFirst = CS_GetEntry (S, U->TestPos);
        U->StepFirst = CS_GetEntry (S, StepPos);
        U->StepLast  = CS_GetEntry (S, StepEnd - 1);
    } else {
        if (StepPos != U->JumpPos + 1) {
            return;
        }
        U->Jump      = CS_GetEntry (S, U->JumpPos);
        U->TestFirst = CS_GetEntry (S, StepPos);
    }
    U->Try = 1;
}



/*****************************************************************************/
/*                                The copies                                 */
/*****************************************************************************/



static int Index (CodeSeg* S, CodeEntry* E)
/* E's index in S, or -1 */
{
    return CollIndex (&S->Entries, E);
}



static int InRange (CodeSeg* S, CodeEntry* E, unsigned From, unsigned To)
/* True if E is one of S's entries From up to To */
{
    int I = Index (S, E);
    return I >= (int) From && I < (int) To;
}



static void Clone (CodeSeg* S, unsigned From, unsigned To, CodeLabel* MapFrom, CodeLabel* MapTo,
                   Collection* Out)
/* S's entries From up to To copied into Out (not into S), each label they
** own made anew (one a copy of an entry), their jumps to those labels to the
** new ones, and jumps to MapFrom (if not 0) to MapTo; other jumps as they are
*/
{
    Collection Old = AUTO_COLLECTION_INITIALIZER;
    Collection New = AUTO_COLLECTION_INITIALIZER;
    unsigned I, J;
    for (I = From; I < To; ++I) {
        CodeEntry* E = CS_GetEntry (S, I);
        CodeEntry* C = NewCodeEntry (E->OPC, E->AM, E->Arg, 0, E->LI);
        C->Flags = E->Flags;
        C->Info  = E->Info;
        for (J = 0; J < CE_GetLabelCount (E); ++J) {
            CollAppend (&Old, CE_GetLabel (E, J));
            CollAppend (&New, J == 0? CS_NewLabelAt (S, C) : CE_GetLabel (C, 0));
        }
        CollAppend (Out, C);
    }
    for (I = From; I < To; ++I) {
        CodeEntry* E = CS_GetEntry (S, I);
        if (E->JumpTo != 0) {
            CodeLabel* L = E->JumpTo;
            int K = CollIndex (&Old, L);
            if (L == MapFrom) {
                L = MapTo;
            } else if (K >= 0) {
                L = CollAt (&New, (unsigned) K);
            }
            CL_AddRef (L, CollAt (Out, I - From));
        }
    }
    DoneCollection (&Old);
    DoneCollection (&New);
}



static void Insert (CodeSeg* S, Collection* C, unsigned At)
/* C's entries into S, the first at index At */
{
    unsigned I;
    for (I = 0; I < CollCount (C); ++I) {
        CS_InsertEntry (S, CollAt (C, I), At + I);
    }
}



static void Take (CodeSeg* S, unsigned From, Collection* Out)
/* S's entries from From to its end taken out of it, into Out, as they are */
{
    while (CS_GetEntryCount (S) > From) {
        CollAppend (Out, CS_GetEntry (S, From));
        CollDelete (&S->Entries, From);
    }
}



static int OwnLabels (CodeSeg* S, unsigned From, unsigned To, CodeLabel* Entry)
/* True if every label S's entries From up to To own is jumped to only from
** them, but Entry (the range's own entry, which may be jumped to from out of
** it; if 0, any label on the range's first entry), and nothing in the range is
** inline assembly
*/
{
    unsigned I, J, K;
    for (I = From; I < To; ++I) {
        CodeEntry* E = CS_GetEntry (S, I);
        if ((E->Flags & CEF_ASMLINE) != 0) {
            return 0;
        }
        for (J = 0; J < CE_GetLabelCount (E); ++J) {
            CodeLabel* L = CE_GetLabel (E, J);
            if (L == Entry || (Entry == 0 && I == From)) {
                continue;
            }
            for (K = 0; K < CL_GetRefCount (L); ++K) {
                if (!InRange (S, CL_GetRef (L, K), From, To)) {
                    return 0;
                }
            }
        }
    }
    return 1;
}



static int EndLabels (CodeSeg* S, unsigned From, unsigned To, Collection* Ends)
/* The labels on the entry after the body (From up to To) that the body jumps
** to (its end: an if's at its last statement) into Ends; false if one of them
** is jumped to from elsewhere too
*/
{
    CodeEntry* After = CS_GetEntry (S, To);
    unsigned J, K;
    for (J = 0; J < CE_GetLabelCount (After); ++J) {
        CodeLabel* L = CE_GetLabel (After, J);
        unsigned In = 0;
        for (K = 0; K < CL_GetRefCount (L); ++K) {
            if (InRange (S, CL_GetRef (L, K), From, To)) {
                ++In;
            }
        }
        if (In != 0 && In != CL_GetRefCount (L)) {
            return 0;
        }
        if (In != 0) {
            CollAppend (Ends, L);
        }
    }
    return 1;
}



static void MoveEnds (CodeSeg* S, Collection* Ends, unsigned From, unsigned To, CodeEntry* Next)
/* The body's (From up to To) jumps to its end (Ends' labels) go to Next, a
** new entry after it; the copy's keep them, to the entry after the copy
*/
{
    CodeLabel* Z = 0;
    unsigned I, K;
    for (I = 0; I < CollCount (Ends); ++I) {
        CodeLabel* L = CollAt (Ends, I);
        Collection Refs = AUTO_COLLECTION_INITIALIZER;
        for (K = 0; K < CL_GetRefCount (L); ++K) {
            if (InRange (S, CL_GetRef (L, K), From, To)) {
                CollAppend (&Refs, CL_GetRef (L, K));
            }
        }
        for (K = 0; K < CollCount (&Refs); ++K) {
            if (Z == 0) {
                Z = CS_NewLabelAt (S, Next);
            }
            CS_MoveLabelRef (S, CollAt (&Refs, K), Z);
        }
        DoneCollection (&Refs);
    }
}



static int BodyFits (CodeSeg* S, unsigned From, unsigned To)
/* True if the body's code, From up to To, is no more than the limit */
{
    unsigned long Limit = (unsigned long) UNROLL_LIMIT * (unsigned long) IS_Get (&CodeSizeFactor) / 100;
    unsigned long Bytes = 0;
    unsigned I;
    for (I = From; I < To; ++I) {
        Bytes += CS_GetEntry (S, I)->Size;
    }
    return Bytes <= Limit;
}



static void CopyInner (CodeSeg* S, unsigned From, unsigned To, Collection* Copy)
/* For each loop unrolled within the body (From up to To), its copy in Copy
** is one too
*/
{
    unsigned I, N = CollCount (&Done);
    for (I = 0; I < N; ++I) {
        const Unrolled* R = CollAt (&Done, I);
        int P = Index (S, R->P);
        if (P >= (int) From && P < (int) To) {
            Unrolled* C = xmalloc (sizeof (Unrolled));
            C->V   = R->V;
            C->E   = R->E;
            C->P   = CollAt (Copy, (unsigned) P - From);
            C->Top = CollAt (Copy, CS_GetEntryIndex (S, R->Top) - From);
            C->X   = R->X? CollAt (Copy, CS_GetEntryIndex (S, R->X) - From) : 0;
            C->XEnd = R->X? CollAt (Copy, CS_GetEntryIndex (S, R->XEnd) - From) : 0;
            C->M   = CollAt (Copy, CS_GetEntryIndex (S, R->M) - From);
            C->Mid = CollAt (Copy, CS_GetEntryIndex (S, R->Mid) - From);
            CollAppend (&Done, C);
        }
    }
}



static void Remember (SymEntry* V, SymEntry* E, CodeEntry* P, CodeEntry* Top, CodeEntry* X,
                      CodeEntry* XEnd, CodeEntry* M, CodeEntry* Mid)
/* A loop unrolled, its form chosen at the function's end */
{
    Unrolled* R = xmalloc (sizeof (Unrolled));
    R->V = V;
    R->E = E;
    R->P = P;
    R->Top = Top;
    R->X = X;
    R->XEnd = XEnd;
    R->M = M;
    R->Mid = Mid;
    CollAppend (&Done, R);
}



static CGFlags LoadFlags (const SymEntry* Sym)
/* How V or E is loaded: as an unsigned int (only its bit 0 is used) */
{
    return SizeOf (Sym->Type) == 1? (CF_CHAR | CF_UNSIGNED) : (CF_INT | CF_UNSIGNED);
}



/*****************************************************************************/
/*                                The two loops                              */
/*****************************************************************************/



void UnrollFor (UnrollLoop* U, unsigned BodyLabel)
/* A for statement's code, the step moved below the body: unrolled by two if
** the loop qualifies (before the break label is defined)
*/
{
    CodeSeg* S = CS->Code;
    int T, B, F, L;
    unsigned Mid;
    CodeLabel* LBody;
    CodeLabel* LMid;
    CodeLabel* LTop;
    Collection P    = AUTO_COLLECTION_INITIALIZER;
    Collection Body = AUTO_COLLECTION_INITIALIZER;
    Collection Step = AUTO_COLLECTION_INITIALIZER;
    Collection M    = AUTO_COLLECTION_INITIALIZER;
    Collection Last = AUTO_COLLECTION_INITIALIZER;
    Collection Ends = AUTO_COLLECTION_INITIALIZER;

    if (!U->Try || S != U->Code || CS_HavePendingLabel (S)) {
        return;
    }
    /* The code: test (T), body (B), step (F up to L, its "jmp" to the test) */
    T = Index (S, U->TestFirst);
    B = Index (S, U->BodyFirst);
    F = Index (S, U->StepFirst);
    L = Index (S, U->StepLast);
    LBody = CS_LookupLabel (S, LocalLabelName (BodyLabel));
    if (T < 0 || B <= T || F <= B || L <= F || L != (int) CS_GetEntryCount (S) - 1 ||
        LBody == 0 || LBody->Owner != U->BodyFirst ||
        U->StepLast->OPC != OP65_JMP || U->StepLast->JumpTo == 0 ||
        U->StepLast->JumpTo->Owner != U->TestFirst || CE_HasLabel (U->StepLast) ||
        !BodyFits (S, (unsigned) B, (unsigned) F) ||
        !OwnLabels (S, (unsigned) B, (unsigned) F, LBody) ||
        !OwnLabels (S, (unsigned) T, (unsigned) B, 0) ||
        !EndLabels (S, (unsigned) B, (unsigned) F, &Ends)) {
        DoneCollection (&Ends);
        return;
    }

    /* The parity's branch, made here at the end and taken out */
    Mid = GetLocalLabel ();
    {
        unsigned N = CS_GetEntryCount (S);
        if (U->E != 0) {
            g_getlocal (LoadFlags (U->E), U->E->V.Offs);
            g_push (CF_INT | CF_UNSIGNED, 0);
            g_getlocal (LoadFlags (U->V), U->V->V.Offs);
            g_xor (CF_INT | CF_UNSIGNED, 0);
            g_and (CF_INT | CF_UNSIGNED | CF_CONST, 1);
            g_truejump (0, Mid);
        } else {
            g_getlocal (LoadFlags (U->V), U->V->V.Offs);
            g_and (CF_INT | CF_UNSIGNED | CF_CONST, 1);
            if ((U->EVal & 1) != 0) {
                g_falsejump (0, Mid);
            } else {
                g_truejump (0, Mid);
            }
        }
        Take (S, N, &P);
    }
    LMid = CS_LookupLabel (S, LocalLabelName (Mid));
    CHECK (LMid != 0 && CollCount (&P) > 0);

    /* The copies: the body, the step (not its jump), the test between the
    ** bodies and the test at the end
    */
    Clone (S, (unsigned) B, (unsigned) F, 0, 0, &Body);
    CopyInner (S, (unsigned) B, (unsigned) F, &Body);
    Clone (S, (unsigned) F, (unsigned) L, 0, 0, &Step);
    LTop = CS_NewLabelAt (S, U->BodyFirst);
    Clone (S, (unsigned) T, (unsigned) B, LBody, LMid, &M);
    Clone (S, (unsigned) T, (unsigned) B, LBody, LTop, &Last);
    MoveEnds (S, &Ends, (unsigned) B, (unsigned) F, CollAt (&Step, 0));
    CE_MoveLabel (LBody, CollAt (&P, 0));
    CE_AttachLabel (CollAt (&Body, 0), LMid);

    /* In their places */
    Insert (S, &P, (unsigned) B);
    F = CS_GetEntryIndex (S, U->StepFirst);
    Insert (S, &Body, (unsigned) F);
    Insert (S, &M, (unsigned) F);
    Insert (S, &Step, (unsigned) F);
    L = CS_GetEntryIndex (S, U->StepLast);
    Insert (S, &Last, (unsigned) L);
    CS_DelEntry (S, CS_GetEntryIndex (S, U->StepLast));

    Remember (U->V, U->E, CollAt (&P, 0), U->BodyFirst, 0, 0, CollAt (&M, 0), CollAt (&Body, 0));

    DoneCollection (&P);
    DoneCollection (&Body);
    DoneCollection (&Step);
    DoneCollection (&M);
    DoneCollection (&Last);
    DoneCollection (&Ends);
}



static void Halve (const SymEntry* V)
/* V >>= 1, V as unsigned of its own width */
{
    CGFlags F = LoadFlags (V);
    g_getlocal (F, V->V.Offs);
    g_asr (CF_INT | CF_UNSIGNED | CF_CONST, 1);
    g_putlocal (F | CF_NOKEEP, V->V.Offs, 0);
}



void UnrollWhile (UnrollLoop* U, unsigned LoopLabel, unsigned CondLabel, unsigned BreakLabel)
/* A while statement's code, the test moved below the body: unrolled by two if
** the loop qualifies (before the break label is defined)
*/
{
    CodeSeg* S = CS->Code;
    int J, B, C;
    unsigned Mid, PMLabel, N;
    CodeLabel* LLoop;
    CodeLabel* LCond;
    CodeLabel* LMid;
    CodeLabel* LP;
    Collection P    = AUTO_COLLECTION_INITIALIZER;
    Collection H    = AUTO_COLLECTION_INITIALIZER;
    Collection PM   = AUTO_COLLECTION_INITIALIZER;
    Collection D    = AUTO_COLLECTION_INITIALIZER;
    Collection Brk1 = AUTO_COLLECTION_INITIALIZER;
    Collection Brk2 = AUTO_COLLECTION_INITIALIZER;
    Collection Body = AUTO_COLLECTION_INITIALIZER;
    Collection C0   = AUTO_COLLECTION_INITIALIZER;
    Collection M    = AUTO_COLLECTION_INITIALIZER;
    Collection Ends = AUTO_COLLECTION_INITIALIZER;

    if (!U->Try || S != U->Code || CS_HavePendingLabel (S)) {
        return;
    }
    /* The code: the jump to the test (J), body (B), test (C, to the end) */
    J = Index (S, U->Jump);
    B = Index (S, U->BodyFirst);
    C = Index (S, U->TestFirst);
    LLoop = CS_LookupLabel (S, LocalLabelName (LoopLabel));
    LCond = CS_LookupLabel (S, LocalLabelName (CondLabel));
    if (J < 0 || B != J + 1 || C <= B || LLoop == 0 || LLoop->Owner != U->BodyFirst ||
        LCond == 0 || LCond->Owner != U->TestFirst ||
        U->Jump->OPC != OP65_JMP || U->Jump->JumpTo != LCond ||
        !BodyFits (S, (unsigned) B, (unsigned) C) ||
        !OwnLabels (S, (unsigned) B, (unsigned) C, LLoop) ||
        !OwnLabels (S, (unsigned) C, CS_GetEntryCount (S), 0) ||
        !EndLabels (S, (unsigned) B, (unsigned) C, &Ends)) {
        DoneCollection (&Ends);
        return;
    }

    /* Made here at the end and taken out: the parity's branch, V-- (or the
    ** halvings, H after the parity's branch and PM for an odd count) and the
    ** two tests' jumps to the break label
    */
    Mid = GetLocalLabel ();
    PMLabel = GetLocalLabel ();
    N = CS_GetEntryCount (S);
    g_getlocal (LoadFlags (U->V), U->V->V.Offs);
    g_and (CF_INT | CF_UNSIGNED | CF_CONST, 1);
    g_falsejump (0, U->Halve? PMLabel : Mid);
    Take (S, N, &P);
    if (U->Halve) {
        Halve (U->V);
        Take (S, N, &H);
        g_defcodelabel (PMLabel);
        Halve (U->V);
        g_jump (Mid);
        Take (S, N, &PM);
    } else {
        g_subeqlocal (CG_TypeOf (U->V->Type) | CF_STACK | CF_FORCECHAR | CF_CONST | CF_NOKEEP,
                      U->V->V.Offs, 1);
        Take (S, N, &D);
    }
    g_jump (BreakLabel);
    Take (S, N, &Brk1);
    g_jump (BreakLabel);
    Take (S, N, &Brk2);
    LMid = CS_LookupLabel (S, LocalLabelName (Mid));
    CHECK (LMid != 0 && CollCount (&P) > 0 &&
           (U->Halve? CollCount (&H) > 0 && CollCount (&PM) > 0 : CollCount (&D) > 0) &&
           CollCount (&Brk1) == 1 && CollCount (&Brk2) == 1);

    /* The copies: the body, the first test and the test between the bodies */
    Clone (S, (unsigned) B, (unsigned) C, 0, 0, &Body);
    CopyInner (S, (unsigned) B, (unsigned) C, &Body);
    LP = CS_NewLabelAt (S, CollAt (&P, 0));
    Clone (S, (unsigned) C, CS_GetEntryCount (S), LLoop, LP, &C0);
    CollAppend (&C0, CollAt (&Brk1, 0));
    Clone (S, (unsigned) C, CS_GetEntryCount (S), LLoop, LMid, &M);
    CollAppend (&M, CollAt (&Brk2, 0));
    /* (the original body's jumps to its end go to what follows it: V--, or
    ** with the halving the test between the bodies, M, falling into Mid)
    */
    MoveEnds (S, &Ends, (unsigned) B, (unsigned) C, CollAt (U->Halve? &M : &D, 0));
    CS_MoveLabelRef (S, U->Jump, CS_NewLabelAt (S, CollAt (&C0, 0)));
    CE_AttachLabel (CollAt (&Body, 0), LMid);

    /* In their places */
    B = CS_GetEntryIndex (S, U->BodyFirst);
    if (U->Halve) {
        Insert (S, &H, (unsigned) B);
    }
    Insert (S, &P, (unsigned) B);
    Insert (S, &C0, (unsigned) B);
    if (U->Halve) {
        Insert (S, &PM, (unsigned) B);
    }
    C = CS_GetEntryIndex (S, U->TestFirst);
    Insert (S, &Body, (unsigned) C);
    Insert (S, &M, (unsigned) C);
    if (U->Halve) {
        Remember (U->V, 0, CollAt (&P, 0), U->BodyFirst, CollAt (&PM, 0), CollAt (&C0, 0),
                  CollAt (&M, 0), CollAt (&Body, 0));
    } else {
        Insert (S, &D, (unsigned) C);
        Remember (U->V, 0, CollAt (&P, 0), U->BodyFirst, CollAt (&D, 0), CollAt (&M, 0),
                  CollAt (&M, 0), CollAt (&Body, 0));
    }

    DoneCollection (&P);
    DoneCollection (&H);
    DoneCollection (&PM);
    DoneCollection (&D);
    DoneCollection (&Brk1);
    DoneCollection (&Brk2);
    DoneCollection (&Body);
    DoneCollection (&C0);
    DoneCollection (&M);
    DoneCollection (&Ends);
}



/*****************************************************************************/
/*                            At the function's end                          */
/*****************************************************************************/



static void Drop (CodeSeg* S, CodeEntry* First, CodeEntry* End)
/* S's entries from First up to End taken out (their labels go to End) */
{
    unsigned I = CS_GetEntryIndex (S, First);
    unsigned J = CS_GetEntryIndex (S, End);
    CHECK (I <= J);
    CS_DelEntries (S, I, J - I);
}



void UnrollFuncEnd (void)
/* The function's code is complete: each loop unrolled keeps one test a pair
** of bodies, or a test each if its counter's or bound's address is made
*/
{
    CodeSeg* S = CS->Code;
    unsigned I;
    for (I = 0; I < CollCount (&Done); ++I) {
        Unrolled* R = CollAt (&Done, I);
        if (CollIndex (&AddrTaken, R->V) >= 0 ||
            (R->E != 0 && CollIndex (&AddrTaken, R->E) >= 0)) {
            /* A test before each body: no parity's branch, nor V-- (nor
            ** the halving)
            */
            Drop (S, R->P, R->Top);
            if (R->X != 0) {
                Drop (S, R->X, R->XEnd);
            }
        } else {
            /* One test a pair: none between the bodies */
            Drop (S, R->M, R->Mid);
        }
        xfree (R);
    }
    CollDeleteAll (&Done);
    CollDeleteAll (&AddrTaken);
    WatchCount = 0;
    UnrollLabels = 0;
}
