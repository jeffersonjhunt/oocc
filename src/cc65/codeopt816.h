/*****************************************************************************/
/*                                                                           */
/*                               codeopt816.h                                */
/*                                                                           */
/*          oocc: the optimizer for the native 65816 back end (C3(c))        */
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

void FitBranches816 (CodeSeg* S);
/* Without -O: each branch out of a short branch's reach made long (BRA to
** JMP, a conditional branch to its long form), until none grows; nothing
** else changes
*/



/* End of codeopt816.h */

#endif
