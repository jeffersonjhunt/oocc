/*****************************************************************************/
/*                                                                           */
/*                                 compile.c                                 */
/*                                                                           */
/*                       Top level compiler subroutine                       */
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



#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* common */
#include "addrsize.h"
#include "chartype.h"
#include "coll.h"
#include "print.h"
#include "debugflag.h"
#include "filestat.h"
#include "segnames.h"
#include "target.h"
#include "version.h"
#include "xmalloc.h"
#include "xsprintf.h"

/* cc65 */
#include "asmlabel.h"
#include "asmstmt.h"
#include "codegen.h"
#include "codeent.h"
#include "codeopt.h"
#include "codeseg.h"
#include "dataseg.h"
#include "compile.h"
#include "declare.h"
#include "error.h"
#include "expr.h"
#include "funcdesc.h"
#include "function.h"
#include "global.h"
#include "initdata.h"
#include "input.h"
#include "litpool.h"
#include "macrotab.h"
#include "output.h"
#include "objc.h"
#include "objcclass.h"
#include "pragma.h"
#include "preproc.h"
#include "segments.h"
#include "standard.h"
#include "staticassert.h"
#include "typecmp.h"
#include "symtab.h"



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



static void Parse (void)
/* Top level parser routine. */
{
    SymEntry* Sym;
    FuncDesc* FuncDef = 0;

    /* Initialization for deferred operations */
    InitDeferredOps ();

    /* Fill up the next token with a bogus semicolon and start the tokenizer */
    NextTok.Tok = TOK_SEMI;
    NextToken ();
    NextToken ();

    /* Parse until end of input */
    while (CurTok.Tok != TOK_CEOF) {

        DeclSpec        Spec;
        int             Comma;
        int             NeedClean = 0;

        /* Check for empty statements */
        if (CurTok.Tok == TOK_SEMI) {
            /* TODO: warn on this if we have a pedantic mode */
            NextToken ();
            continue;
        }

        /* Disallow ASM statements on global level */
        if (CurTok.Tok == TOK_ASM) {
            Error ("__asm__ is not allowed here");
            /* Parse and remove the statement for error recovery */
            AsmStatement ();
            ConsumeSemi ();
            RemoveGlobalCode ();
            continue;
        }

        /* Check for a _Static_assert */
        if (CurTok.Tok == TOK_STATIC_ASSERT) {
            ParseStaticAssert ();
            continue;
        }

        /* oocc#185: an Objective-C '@' construct; oocc#186: @interface,
        ** @implementation and @class are parsed, the rest refused for now
        */
        if (TokIsObjC (&CurTok)) {
            ObjCDeclaration ();
            continue;
        }

        /* Read the declaration specifier */
        ParseDeclSpec (&Spec, TS_DEFAULT_TYPE_INT | TS_FUNCTION_SPEC, SC_NONE);

        /* Don't accept illegal storage classes */
        if ((Spec.StorageClass & SC_STORAGEMASK) == SC_AUTO ||
            (Spec.StorageClass & SC_STORAGEMASK) == SC_REGISTER) {
            Error ("Illegal storage class");
            Spec.StorageClass &= ~SC_STORAGEMASK;
        }

        /* Check if this is only a type declaration */
        if (CurTok.Tok == TOK_SEMI) {
            CheckEmptyDecl (&Spec);
            NextToken ();
            continue;
        }

        /* If we haven't got a type specifier yet, something must be wrong */
        if ((Spec.Flags & DS_TYPE_MASK) == DS_NONE) {
            /* Avoid extra errors if it was a failed type specifier */
            if ((Spec.Flags & DS_EXTRA_TYPE) == 0) {
                Error ("Declaration specifier expected");
            }
            NeedClean = -1;
            goto EndOfDecl;
        }

        /* Read declarations for this type */
        Comma = 0;
        while (1) {

            Declarator Decl;

            Sym = 0;

            /* Read the next declaration */
            NeedClean = ParseDecl (&Spec, &Decl, DM_IDENT_OR_EMPTY);

            /* Bail out if there are errors */
            if (NeedClean <= 0) {
                break;
            }

            /* The symbol is now visible in the file scope */
            if ((Decl.StorageClass & SC_TYPEMASK) != SC_FUNC &&
                (Decl.StorageClass & SC_TYPEMASK) != SC_TYPEDEF) {
                /* Check if we must reserve storage for the variable. We do this,
                **
                **   - if it is not a typedef or function,
                **   - if we don't had a storage class given ("int i")
                **   - if the storage class is explicitly specified as static,
                **   - or if there is an initialization.
                **
                ** This means that "extern int i;" will not get storage allocated
                ** in this translation unit.
                */
                if ((Decl.StorageClass & SC_STORAGEMASK) == SC_NONE     ||
                    (Decl.StorageClass & SC_STORAGEMASK) == SC_STATIC   ||
                    ((Decl.StorageClass & SC_STORAGEMASK) == SC_EXTERN &&
                     CurTok.Tok == TOK_ASSIGN)) {
                    /* We will allocate storage in this translation unit */
                    Decl.StorageClass |= SC_TU_STORAGE;
                }
            }

            /* If this is a function declarator that is not followed by a comma
            ** or semicolon, it must be followed by a function body.
            */
            if ((Decl.StorageClass & SC_TYPEMASK) == SC_FUNC) {
                if (CurTok.Tok == TOK_LCURLY) {
                    /* A definition */
                    Decl.StorageClass |= SC_DEF;

                    /* Convert an empty parameter list into one accepting no
                    ** parameters (same as void) as required by the standard.
                    */
                    FuncDef = GetFuncDesc (Decl.Type);
                    if (FuncDef->Flags & FD_EMPTY) {
                        FuncDef->Flags = (FuncDef->Flags & ~FD_EMPTY) | FD_VOID_PARAM;
                    }
                } else {
                    /* Just a declaration */
                    FuncDef = GetFuncDesc (Decl.Type);
                    if ((FuncDef->Flags & (FD_EMPTY | FD_OLDSTYLE)) == FD_OLDSTYLE) {
                        /* A parameter list without types is only allowed in a
                        ** function definition.
                        */
                        Error ("Parameter names without types in function declaration");
                    }
                }
            }

            /* Add an entry to the symbol table */
            Sym = AddGlobalSym (Decl.Ident, Decl.Type, Decl.StorageClass);

            /* Add declaration attributes */
            SymUseAttr (Sym, &Decl);

            /* Reserve storage for the variable if we need to */
            if (Decl.StorageClass & SC_TU_STORAGE) {

                /* Get the size of the variable */
                unsigned Size = SizeOf (Decl.Type);

                /* Allow initialization */
                if (CurTok.Tok == TOK_ASSIGN) {

                    /* This is a definition with storage */
                    if (SymIsDef (Sym)) {
                        Error ("Global variable '%s' has already been defined",
                               Sym->Name);
                    }
                    Sym->Flags |= SC_DEF;

                    /* We cannot initialize types of unknown size, or
                    ** void types in ISO modes.
                    */
                    if (Size == 0) {
                        if (!IsEmptiableObjectType (Decl.Type)) {
                            if (!IsTypeArray (Decl.Type)) {
                                /* Size is unknown and not an array */
                                Error ("Cannot initialize variable '%s' of unknown size", Decl.Ident);
                            }
                        } else if (IS_Get (&Standard) != STD_CC65) {
                            /* We cannot declare variables of type void */
                            Error ("Illegal type '%s' for variable '%s'",
                                   GetFullTypeName (Decl.Type),
                                   Decl.Ident);
                        }
                    }

                    /* Switch to the data or rodata segment. For arrays, check
                     ** the element qualifiers, since not the array but its
                     ** elements are const.
                     */
                    if (IsQualConst (GetBaseElementType (Decl.Type))) {
                        g_userodata ();
                    } else {
                        g_usedata ();
                    }

                    /* Define a label */
                    g_defgloblabel (Sym->Name);

                    /* Skip the '=' */
                    NextToken ();

                    /* Parse the initialization */
                    ParseInit (Sym->Type);

                } else {

                    /* This is a declaration */
                    if (IsTypeVoid (Decl.Type)) {
                        /* We cannot declare variables of type void */
                        Error ("Illegal type for variable '%s'", Decl.Ident);
                        Sym->Flags |= SC_DEF;
                    } else if (Size == 0 && SymIsDef (Sym) && !IsEmptiableObjectType (Decl.Type)) {
                        /* Size is unknown. Is it an array? */
                        if (!IsTypeArray (Decl.Type)) {
                            Error ("Variable '%s' has unknown size", Decl.Ident);
                            Sym->Flags |= SC_DEF;
                        }
                    } else {
                        /* Check for enum forward declaration.
                        ** Warn about it when extensions are not allowed.
                        */
                        if (Size == 0 && IsTypeEnum (Decl.Type)) {
                            if (IS_Get (&Standard) != STD_CC65) {
                                Warning ("ISO C forbids forward references to 'enum' types");
                            }
                        }

                        /* A global (including static) uninitialized variable is
                        ** only a tentative definition. For example, this is valid:
                        ** int i;
                        ** int i;
                        ** static int j;
                        ** static int j = 42;
                        ** Code for them will be generated by FinishCompile().
                        ** For now, just save the BSS segment name
                        ** (can be set by #pragma bss-name).
                        */
                        const char* bssName = GetSegName (SEG_BSS);

                        if (Sym->V.BssName != 0) {
                            if (strcmp (Sym->V.BssName, bssName) != 0) {
                                Error ("Global variable '%s' already was defined in the '%s' segment",
                                       Sym->Name, Sym->V.BssName);
                            }
                        } else {
                            Sym->V.BssName = xstrdup (bssName);
                        }

                        /* This is to make the automatical zeropage setting of the symbol
                        ** work right.
                        */
                        g_usebss ();
                    }
                }

                /* Make the symbol zeropage according to the segment address size */
                if ((Sym->Flags & SC_TYPEMASK) == SC_NONE) {
                    if (SymIsGlobal (Sym) ||
                        (Sym->Flags & SC_STORAGEMASK) == SC_STATIC ||
                        (Sym->Flags & SC_STORAGEMASK) == SC_REGISTER) {
                        if (GetSegAddrSize (GetSegName (CS->CurDSeg)) == ADDR_SIZE_ZP) {
                            Sym->Flags |= SC_ZEROPAGE;
                        }
                    }
                }

            }

            /* Check for end of declaration list */
            if (CurTok.Tok != TOK_COMMA) {
                break;
            }
            Comma = 1;
            Spec.Flags |= DS_NO_EMPTY_DECL;
            NextToken ();
        }

        /* Finish the declaration */
        if (Sym && IsTypeFunc (Sym->Type) && CurTok.Tok == TOK_LCURLY) {
            /* A function definition is not terminated with a semicolon */
            if (IsTypeFunc (Spec.Type) && TypeCmp (Sym->Type, Spec.Type).C >= TC_EQUAL) {
                /* ISO C: The type category in a function definition cannot be
                ** inherited from a typedef.
                */
                Error ("Function cannot be defined with a typedef");
            } else if (Comma) {
                /* ISO C: A function definition cannot shall its return type
                ** specifier with other declarators.
                */
                Error ("';' expected after top level declarator");
            }

            /* Parse the function body anyways */
            NeedClean = 0;
            NewFunc (Sym, FuncDef);

            /* Make sure we aren't omitting any work */
            CheckDeferredOpAllDone ();
        } else if (NeedClean > 0) {
            /* Must be followed by a semicolon */
            if (CurTok.Tok != TOK_SEMI) {
                Error ("',' or ';' expected after top level declarator");
                NeedClean = -1;
            } else {
                NextToken ();
                NeedClean = 0;
            }
        }

EndOfDecl:
        /* Try some smart error recovery */
        if (NeedClean < 0) {
            SmartErrorSkip (1);
        }
    }

    /* Done with deferred operations */
    DoneDeferredOps ();
}



void Compile (const char* FileName)
/* Top level compile routine. Will setup things and call the parser. */
{
    char        DateStr[32];
    char        TimeStr[32];
    time_t      Time;
    struct tm*  TM;

    /* Since strftime is locale dependent, we need the abbreviated month names
    ** in English.
    */
    static const char MonthNames[12][4] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };

    /* Add macros that are always defined */
    DefineNumericMacro ("__OOCC__", (long) GetVersionAsNumber ());
    if (DataModelLarge) {
        /* oocc: the large data model (section 9.1) */
        DefineNumericMacro ("__OOCC_LARGE__", 1);
    }

    /* Language standard that is supported */
    DefineNumericMacro ("__OOCC_STD_C89__", STD_C89);
    DefineNumericMacro ("__OOCC_STD_C99__", STD_C99);
    DefineNumericMacro ("__OOCC_STD_CC65__", STD_CC65);
    DefineNumericMacro ("__OOCC_STD__", IS_Get (&Standard));

    /* oocc#185: Objective-C mode (a .m file, or --objc) */
    if (ObjC) {
        DefineNumericMacro ("__OBJC__", 1);
    }

    /* Optimization macros. Since no source code has been parsed for now, the
    ** IS_Get functions access the values in effect now, regardless of any
    ** changes using #pragma later.
    */
    if (IS_Get (&Optimize)) {
        DefineNumericMacro ("__OPT__", 1);
    }
    {
        long CodeSize = IS_Get (&CodeSizeFactor);
        if (CodeSize > 100) {
            DefineNumericMacro ("__OPT_i__", CodeSize);
        }
    }

    /* Placeholders for __FILE__, __LINE__ and __COUNTER__ macros */
    DefineTextMacro ("__FILE__", "");
    DefineTextMacro ("__LINE__", "");
    DefineTextMacro ("__COUNTER__", "");

    /* __TIME__ and __DATE__ macros */
    /* (oocc#106: SOURCE_DATE_EPOCH's, in UTC, when it is set) */
    if (SourceDateEpoch (&Time)) {
        TM = gmtime (&Time);
    } else {
        Time = time (0);
        TM   = localtime (&Time);
    }
    xsprintf (DateStr, sizeof (DateStr), "\"%s %2d %d\"",
              MonthNames[TM->tm_mon], TM->tm_mday, TM->tm_year + 1900);
    strftime (TimeStr, sizeof (TimeStr), "\"%H:%M:%S\"", TM);
    DefineTextMacro ("__DATE__", DateStr);
    DefineTextMacro ("__TIME__", TimeStr);

    /* Other standard macros */
    /* DefineNumericMacro ("__STDC__", 1);      <- not now */
    DefineNumericMacro ("__STDC_HOSTED__", 1);

    /* Stuff unsupported */
    if (IS_Get (&Standard) > STD_C99) {
        DefineNumericMacro ("__STDC_NO_ATOMICS__", 1);
        DefineNumericMacro ("__STDC_NO_COMPLEX__", 1);
        /* oocc (oocc#254): OODOS 2.17's programs have C11's threads (<threads.h>) */
        if (Target != TGT_OODOS) {
            DefineNumericMacro ("__STDC_NO_THREADS__", 1);
        }
        DefineNumericMacro ("__STDC_NO_VLA__", 1);
    }

    /* Create the base lexical level */
    EnterGlobalLevel ();

    /* Create the global code and data segments */
    CreateGlobalSegments ();

    /* There shouldn't be needs for local labels outside a function, but the
    ** current code generator still tries to get some at times even though the
    ** code were ill-formed. So just set it up with the global segment list.
    */
    UseLabelPoolFromSegments (GS);

    /* Initialize the literal pool */
    InitLiteralPool ();

    /* Generate the code generator preamble */
    g_preamble ();

    /* Init preprocessor */
    InitPreprocess ();

    /* Open the input file */
    OpenMainFile (FileName);

    /* Are we supposed to compile or just preprocess the input? */
    if (PreprocessOnly) {

        /* Open the file */
        OpenOutputFile ();

        /* Preprocess each line and write it to the output file */
        while (PreprocessNextLine ())
        { /* Nothing */ }

        /* Output macros if requested by the user */
        if (DumpPredefMacros) {
            OutputPredefMacros ();
        }
        if (DumpUserMacros) {
            OutputUserMacros ();
        }

        /* Close the output file */
        CloseOutputFile ();

    } else {

        /* Used for emitting externals */
        SymEntry* Entry;

        /* oocc#249: Objective-C's typedef instancetype */
        if (ObjC) {
            ObjCBegin ();
        }

        /* Ok, start the ball rolling... */
        Parse ();

        /* oocc#186: the records of the Objective-C classes the file implements */
        ObjCFinish ();

        /* Reset the BSS segment name to its default; so that the below strcmp()
        ** will work as expected, at the beginning of the list of variables
        */
        SetSegName (SEG_BSS, SEGNAME_BSS);

        /* Walk over all global symbols and generate code for uninitialized
        ** global variables.
        */
        for (Entry = GetGlobalSymTab ()->SymHead; Entry; Entry = Entry->NextSym) {
            /* Is it a global (with or without static) tentative declaration of
            ** an uninitialized variable?
            */
            if ((Entry->Flags & (SC_TU_STORAGE | SC_DEF)) == SC_TU_STORAGE) {
                /* Assembly definition of uninitialized global variable */
                SymEntry* TagSym = GetESUTagSym (Entry->Type);
                unsigned Size = SizeOf (Entry->Type);

                if (Size == 0 && IsTypeArray (Entry->Type)) {
                    if (GetElementCount (Entry->Type) == UNSPECIFIED) {
                        /* Assume array size of 1 */
                        SetElementCount (Entry->Type, 1);
                        Size = SizeOf (Entry->Type);
                        Warning ("Incomplete array '%s[]' assumed to have one element", Entry->Name);
                    }

                    TagSym = GetESUTagSym (GetElementType (Entry->Type));
                }

                /* For non-ESU types, Size != 0 */
                if (Size != 0 || (TagSym != 0 && SymIsDef (TagSym))) {
                    /* Set the segment name only when it changes */
                    if (strcmp (GetSegName (SEG_BSS), Entry->V.BssName) != 0) {
                        SetSegName (SEG_BSS, Entry->V.BssName);
                        g_segname (SEG_BSS);
                    }
                    g_usebss ();
                    g_defgloblabel (Entry->Name);
                    g_res (Size);

                    /* Mark as defined; so that it will be exported, not imported */
                    Entry->Flags |= SC_DEF;
                } else if (!IsTypeArray (Entry->Type)) {
                    /* Tentative declared variable is still of incomplete type */
                    Error ("Definition of '%s' never has its type '%s' completed",
                           Entry->Name,
                           GetFullTypeName (Entry->Type));
                }
            } else if (!SymIsDef (Entry) && (Entry->Flags & SC_TYPEMASK) == SC_FUNC) {
                /* Check for undefined functions */
                if ((Entry->Flags & SC_STORAGEMASK) == SC_STATIC && SymIsRef (Entry)) {
                    Warning ("Static function '%s' used but never defined",
                             Entry->Name);
                } else if ((Entry->Flags & SC_INLINE) != 0) {
                    Warning ("Inline function '%s' %s but never defined",
                             Entry->Name,
                             SymIsRef (Entry) ? "used" : "declared");
                }
            }
        }

    }

    /* Done with preprocessor */
    DonePreprocess ();

    if (Debug) {
        PrintMacroStats (stdout);
    }

    /* Print an error report */
    ErrorReport ();
}



/* oocc: the code split (plans/code-split.md). Natively, a file's code is
** split between functions across segments, so that it may span banks: a
** function lies in one bank, since the program counter wraps within its bank
** (spec/abi-65816.md section 2), but calls are JSL and return by RTL, and
** function pointers are 24 bits, so two functions need not share a bank.
*/
typedef struct CodeSplitSeg CodeSplitSeg;
struct CodeSplitSeg {
    char*           Name;       /* A segment's name */
    char*           Cur;        /* For a name functions were given: the segment they go in now */
    unsigned long   Used;       /* The bytes in it so far, at most */
};



static CodeSplitSeg* FindSplitSeg (Collection* Segs, const char* Name)
/* The entry of Segs for Name, made if there isn't one */
{
    CodeSplitSeg* S;
    unsigned I;
    for (I = 0; I < CollCount (Segs); ++I) {
        S = CollAtUnchecked (Segs, I);
        if (strcmp (S->Name, Name) == 0) {
            return S;
        }
    }
    S = xmalloc (sizeof (CodeSplitSeg));
    S->Name = xstrdup (Name);
    S->Cur  = 0;
    S->Used = 0;
    CollAppend (Segs, S);
    return S;
}



static char* NextCodeSegName (const char* Name)
/* The name of the segment after Name's: a name ending in digits counts on from
** them, CODE2 to CODE3; any other gets a 2, CODE to CODE2
*/
{
    size_t Len = strlen (Name);
    size_t P = Len;
    while (P > 0 && IsDigit (Name[P-1])) {
        --P;
    }
    char* Next = xmalloc (Len + 24);
    if (P < Len) {
        sprintf (Next, "%.*s%lu", (int) P, Name, strtoul (Name + P, 0, 10) + 1);
    } else {
        sprintf (Next, "%s2", Name);
    }
    return Next;
}



static void SplitCode (void)
/* Give each function the code segment it goes in. In the order the functions
** are written, each is counted by CS_SizeBound; when it would take the segment
** it was given past CodeBankLimit, it and the functions after it in that
** segment go in the next segment (NextCodeSegName), and so on. Each segment
** has its own count, so a segment named by #pragma code-name or --code-name
** is split as CODE is. A function larger than the limit is an error.
*/
{
    Collection Segs = AUTO_COLLECTION_INITIALIZER;
    SymEntry* Entry;
    unsigned I;

    for (Entry = GetGlobalSymTab ()->SymHead; Entry; Entry = Entry->NextSym) {
        CodeSeg* Code;
        CodeSplitSeg* Given;
        CodeSplitSeg* Into;
        unsigned long Size;

        if (!SymIsOutputFunc (Entry)) {
            continue;
        }
        Code = Entry->V.F.Seg->Code;
        Size = CS_SizeBound (Code);
        Print (stdout, 2, "Code of '%s': at most %lu bytes\n", Entry->Name, Size);
        if (Size > CodeBankLimit) {
            LIError (EC_PARSER,
                     CS_GetEntry (Code, 0)->LI,
                     "Function '%s' has up to %lu bytes of code, more than "
                     "the code bank limit, %u (--code-bank-limit)",
                     Entry->Name, Size, CodeBankLimit);
            continue;
        }

        /* The segment it was given, and the one functions given it go in now */
        Given = FindSplitSeg (&Segs, Code->SegName);
        if (Given->Cur == 0) {
            Given->Cur = xstrdup (Code->SegName);
        }
        Into = FindSplitSeg (&Segs, Given->Cur);
        while (Into->Used + Size > CodeBankLimit) {
            char* Next = NextCodeSegName (Into->Name);
            xfree (Given->Cur);
            Given->Cur = Next;
            Into = FindSplitSeg (&Segs, Next);
        }
        Into->Used += Size;
        if (strcmp (Code->SegName, Into->Name) != 0) {
            xfree (Code->SegName);
            Code->SegName = xstrdup (Into->Name);
        }
        Print (stdout, 2, "Code of '%s': in segment %s\n", Entry->Name, Into->Name);
    }

    for (I = 0; I < CollCount (&Segs); ++I) {
        CodeSplitSeg* S = CollAtUnchecked (&Segs, I);
        xfree (S->Name);
        xfree (S->Cur);
        xfree (S);
    }
    DoneCollection (&Segs);
}



static int InlineOn (const CodeSeg* S)
/* oocc#126: true if -O's inlining acts on S */
{
    return S->Optimize && StepOn ("Inline");
}



static void OptimizeFunc (SymEntry* Entry)
/* RunOpt for a function, its static callees in this file first, so that
** under -O the small ones are inlined into it before its own RunOpt
** (oocc#126); then whether it may be inlined itself. A callee already being
** optimized (recursion) is left a call.
*/
{
    CodeSeg* Code = Entry->V.F.Seg->Code;
    unsigned I;

    if (Entry->V.F.Inline != INL_NONE) {
        return;
    }
    Entry->V.F.Inline = INL_BUSY;
    if (InlineOn (Code)) {
        for (I = 0; I < CS_GetEntryCount (Code); ++I) {
            SymEntry* Callee = InlineCallee (CS_GetEntry (Code, I));
            if (Callee != 0) {
                OptimizeFunc (Callee);
            }
        }
    }

    /* Continue with previous label numbers */
    UseLabelPoolFromSegments (Entry->V.F.Seg);
    if (InlineOn (Code)) {
        InlineCalls (Code);
    }
    RunOpt (Code);
    Entry->V.F.Inline = (InlineOn (Code) && InlineMayBe (Entry))? INL_YES : INL_NO;
}



static int NamesSym (const char* Arg, const char* Name)
/* True if Arg names the assembler symbol Name, as a whole word */
{
    size_t Len = strlen (Name);
    const char* P = Arg;
    if (Arg == 0) {
        return 0;
    }
    while ((P = strstr (P, Name)) != 0) {
        if ((P == Arg || !(IsAlNum (P[-1]) || P[-1] == '_')) &&
            !(IsAlNum (P[Len]) || P[Len] == '_')) {
            return 1;
        }
        P += Len;
    }
    return 0;
}



static void DropInlined (void)
/* oocc#126: a function inlined at every call, whose name the front end saw
** used no other way (SC_ADDRUSE) and no code left names, with no data of its
** own, is not output
*/
{
    SymEntry* G;
    for (G = GetGlobalSymTab ()->SymHead; G; G = G->NextSym) {
        SegContext* Seg;
        SymEntry* F;
        int Named = 0;
        if (!SymIsOutputFunc (G) || G->V.F.Inline != INL_YES ||
            (G->Flags & SC_ADDRUSE) != 0) {
            continue;
        }
        Seg = G->V.F.Seg;
        if (CollCount (&Seg->Data->Lines) != 0 || CollCount (&Seg->ROData->Lines) != 0 ||
            CollCount (&Seg->BSS->Lines) != 0) {
            continue;
        }
        for (F = GetGlobalSymTab ()->SymHead; F && !Named; F = F->NextSym) {
            CodeSeg* Code;
            unsigned I;
            if (F == G || !SymIsOutputFunc (F)) {
                continue;
            }
            Code = F->V.F.Seg->Code;
            for (I = 0; I < CS_GetEntryCount (Code); ++I) {
                if (NamesSym (CS_GetEntry (Code, I)->Arg, G->AsmName)) {
                    Named = 1;
                    break;
                }
            }
        }
        if (!Named) {
            G->V.F.Dropped = 1;
        }
    }
}



void FinishCompile (void)
/* Emit literals, debug info, do cleanup and optimizations */
{
    SymEntry* Entry;

    /* Walk over all global symbols and do clean-up for functions */
    for (Entry = GetGlobalSymTab ()->SymHead; Entry; Entry = Entry->NextSym) {
        if (SymIsOutputFunc (Entry)) {
            /* Continue with previous label numbers */
            UseLabelPoolFromSegments (Entry->V.F.Seg);

            /* Function which is defined and referenced or extern */
            MoveLiteralPool (Entry->V.F.LitPool);
            CS_MergeLabels (Entry->V.F.Seg->Code);
        }
    }

    /* Then the optimizations, each function's static callees first
    ** (oocc#126)
    */
    for (Entry = GetGlobalSymTab ()->SymHead; Entry; Entry = Entry->NextSym) {
        if (SymIsOutputFunc (Entry)) {
            OptimizeFunc (Entry);
        }
    }
    DropInlined ();

    /* oocc: natively, split the code between functions (plans/code-split.md) */
    if (CodeBankLimit > 0) {
        SplitCode ();
    }

    /* Output the literal pool */
    OutputGlobalLiteralPool ();

    /* Emit debug infos if enabled */
    EmitDebugInfo ();

    /* Write imported/exported symbols */
    EmitExternals ();

    /* Leave the main lexical level */
    LeaveGlobalLevel ();
}
