/*****************************************************************************/
/*                                                                           */
/*                                 unroll.h                                  */
/*                                                                           */
/*        oocc: -O2's counted loops, unrolled by two (oocc#127)              */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



#ifndef UNROLL_H
#define UNROLL_H



/* cc65 */
#include "codeseg.h"
#include "loop.h"
#include "symentry.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* C labels, case and default labels defined so far: a loop whose body
** defines one isn't unrolled (goto.c, swstmt.c)
*/
extern unsigned UnrollLabels;           /* labels and gotos so far: a body with one isn't unrolled */

/* A loop the front end is parsing, while it may still be unrolled: stmt.c's
** for and while statements fill it in, in this order
*/
typedef struct UnrollLoop UnrollLoop;
struct UnrollLoop {
    int                 Try;            /* still a candidate */
    int                 Kind;           /* UNROLL_FOR or UNROLL_WHILE */
    CodeSeg*            Code;           /* the function's code */
    unsigned long       Tok;            /* CurTokNum where the test (or step) began */
    SymEntry*           V;              /* the counter */
    SymEntry*           E;              /* the bound, a variable; or 0 */
    IValT               EVal;           /* the bound, a constant (oocc#123: 64 bits) */
    int                 Up;             /* the for statement's step: 1 ++, 0 --, -1 either */
    unsigned            Labels;         /* UnrollLabels at the body's start */
    int                 Watch;          /* the body's watch on V and E, or -1 */
    int                 Halve;          /* while: the body never names V */
    LoopDesc*           Loop;           /* the loop's descriptor (its break and continue) */
    unsigned            JumpPos;        /* while: the "jmp" to the test */
    unsigned            TestPos;        /* for: the test's first entry */
    unsigned            BodyPos;        /* the body's first entry */
    struct CodeEntry*   Jump;           /* while: the "jmp" to the test */
    struct CodeEntry*   TestFirst;      /* the test's first entry (while: once moved below the body) */
    struct CodeEntry*   BodyFirst;      /* the body's first entry */
    struct CodeEntry*   StepFirst;      /* for: the step's first entry */
    struct CodeEntry*   StepLast;       /* for: the step's last, the "jmp" to the test */
};

#define UNROLL_FOR      0               /* for (...; V < E; ++V) and the forms unroll.c names */
#define UNROLL_WHILE    1               /* while (V--) */



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



void UnrollAddrTaken (SymEntry* Sym);
/* Sym's address is made: a loop counting with it (or to it) isn't unrolled.
** Sym may be 0.
*/

void UnrollNamed (SymEntry* Sym);
/* An expression names Sym */

void UnrollWrite (int Offs, unsigned Size);
/* The code generator stores Size bytes to the local at cc65's offset Offs */

void UnrollBegin (UnrollLoop* U, int Kind, unsigned JumpPos);
/* A for or while statement begins (JumpPos: while's "jmp" to its test, the
** code's entry count before it is made)
*/

void UnrollTestBegin (UnrollLoop* U);
/* The test (for: its second clause; while: its parenthesis) begins */

void UnrollTestEnd (UnrollLoop* U);
/* The test is parsed: for, up to the ';' (CurTok); while, the ')' too */

void UnrollStepBegin (UnrollLoop* U);
/* for: the third clause begins */

void UnrollStepEnd (UnrollLoop* U);
/* for: the third clause is parsed, up to the ')' (CurTok) */

void UnrollBodyBegin (UnrollLoop* U, LoopDesc* Loop);
/* The body begins (its code from here) */

void UnrollBodyEnd (UnrollLoop* U, unsigned StepPos, unsigned StepEnd);
/* The body is parsed, its code not yet moved (for: the step's code is from
** StepPos up to StepEnd; while: the test's). Always called once the body
** began.
*/

void UnrollFor (UnrollLoop* U, unsigned BodyLabel);
/* A for statement's code, the step moved below the body: unrolled by two if
** the loop qualifies (before the break label is defined)
*/

void UnrollWhile (UnrollLoop* U, unsigned LoopLabel, unsigned CondLabel, unsigned BreakLabel);
/* A while statement's code, the test moved below the body: unrolled by two if
** the loop qualifies (before the break label is defined)
*/

void UnrollFuncEnd (void);
/* The function's code is complete: each loop unrolled keeps one test a pair
** of bodies, or a test each if its counter's or bound's address is made
*/



/* End of unroll.h */

#endif
