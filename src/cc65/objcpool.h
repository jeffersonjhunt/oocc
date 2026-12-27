/*****************************************************************************/
/*                                                                           */
/*                                objcpool.h                                 */
/*                                                                           */
/*   oocc: Objective-C's @autoreleasepool blocks, drained on every way out   */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



#ifndef OBJCPOOL_H
#define OBJCPOOL_H



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* An @autoreleasepool block of the function being compiled: its pool is the
** word pair at Offs, a hidden local; the blocks it is inside are Outer's
*/
typedef struct ObjCPool ObjCPool;
struct ObjCPool {
    ObjCPool*   Outer;          /* the block it is inside, 0 for none */
    unsigned    Depth;          /* 1 for a block inside none */
    int         Offs;           /* the pool's local, as a local's V.Offs */
};



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



ObjCPool* ObjCPoolNow (void);
/* The innermost @autoreleasepool block the code being compiled is in, 0 for
** none: what a label, a loop or a switch records of where it is
*/

void ObjCPoolEnter (void);
/* CurTok is the block's '{': push a pool, into a hidden local (StackPtr
** moves 4 bytes down), and make the block the innermost
*/

void ObjCPoolLeave (int Reached);
/* After the block's '}': if its end is Reached, drain its pool and drop the
** local; the block is no longer the innermost
*/

void ObjCPoolExit (ObjCPool* To, int KeepPrimary);
/* A jump to code in To (0: outside every block) from the code being compiled
** (a return, a break, a continue, a goto back): drain the pool of the block
** outermost of those it leaves, which drains the ones inside it first; with
** KeepPrimary, A and X (a return's value) kept. To is ObjCPoolNow () or a
** block it is inside.
*/

void ObjCPoolGoto (const char* Label);
/* CurTok names the label of a goto: drain what the goto leaves (the label
** found later, by a word defined then), or refuse a jump into a block
*/

unsigned ObjCPoolTakeLate (void);
/* The word ObjCPoolGoto left to be defined by a goto's label, now its
** reference's (0 for none)
*/

void ObjCPoolLabel (const char* Label, ObjCPool* From, unsigned Late, unsigned Line);
/* Label is defined, and a goto to it before, at Line in From, waits on the
** word Late (0 for none): define it, the block to drain, or refuse a jump
** into a block
*/

int ObjCPoolWithin (const ObjCPool* In, const ObjCPool* Outer);
/* True if the code in In is in Outer too (Outer 0, or In or a block it is
** inside)
*/

void ObjCPoolFuncEnd (void);
/* The function is compiled: forget its blocks */



/* End of objcpool.h */

#endif
