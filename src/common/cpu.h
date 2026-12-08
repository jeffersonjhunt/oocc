/*****************************************************************************/
/*                                                                           */
/*                                   cpu.h                                   */
/*                                                                           */
/*                            CPU specifications                             */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 2003-2011, Ullrich von Bassewitz                                      */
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



#ifndef CPU_H
#define CPU_H



/* common */
#include "capability.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* CPUs: oocc keeps the OO family's, the 6502, 65C02, W65C02 and 65816 */
typedef enum {
    CPU_UNKNOWN = -1,           /* Not specified or invalid target */
    CPU_NONE = 0,               /* No CPU - for assembler */
    CPU_6502,
    CPU_65C02,                  /* CMOS with Rockwell extensions */
    CPU_65816,
    CPU_W65C02,                 /* CMOS with WDC extensions */
    CPU_COUNT                   /* Number of different CPUs */
} cpu_t;

/* CPU instruction sets. The bits are cc65's, so `.cpu`, the CPU_ISET_*
** symbols and the compiler's __CPU__ keep their values: the CPUs oocc
** removed left gaps. 65SC02 is the original CMOS set, which the 65C02,
** W65C02 and 65816 include; it is no longer a CPU of its own.
*/
enum {
    CPU_ISET_NONE       = 1 << 0,
    CPU_ISET_6502       = 1 << 1,
    CPU_ISET_65SC02     = 1 << 4,
    CPU_ISET_65C02      = 1 << 5,
    CPU_ISET_65816      = 1 << 6,
    CPU_ISET_W65C02     = 1 << 12
};

/* CPU used */
extern cpu_t CPU;

/* Table with CPU names */
extern const char* CPUNames[CPU_COUNT];

/* Table with CPU the instruction sets */
extern const unsigned CPUIsets[CPU_COUNT];



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



int ValidAddrSizeForCPU (unsigned char AddrSize);
/* Check if the given address size is valid for the current CPU */

cpu_t FindCPU (const char* Name);
/* Find a CPU by name and return the target id. CPU_UNKNOWN is returned if
** the given name is no valid target.
*/

int CPUHasCap (capability_t Cap);
/* Check if the current CPU has the given capability */



/* End of cpu.h */

#endif
