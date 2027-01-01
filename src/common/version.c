/*****************************************************************************/
/*                                                                           */
/*                                 version.c                                 */
/*                                                                           */
/*             Version information for the cc65 compiler package             */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 1998-2009, Ullrich von Bassewitz                                      */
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



/* common */
#include "xsprintf.h"
#include "searchpath.h"
#include "version.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* oocc: its own semantic version (plans/clean-fork.md, the owner's answer 4): 1.17.0 since its release (1.0.0 was the
** first, plans/release-1.0.md), and until the next release commit sets the next.
** cc65's 2.x numbering, and its __CC65__ macro, are upstream's and no longer used.
**
** As a number (cc65's __OOCC__ and ca65's .version), from 1.16.0 it is a byte each (the owner, 2026-12-30, oocc#291):
**
**     VER_MAJOR * 0x10000 + VER_MINOR * 0x100 + VER_PATCH
**
** so 1.16.0 is 0x011000, 1.17.0 is 0x011100 and 2.0.0 is 0x020000: a long on the target. From 0.9.0 to 1.15.x it
** was four bits each for the major and minor, VER_MAJOR * 0x1000 + VER_MINOR * 0x100 + VER_PATCH, so that it fitted
** the target's 16-bit int (the owner, 2026-12-08): 0.9.0 is 0x0900, 0.9.1 is 0x0901, 1.0.0 is 0x1000, 1.5.0 is 0x1500,
** 1.6.0 is 0x1600, 1.7.0 is 0x1700, 1.9.0 is 0x1900, 1.10.0 is 0x1A00, 1.11.0 is 0x1B00, 1.12.0 is 0x1C00, 1.13.0 is
** 0x1D00, 1.14.0 is 0x1E00 and 1.15.0 is 0x1F00. A minor of 16 had no room there (1.16.0 would have been 2.0.0's
** 0x2000), so the released versions keep their numbers and every later one is larger than all of them: a later
** version is always the larger number while each part stays below 256.
*/
#define VER_MAJOR       1U
#define VER_MINOR       17U
#define VER_PATCH       0U



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



const char* GetVersionAsString (void)
/* Returns the version number as a string in a static buffer */
{
    /* oocc: "1.17.0 - Git <sha>". A tool's banner is "<tool> (oocc) " and this (the owner's answer 4). */
    static char Buf[64];
#if defined(BUILD_ID)
    xsnprintf (Buf, sizeof (Buf), "%u.%u.%u - %s", VER_MAJOR, VER_MINOR, VER_PATCH, BUILD_ID);
#else
    xsnprintf (Buf, sizeof (Buf), "%u.%u.%u", VER_MAJOR, VER_MINOR, VER_PATCH);
#endif
    return Buf;
}



unsigned long GetVersionAsNumber (void)
/* Returns the version number as a combined unsigned long for use in a #define (oocc: a long since 1.16.0) */
{
#if VER_MAJOR >= 0x100 || VER_MINOR >= 0x100 || VER_PATCH >= 0x100
#error "VER_MAJOR, VER_MINOR and VER_PATCH must each be smaller than 0x100"
#endif
    return ((VER_MAJOR * 0x10000UL) + (VER_MINOR * 0x100UL) + VER_PATCH);
}
