/*****************************************************************************/
/*                                                                           */
/*                                codeinfo.c                                 */
/*                                                                           */
/*                  Additional information about 6502 code                   */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 2001-2015, Ullrich von Bassewitz                                      */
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



#include <stdlib.h>
#include <string.h>

/* cc65 */
#include "codeent.h"
#include "datatype.h"
#include "symtab.h"
#include "codeinfo.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* oocc: what the native back end needs of cc65's information about 6502 code:
** whether an argument names a zero page location, which decides an
** instruction's addressing mode and so its size (codeseg.c's parser). cc65's
** register use of its 6502 runtime functions and of the zero page locations,
** and its register tracking (reginfo.c), were the 6502 optimizer's and went
** with it (plans/clean-fork.md, unit 3).
*/

/* Zero page register info */
typedef struct ZPInfo ZPInfo;
struct ZPInfo {
    unsigned char  Len;         /* Length of the following string */
    char           Name[64];    /* Name of zero page symbol */
    unsigned char  Size;        /* Maximum buffer size of this register */
};

/* Table with names of zero page locations used by the compiler */
/* CAUTION: table must be sorted for bsearch */
static const ZPInfo ZPInfoTable[] = {
/* BEGIN SORTED.SH */
    {   0, "c_sp",      2   },
    {   0, "c_sp+1",    1   },
    {   0, "ptr1",      2   },
    {   0, "ptr1+1",    1   },
    {   0, "ptr2",      2   },
    {   0, "ptr2+1",    1   },
    {   4, "ptr3",      2   },
    {   4, "ptr4",      2   },
    {   7, "regbank",   6   },
    {   0, "regsave",   4   },
    {   0, "regsave+1", 3   },
    {   0, "sreg",      2   },
    {   0, "sreg+1",    1   },
    {   0, "tmp1",      1   },
    {   0, "tmp2",      1   },
    {   0, "tmp3",      1   },
    {   0, "tmp4",      1   },
/* END SORTED.SH */
};
#define ZPInfoCount     (sizeof(ZPInfoTable) / sizeof(ZPInfoTable[0]))



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



static int CompareZPInfo (const void* Name, const void* Info)
/* Compare function for bsearch */
{
    /* Cast the pointers to the correct data type */
    const char* N   = (const char*) Name;
    const ZPInfo* E = (const ZPInfo*) Info;

    /* Do the compare. Be careful because of the length (Info may contain
    ** more than just the zeropage name).
    */
    if (E->Len == 0) {
        /* Do a full compare */
        return strcmp (N, E->Name);
    } else {
        /* Only compare the first part */
        int Res = strncmp (N, E->Name, E->Len);
        if (Res == 0 && (N[E->Len] != '\0' && N[E->Len] != '+')) {
            /* Name is actually longer than Info->Name */
            Res = -1;
        }
        return Res;
    }
}



static const ZPInfo* GetZPInfo (const char* Name)
/* If the given name is a zero page symbol, return a pointer to the info
** struct for this symbol, otherwise return NULL.
*/
{
    /* Search for the zp location in the list */
    return bsearch (Name, ZPInfoTable, ZPInfoCount,
                    sizeof(ZPInfo), CompareZPInfo);
}



static int IsAddrOnZP (long Address)
/* Return true if the Address is within the ZP range.
** FIXME: ZP range may vary depending on the CPU settings.
*/
{
    /* ZP in range [0x00, 0xFF] */
    return Address >= 0 && Address < 0x100;
}



int IsZPArg (const char* Name)
/* Exam if the main part of the arg string indicates a ZP loc */
{
    unsigned short  ArgInfo = 0;
    long            Offset = 0;
    StrBuf          NameBuf = AUTO_STRBUF_INITIALIZER;
    SymEntry*       E = 0;
    const ZPInfo*   Info = 0;

    if (!ParseOpcArgStr (Name, &ArgInfo, &NameBuf, &Offset)) {
        /* Parsing failed */
        SB_Done (&NameBuf);
        return 0;
    }

    if ((ArgInfo & AIF_HAS_NAME) == 0) {
        /* Numeric locs have no names */
        SB_Done (&NameBuf);

        /* We can check it against the ZP boundary if it is known */
        return IsAddrOnZP (Offset);
    }

    if ((ArgInfo & AIF_BUILTIN) != 0) {
        /* Search for the name in the list of builtin ZPs */
        Info = GetZPInfo (SB_GetConstBuf (&NameBuf));

        SB_Done (&NameBuf);

        /* Do we know the ZP? */
        if (Info != 0) {
            /* Use the information we have */
            return Offset >= 0 && Offset < (int)Info->Size;
        }

        /* Assume it be non-ZP */
        return 0;
    }

    if ((ArgInfo & AIF_EXTERNAL) == 0) {
        /* We don't support local variables on ZP */
        SB_Done (&NameBuf);
        return 0;
    }

    /* Search for the symbol in the global symbol table skipping the underline
    ** in its name.
    */
    E = FindGlobalSym (SB_GetConstBuf (&NameBuf) + 1);

    SB_Done (&NameBuf);

    /* We are checking the offset against the symbol size rather than the actual
    ** zeropage boundary, since we can't magically ensure that until linking and
    ** can only trust the user in writing the correct code for now.
    */
    if (E != 0 && (E->Flags & SC_ZEROPAGE) != 0) {
        return Offset >= 0 && (unsigned)Offset < CheckedSizeOf (E->Type);
    }

    /* Not found on ZP */
    return 0;
}
