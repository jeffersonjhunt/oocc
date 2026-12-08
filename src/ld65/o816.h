/*****************************************************************************/
/*                                                                           */
/*                                  o816.h                                   */
/*                                                                           */
/*          OODOS 2.x's .816 program format for the ld65 linker              */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* oocc: written for oocc, stage C6(a)                                       */
/* (plans/c6-oodos-programs.md). The format is the OODOS 2.x Programmer's   */
/* Guide's chapter 6.                                                        */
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



#ifndef O816_H
#define O816_H



/* ld65 */
#include "config.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* The .816 format's description, from the config's FORMATS section */
typedef struct O816Desc O816Desc;

/* The stack's bytes a program may ask for (chapter 6: at most 16384; oocc's
** least is a page, the owner's answer to plans/c6-oodos-programs.md question 4)
*/
#define O816_STACK_MIN  256
#define O816_STACK_MAX  16384



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



O816Desc* NewO816Desc (void);
/* Create a new .816 format descriptor */

void FreeO816Desc (O816Desc* D);
/* Free a .816 format descriptor */

void O816SetEntry (O816Desc* D, struct Import* Entry);
/* Set the symbol the program starts at */

void O816SetDataBank (O816Desc* D, unsigned MemName);
/* Set the memory area whose bank is the data bank at the start */

void O816SetStack (O816Desc* D, struct ExprNode* Stack);
/* Set the expression giving the stack's bytes */

void O816SetDirectPage (O816Desc* D, struct ExprNode* DP);
/* Set the expression giving the direct page's bytes */

void O816WriteTarget (O816Desc* D, File* F);
/* Write a .816 output file */



/* End of o816.h */

#endif
