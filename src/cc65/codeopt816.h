/*****************************************************************************/
/*                                                                           */
/*                               codeopt816.h                                */
/*                                                                           */
/*          oocc: the optimizer for the native 65816 back end (C3(c))        */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



#ifndef CODEOPT816_H
#define CODEOPT816_H



/* cc65 */
#include "codeseg.h"



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



void RunOpt816 (CodeSeg* S);
/* Run the native 65816 optimizer over S, until nothing changes */

int StepOn816 (const char* Name);
/* A native step is on unless OOCC_OPT816_OFF names it (a list, any
** separator): the -O steps, and codegen's own that the r0 pointer stage
** added (plans/r0-pointer.md), so that main's output can be had for
** comparison
*/

extern int N816HighRegs;
/* True once the file's preamble has named r4-r7 (codegen816.c), so that
** PromoteSlots may use them
*/

void FitBranches816 (CodeSeg* S);
/* Without -O: each branch out of a short branch's reach made long (BRA to
** JMP, a conditional branch to its long form), until none grows; nothing
** else changes
*/



/* End of codeopt816.h */

#endif
