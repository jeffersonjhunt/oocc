/*****************************************************************************/
/*                                                                           */
/*                                selectors.c                                */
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



/* A module names a selector by importing "<prefix><mangled name>", and no
** module exports it. Once every module and library is read, SelCreate takes
** each still-unresolved import with the prefix, sorts them by their names
** (demangled), and defines the n-th (n from 1) as the absolute constant 8 * n.
** The selector table, in the config's segment, is indexed by a selector: an
** 8-byte entry per selector (entry 0 is all zero), each a 24-bit address of
** the selector's name, a zero byte and four zero bytes; the names follow, as
** strings, in the same order. In a name, "__" stands for '_' and "_C" for
** ':', so "initWithX:y:" is "__sel_initWithX_Cy_C" with the prefix __sel_.
*/



#include <stdlib.h>
#include <string.h>

/* common */
#include "addrsize.h"
#include "attrib.h"
#include "coll.h"
#include "fragdefs.h"
#include "xmalloc.h"

/* ld65 */
#include "error.h"
#include "exports.h"
#include "expr.h"
#include "fragment.h"
#include "segments.h"
#include "selectors.h"
#include "spool.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* A selector's table entry: its size is the step between selectors */
#define SEL_ENTRY_SIZE  8

/* The most selectors: the largest whose number fits 16 bits */
#define SEL_MAX         (0xFFFFUL / SEL_ENTRY_SIZE)

/* The feature's attributes, from the config */
static unsigned SelSegName = INVALID_STRING_ID;
static unsigned SelPrefix  = INVALID_STRING_ID;
static unsigned SelLabel   = INVALID_STRING_ID;
static unsigned SelCount   = INVALID_STRING_ID;

/* A selector found: its export and its name, demangled */
typedef struct SelEntry SelEntry;
struct SelEntry {
    Export*     E;
    char*       Name;
};



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



void SelSetSegName (unsigned SegName)
/* Set the segment the selector table goes in */
{
    SelSegName = SegName;
}



void SelSetPrefix (unsigned Prefix)
/* Set the prefix that marks a selector's symbol */
{
    SelPrefix = Prefix;
}



void SelSetLabel (unsigned Label)
/* Set the table's label */
{
    SelLabel = Label;
}



void SelSetCountSym (unsigned Count)
/* Set the name of the symbol that holds the number of selectors */
{
    SelCount = Count;
}



int SelIsDefined (void)
/* Return true if the config has a SELECTORS feature */
{
    return SelSegName != INVALID_STRING_ID;
}



static char* Demangle (const char* Mangled)
/* Return the selector's name a symbol's tail spells, or 0 if it spells none */
{
    char* Name = xmalloc (strlen (Mangled) + 1);
    char* D = Name;
    const char* S = Mangled;

    while (*S) {
        if (*S == '_') {
            if (S[1] == '_') {
                *D++ = '_';
            } else if (S[1] == 'C') {
                *D++ = ':';
            } else {
                xfree (Name);
                return 0;
            }
            S += 2;
        } else {
            *D++ = *S++;
        }
    }
    *D = '\0';
    if (*Name == '\0' || *Name == ':') {
        xfree (Name);
        return 0;
    }
    return Name;
}



static int CmpSelName (void* Data attribute ((unused)), const void* A, const void* B)
/* Order two selectors by their names */
{
    return strcmp (((const SelEntry*) A)->Name, ((const SelEntry*) B)->Name);
}



void SelCreate (void)
/* Define every selector the modules import, and write the selector table */
{
    Collection  Found = STATIC_COLLECTION_INITIALIZER;
    const char* Prefix;
    unsigned    PrefixLen;
    Segment*    Seg;
    Section*    Sec;
    unsigned    Count;
    unsigned    I;
    unsigned long NameOffs;

    if (!SelIsDefined ()) {
        return;
    }
    Prefix = GetString (SelPrefix);
    PrefixLen = strlen (Prefix);

    /* The selectors: every symbol with the prefix */
    CollectExports (Prefix, &Found);
    Count = CollCount (&Found);
    for (I = 0; I < Count; ++I) {
        Export* E = CollAt (&Found, I);
        const char* Sym = GetString (E->Name);
        SelEntry* S;
        char* Name;

        if (E->Expr != 0) {
            Error ("`%s' is a selector, which the linker defines: no module may define it", Sym);
        }
        Name = Demangle (Sym + PrefixLen);
        if (Name == 0) {
            Error ("`%s' doesn't name a selector (in its name, `_' must be followed by `_' or `C')", Sym);
        }
        S = xmalloc (sizeof (SelEntry));
        S->E = E;
        S->Name = Name;
        CollReplace (&Found, S, I);
    }
    if (Count > SEL_MAX) {
        Error ("%u selectors: at most %lu fit 16 bits", Count, SEL_MAX);
    }

    /* Nothing to make: no selectors, and nothing reads the table */
    if (Count == 0 && (SelLabel == INVALID_STRING_ID || !IsUnresolved (SelLabel)) &&
        (SelCount == INVALID_STRING_ID || !IsUnresolved (SelCount))) {
        DoneCollection (&Found);
        return;
    }

    /* Number them in the order of their names, the same at every link */
    CollSort (&Found, CmpSelName, 0);
    for (I = 0; I < Count; ++I) {
        const SelEntry* S = CollConstAt (&Found, I);
        CreateConstExport (S->E->Name, (long) (I + 1) * SEL_ENTRY_SIZE);
    }

    /* The table, then the names */
    Seg = GetSegment (SelSegName, ADDR_SIZE_ABS, 0);
    Sec = NewSection (Seg, 1, ADDR_SIZE_ABS);
    NameOffs = (unsigned long) (Count + 1) * SEL_ENTRY_SIZE;
    memset (NewFragment (FRAG_LITERAL, SEL_ENTRY_SIZE, Sec)->LitBuf, 0, SEL_ENTRY_SIZE);
    for (I = 0; I < Count; ++I) {
        const SelEntry* S = CollConstAt (&Found, I);
        Fragment* F = NewFragment (FRAG_EXPR, 3, Sec);
        F->Expr = SectionExpr (Sec, (long) NameOffs, 0);
        memset (NewFragment (FRAG_LITERAL, SEL_ENTRY_SIZE - 3, Sec)->LitBuf, 0, SEL_ENTRY_SIZE - 3);
        NameOffs += strlen (S->Name) + 1;
    }
    for (I = 0; I < Count; ++I) {
        SelEntry* S = CollAt (&Found, I);
        unsigned Len = strlen (S->Name) + 1;
        memcpy (NewFragment (FRAG_LITERAL, Len, Sec)->LitBuf, S->Name, Len);
        xfree (S->Name);
        xfree (S);
    }
    DoneCollection (&Found);

    if (SelLabel != INVALID_STRING_ID && IsUnresolved (SelLabel)) {
        CreateSectionExport (SelLabel, Sec, 0);
    }
    if (SelCount != INVALID_STRING_ID && IsUnresolved (SelCount)) {
        CreateConstExport (SelCount, (long) Count);
    }
}
