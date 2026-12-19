/*****************************************************************************/
/*                                                                           */
/*                                selectors.h                                */
/*                                                                           */
/* Objective-C selectors, made unique by the linker                          */
/*                                                                           */
/* oocc: written for oocc, 2.0's groundwork (oocc#117,                       */
/* doc/design/objc-message-send.md, section 2).                              */
/*                                                                           */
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



#ifndef SELECTORS_H
#define SELECTORS_H



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



void SelSetSegName (unsigned SegName);
/* Set the segment the selector table goes in */

void SelSetPrefix (unsigned Prefix);
/* Set the prefix that marks a selector's symbol */

void SelSetLabel (unsigned Label);
/* Set the table's label */

void SelSetCountSym (unsigned Count);
/* Set the name of the symbol that holds the number of selectors */

int SelIsDefined (void);
/* Return true if the config has a SELECTORS feature */

void SelCreate (void);
/* Define every selector the modules import, and write the selector table */



/* End of selectors.h */

#endif
