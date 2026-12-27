/*****************************************************************************/
/*                                                                           */
/*                                objcpool.c                                 */
/*                                                                           */
/*   oocc: Objective-C's @autoreleasepool blocks, drained on every way out   */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



/* oocc#248: `@autoreleasepool { ... }` pushes a pool on entry, by the
** runtime's __objc_pool_push (libsrc/objc/NSAutoreleasePool.m), into a hidden
** local of 4 bytes pushed on the stack, and drains it, by __objc_pool_pop, on
** every way out of the block: its end, a return (its value made first, and
** kept in A and X across the drain), a break or a continue to a loop or a
** switch outside it, and a goto to a label outside it. A pool drained drains
** the pools inside it first, so a jump out of several blocks drains only the
** outermost of them. A loop, a switch and each label record the innermost
** block they are in; for a goto back the label's is known, and the drain is
** written as for a break. For a goto forward it isn't yet: the goto tests a
** word in RODATA against each block it is in, and drains the one it names;
** the label defines the word (as cc65's goto defines its late stack
** adjustment, symtab.c). A jump into a block, by a goto or a case label,
** would leave a pool undrained or drain one never pushed, and is refused.
*/



/* common */
#include "coll.h"
#include "xmalloc.h"

/* cc65 */
#include "asmlabel.h"
#include "codegen.h"
#include "error.h"
#include "objcpool.h"
#include "stackptr.h"
#include "symtab.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* The runtime's two entries, as g_call names them (one '_' fewer) */
#define POOL_PUSH       "__objc_pool_push"
#define POOL_POP        "__objc_pool_pop"

/* The innermost block, and every block of the function (labels and loops
** point at them until its end)
*/
static ObjCPool*        Inner = 0;
static Collection       Blocks = STATIC_COLLECTION_INITIALIZER;

/* The word the last goto forward left to its label (0 for none) */
static unsigned         Late = 0;



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



ObjCPool* ObjCPoolNow (void)
/* The innermost @autoreleasepool block the code being compiled is in, 0 for
** none: what a label, a loop or a switch records of where it is
*/
{
    return Inner;
}



int ObjCPoolWithin (const ObjCPool* In, const ObjCPool* Outer)
/* True if the code in In is in Outer too (Outer 0, or In or a block it is
** inside)
*/
{
    for (; In != 0; In = In->Outer) {
        if (In == Outer) {
            return 1;
        }
    }
    return Outer == 0;
}



static const ObjCPool* Leaving (const ObjCPool* From, const ObjCPool* To)
/* The outermost block a jump from From to To leaves, 0 for none: To is From
** or a block it is inside
*/
{
    const ObjCPool* P = 0;
    for (; From != To && From != 0; From = From->Outer) {
        P = From;
    }
    return P;
}



static void Drain (const ObjCPool* P)
/* Drain the pool of the block P, which the code being compiled is in */
{
    g_getlocal (CF_LONG | CF_UNSIGNED, P->Offs);
    g_call (0, POOL_POP, 0);
}



void ObjCPoolEnter (void)
/* CurTok is the block's '{': push a pool, into a hidden local (StackPtr
** moves 4 bytes down), and make the block the innermost
*/
{
    ObjCPool* P = xmalloc (sizeof (ObjCPool));

    g_call (0, POOL_PUSH, 0);
    g_push (CF_LONG | CF_UNSIGNED, 0);
    P->Outer = Inner;
    P->Depth = Inner? Inner->Depth + 1 : 1;
    P->Offs  = StackPtr;
    CollAppend (&Blocks, P);
    Inner = P;
}



void ObjCPoolLeave (int Reached)
/* After the block's '}': if its end is Reached, drain its pool and drop the
** local; the block is no longer the innermost
*/
{
    if (Reached) {
        Drain (Inner);
        g_space (StackPtr - (Inner->Offs + 4));
    }
    StackPtr = Inner->Offs + 4;
    Inner = Inner->Outer;
}



void ObjCPoolExit (ObjCPool* To, int KeepPrimary)
/* A jump to code in To (0: outside every block) from the code being compiled
** (a return, a break, a continue, a goto back): drain the pool of the block
** outermost of those it leaves, which drains the ones inside it first; with
** KeepPrimary, A and X (a return's value) kept. To is ObjCPoolNow () or a
** block it is inside.
*/
{
    const ObjCPool* P = Leaving (Inner, To);
    if (P == 0) {
        return;
    }
    if (KeepPrimary) {
        g_push (CF_LONG | CF_UNSIGNED, 0);
    }
    Drain (P);
    if (KeepPrimary) {
        g_pullfirst (4);                /* PLA, PLX: what g_push pushed */
    }
}



void ObjCPoolGoto (const char* Label)
/* CurTok names the label of a goto: drain what the goto leaves (the label
** found later, by a word defined then), or refuse a jump into a block
*/
{
    SymEntry* E = FindLabelSym (Label);
    const ObjCPool* P;
    unsigned Done;

    Late = 0;
    if (E != 0 && SymIsDef (E)) {
        /* Back: the label's block is known */
        unsigned I;
        for (I = 0; I < CollCount (E->V.L.DefsOrRefs); ++I) {
            const DefOrRef* D = CollConstAt (E->V.L.DefsOrRefs, I);
            if ((D->Flags & SC_DEF) != 0) {
                if (!ObjCPoolWithin (Inner, D->Pool)) {
                    Error ("A goto into an @autoreleasepool block: '%s' is inside one this goto is not", Label);
                } else {
                    ObjCPoolExit (D->Pool, 0);
                }
                break;
            }
        }
        return;
    }
    if (Inner == 0) {
        /* Out of no block: nothing to drain (the label refuses a jump in) */
        return;
    }

    /* Forward: drain the block the word names, its Depth, 0 for none */
    Late = GetLocalDataLabel ();
    Done = GetLocalLabel ();
    for (P = Inner; P != 0; P = P->Outer) {
        unsigned Next = GetLocalLabel ();
        g_lateeq (Late, P->Depth, Next);
        Drain (P);
        g_jump (Done);
        g_defcodelabel (Next);
    }
    g_defcodelabel (Done);
}



unsigned ObjCPoolTakeLate (void)
/* The word ObjCPoolGoto left to be defined by a goto's label, now its
** reference's (0 for none)
*/
{
    unsigned L = Late;
    Late = 0;
    return L;
}



void ObjCPoolLabel (const char* Label, ObjCPool* From, unsigned Word, unsigned Line)
/* Label is defined, and a goto to it before, at Line in From, waits on the
** word Word (0 for none): define it, the block to drain, or refuse a jump
** into a block
*/
{
    const ObjCPool* P;
    if (!ObjCPoolWithin (From, Inner)) {
        Error ("The goto at line %u into an @autoreleasepool block: '%s' is inside one the goto is not", Line, Label);
        P = 0;
    } else {
        P = Leaving (From, Inner);
    }
    if (Word != 0) {
        g_userodata ();
        g_defdatalabel (Word);
        g_defdata (CF_CONST | CF_INT, P? P->Depth : 0, 0);
    }
}



void ObjCPoolFuncEnd (void)
/* The function is compiled: forget its blocks */
{
    unsigned I;
    for (I = 0; I < CollCount (&Blocks); ++I) {
        xfree (CollAt (&Blocks, I));
    }
    CollDeleteAll (&Blocks);
    Inner = 0;
    Late = 0;
}
