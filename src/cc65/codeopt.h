/*****************************************************************************/
/*                                                                           */
/*                                 codeopt.h                                 */
/*                                                                           */
/*                           Optimizer subroutines                           */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 2001      Ullrich von Bassewitz                                       */
/*               Wacholderweg 14                                             */
/*               D-70597 Stuttgart                                           */
/* EMail:        uz@cc65.org                                                 */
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



#ifndef CODEOPT_H
#define CODEOPT_H



/* cc65 */
#include "codeseg.h"



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



void RunOpt (CodeSeg* S);
/* Run the optimizer */

/* oocc: the native 65816 optimizer (C3(c)), codeopt816.c */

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



/* End of codeopt.h */

#endif
