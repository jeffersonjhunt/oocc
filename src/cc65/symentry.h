/*****************************************************************************/
/*                                                                           */
/*                                symentry.h                                 */
/*                                                                           */
/*               Symbol table entries for the cc65 C compiler                */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 2000-2013, Ullrich von Bassewitz                                      */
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



#ifndef SYMENTRY_H
#define SYMENTRY_H



#include <stdio.h>
#include <stdint.h>

/* common */
#include "coll.h"

/* cc65 */
#include "datatype.h"
#include "declattr.h"



/*****************************************************************************/
/*                                  Forwards                                 */
/*****************************************************************************/



struct SegContext;
struct LiteralPool;
struct CodeEntry;



/*****************************************************************************/
/*                              struct SymEntry                              */
/*****************************************************************************/



/* Symbol types and flags. oocc: they are 32 bits, more than an unsigned holds
** natively (16): every variable, parameter and field that carries them is a
** SymFlags, and each constant a uint32_t, so that ~ of one keeps the high
** bits (oocc#2)
*/
typedef uint32_t SymFlags;

#define SC_NONE         UINT32_C(0x0000)         /* Nothing */

/* Types of symbols */
#define SC_STRUCT       UINT32_C(0x0001)         /* Struct tag */
#define SC_UNION        UINT32_C(0x0002)         /* Union tag */
#define SC_ENUM         UINT32_C(0x0003)         /* Enum tag */
#define SC_LABEL        UINT32_C(0x0004)         /* A goto code label */
#define SC_BITFIELD     UINT32_C(0x0005)         /* A bit-field inside a struct or union */
#define SC_TYPEDEF      UINT32_C(0x0006)         /* A typedef */
#define SC_ENUMERATOR   UINT32_C(0x0007)         /* An enumerator */

/* Note: These symbol types might be checked as bit-flags occasionally.
**       So don't share their unique bits with other symbol types.
*/
#define SC_FUNC         UINT32_C(0x0008)         /* A function */
#define SC_ARRAY        UINT32_C(0x0010)         /* UNUSED: An array */
#define SC_TYPEMASK     UINT32_C(0x001F)         /* Mask for symbol types all above */

/* Additional property of the symbols */
#define SC_CONST        UINT32_C(0x0020)         /* A numeric constant with a type */
#define SC_STRUCTFIELD  UINT32_C(0x0040)         /* A struct or union field */
#define SC_PARAM        UINT32_C(0x0080)         /* A function parameter */
#define SC_DEFTYPE      UINT32_C(0x0100)         /* An old-style parameter with default type (=int) */

/* Address property of the symbol */
#define SC_ZEROPAGE     UINT32_C(0x0200)         /* Symbol marked as on zeropage */

/* Additional attributes of the symbol */
#define SC_HAVEALIGN    UINT32_C(0x0400)         /* UNUSED: Symbol has special alignment */
#define SC_HAVEATTR     UINT32_C(0x0800)         /* Symbol has attributes */

/* Special property of declaration */
#define SC_TU_STORAGE   UINT32_C(0x1000)         /* Symbol has allocated storage in the TU */
#define SC_ASSIGN_INIT  UINT32_C(0x2000)         /* Symbol is to be initialized with assignment code */

#define SC_ALIAS        UINT32_C(0x4000)         /* Symbol is an alias */
#define SC_FICTITIOUS   UINT32_C(0x8000)         /* Symbol is fictitious (for error recovery) */
#define SC_HAVEFAM      UINT32_C(0x010000)       /* Struct/union has a Flexible Array Member */
#define SC_HAVECONST    UINT32_C(0x020000)       /* Struct/union has a const member */

/* Status of the symbol */
#define SC_DEF          UINT32_C(0x040000)       /* Symbol is defined */
#define SC_REF          UINT32_C(0x080000)       /* Symbol is referenced */
#define SC_GOTO         UINT32_C(0x100000)       /* Symbol is destination of a goto */
#define SC_GOTO_IND     UINT32_C(0x200000)       /* Symbol is destination of an indirect goto */
#define SC_LOCALSCOPE   UINT32_C(0x400000)       /* Symbol is invisible in file scope */
#define SC_NOINLINEDEF  UINT32_C(0x800000)       /* Symbol may never have an inline definition */

/* To figure out the linkage of an object or function symbol Sym:
** - external linkage:
**    SymIsGlobal (Sym) && (Sym->Flags & SC_STORAGEMASK) != SC_STATIC
** - internal linkage:
**    SymIsGlobal (Sym) && (Sym->Flags & SC_STORAGEMASK) == SC_STATIC
** - no linkage:
**    !SymIsGlobal (Sym)
**
** To figure out the storage class of a symbol by its SC_ flags:
**
** - no explicit storage class specifiers (in file scope):
**    (flags & SC_STORAGEMASK) == SC_NONE
** - no explicit storage class specifiers (in block scope):
**    (flags & SC_STORAGEMASK) == SC_AUTO
** - extern:
**    (flags & SC_STORAGEMASK) == SC_EXTERN
** - static:
**    (flags & SC_STORAGEMASK) == SC_STATIC
** - auto:
**    (flags & SC_STORAGEMASK) == SC_AUTO
** - register:
**    (flags & SC_STORAGEMASK) == SC_REGISTER
** - typedef (per ISO C):
**    (flags & SC_TYPEMASK) == SC_TYPEDEF
**
** Note: SC_TYPEDEF can be also used as a flag.
*/
#define SC_AUTO         UINT32_C(0x01000000)     /* Auto storage class */
#define SC_REGISTER     UINT32_C(0x02000000)     /* Register storage class */
#define SC_STATIC       UINT32_C(0x03000000)     /* Static storage class */
#define SC_EXTERN       UINT32_C(0x04000000)     /* Extern storage class */
#define SC_THREAD       UINT32_C(0x08000000)     /* UNSUPPORTED: Thread-local storage class */
#define SC_STORAGEMASK  UINT32_C(0x0F000000)     /* Storage type mask */

/* Function specifiers */
#define SC_INLINE       UINT32_C(0x10000000)     /* Inline function */
#define SC_NORETURN     UINT32_C(0x20000000)     /* Noreturn function */

/* oocc: an object declared register, which natively is an auto: C forbids
** taking its address (plans/clean-fork.md, unit 3)
*/
#define SC_REGDECL      UINT32_C(0x40000000)     /* Declared register */

/* oocc 1.10: a function whose name is used other than as a direct call's
** callee (its address taken, in an initializer, in an asm statement), so -O's
** inlining (oocc#126) keeps its out-of-line copy
*/
#define SC_ADDRUSE      UINT32_C(0x80000000)     /* Used other than called */



/* Label definition or reference */
typedef struct DefOrRef DefOrRef;
struct DefOrRef {
    unsigned            Line;
    size_t              LocalsBlockId;
    SymFlags            Flags;
    int                 StackPtr;
    unsigned            Depth;
    unsigned            LateSP_Label;
    unsigned long       Block;          /* oocc 1.5: its block's SymTab->Serial */
    struct ObjCPool*    Pool;           /* oocc#248: the @autoreleasepool block it is in, 0 for none */
    unsigned            PoolLate;       /* oocc#248: a goto forward's word its label defines, 0 for none */
};

/* Symbol table entry */
typedef struct SymEntry SymEntry;
struct SymEntry {
    SymEntry*                   NextHash; /* Next entry in hash list */
    SymEntry*                   PrevSym;  /* Previous symbol in dl list */
    SymEntry*                   NextSym;  /* Next symbol double linked list */
    struct SymTable*            Owner;    /* Symbol table the symbol is in */
    SymFlags                    Flags;    /* Symbol flags */
    Type*                       Type;     /* Symbol type */
    Collection*                 Attr;     /* Attribute list if any */
    char*                       AsmName;  /* Assembler name if any */
    unsigned                    Reads;    /* oocc: times read, natively (plans/unused-warn.md) */

    /* Data that differs for the different symbol types */
    union {

        /* Offset for locals */
        int                     Offs;

        /* Segment name for tentantive global definitions */
        const char*             BssName;

        /* Value for integer constants (including enumerators) */
        long                    ConstVal;

        /* Data for functions */
        struct {
            struct SegContext*  Seg;      /* SegContext for this function */
            struct LiteralPool* LitPool;  /* Literal pool for this function */
            unsigned char       Inline;   /* oocc#126: INL_*, codeopt.h */
            unsigned char       Dropped;  /* oocc#126: inlined everywhere, not output */
        } F;

        /* Label name for static symbols */
        struct {
            unsigned            Label;
            Collection          *DefsOrRefs;
        } L;

        /* Value of SP adjustment needed after forward 'goto' */
        unsigned short          SPAdjustment;

        /* Data for anonymous struct or union members */
        struct {
            int                 Offs;     /* Byte offset into struct */
            unsigned            ANumber;  /* Numeric ID */
            SymEntry*           Field;    /* The real field aliased */
        } A;

        /* Data for structs/unions tags */
        struct {
            struct SymTable*    SymTab;   /* Member symbol table */
            unsigned            Size;     /* Size of the union/struct */
            unsigned            ACount;   /* Count of anonymous fields */
        } S;

        /* Data for enums tags */
        struct {
            struct SymTable*    SymTab;   /* Member symbol table */
            const Type*         Type;     /* Underlying type */
        } E;

    } V;
    char                        Name[1]; /* Name, dynamically allocated */
};



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



SymEntry* NewSymEntry (const char* Name, SymFlags Flags);
/* Create a new symbol table with the given name */

void FreeSymEntry (SymEntry* E);
/* Free a symbol entry */

void DumpSymEntry (FILE* F, const SymEntry* E);
/* Dump the given symbol table entry to the file in readable form */

int SymIsOutputFunc (const SymEntry* Sym);
/* Return true if this is a function that must be output */

static inline int SymIsArray (const SymEntry* Sym)
/* Return true if the given entry is an array entry */
{
    return ((Sym->Flags & SC_TYPEMASK) == SC_ARRAY);
}

static inline int SymIsBitField (const SymEntry* Sym)
/* Return true if the given entry is a bit-field entry */
{
    return ((Sym->Flags & SC_TYPEMASK) == SC_BITFIELD);
}

static inline int SymIsLabel (const SymEntry* Sym)
/* Return true if the given entry is a label entry */
{
    return ((Sym)->Flags & SC_TYPEMASK) == SC_LABEL;
}

static inline int SymIsTypeDef (const SymEntry* Sym)
/* Return true if the given entry is a typedef entry */
{
    return ((Sym->Flags & SC_TYPEMASK) == SC_TYPEDEF);
}

static inline int SymIsDef (const SymEntry* Sym)
/* Return true if the given entry is defined */
{
    return ((Sym->Flags & SC_DEF) == SC_DEF);
}

static inline int SymIsRef (const SymEntry* Sym)
/* Return true if the given entry is referenced */
{
    return ((Sym->Flags & SC_REF) == SC_REF);
}

static inline int SymIsRegVar (const SymEntry* Sym)
/* Return true if the given entry is a register variable */
{
    return ((Sym->Flags & (SC_STORAGEMASK | SC_TYPEMASK)) == (SC_REGISTER | SC_NONE));
}

static inline int SymIsRegDecl (const SymEntry* Sym)
/* oocc: return true if the given entry was declared register: a register
** parameter before its function's body, or an auto that was one
*/
{
    return (Sym->Flags & SC_REGDECL) != 0 || SymIsRegVar (Sym);
}

static inline int SymHasFlexibleArrayMember (const SymEntry* Sym)
/* Return true if the given entry has a flexible array member */
{
    return ((Sym->Flags & SC_HAVEFAM) == SC_HAVEFAM);
}

static inline int SymHasConstMember (const SymEntry* Sym)
/* Return true if the given entry has a const member */
{
    return ((Sym->Flags & SC_HAVECONST) == SC_HAVECONST);
}

static inline const char* SymGetAsmName (const SymEntry* Sym)
/* Return the assembler label name for the symbol (beware: may be NULL!) */
{
    return Sym->AsmName;
}

const DeclAttr* SymGetAttr (const SymEntry* Sym, DeclAttrType AttrType);
/* Return an attribute for this symbol or NULL if the attribute does not exist */

static inline int SymHasAttr (const SymEntry* Sym, DeclAttrType A)
/* Return true if the symbol has the given attribute */
{
    return (SymGetAttr (Sym, A) != 0);
}

void SymUseAttr (SymEntry* Sym, struct Declarator* D);
/* Use the attributes from the declarator for this symbol */

void SymSetAsmName (SymEntry* Sym);
/* Set the assembler name for an external symbol from the name of the symbol.
** The symbol must have no assembler name set yet.
*/

void SymCvtRegVarToAuto (SymEntry* Sym);
/* Convert a register variable to an auto variable */

void SymChangeType (SymEntry* Sym, const Type* T);
/* Change the type of the given symbol */

void SymChangeAsmName (SymEntry* Sym, const char* NewAsmName);
/* Change the assembler name of the symbol */

int SymHasAnonName (const SymEntry* Sym);
/* Return true if the symbol entry has an anonymous name */



/* End of symentry.h */

#endif
