/*****************************************************************************/
/*                                                                           */
/*                                  main.c                                   */
/*                                                                           */
/*                             cc65 main program                             */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 2000-2015, Ullrich von Bassewitz                                      */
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
#include <string.h>
#include <stdlib.h>

/* common */
#include "abend.h"
#include "chartype.h"
#include "cmdline.h"
#include "cpu.h"
#include "debugflag.h"
#include "fname.h"
#include "mmodel.h"
#include "print.h"
#include "segnames.h"
#include "strbuf.h"
#include "target.h"
#include "tgttrans.h"
#include "version.h"
#include "xmalloc.h"

/* cc65 */
#include "asmcode.h"
#include "compile.h"
#include "codeopt.h"
#include "error.h"
#include "global.h"
#include "incpath.h"
#include "input.h"
#include "macrotab.h"
#include "output.h"
#include "scanner.h"
#include "segments.h"
#include "standard.h"



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



static void Usage (void)
/* Print usage information to stderr */
{
    printf ("Usage: %s [options] file\n"
            "Short options:\n"
            "  -Cl\t\t\t\tMake local variables static\n"
            "  -Dsym[=defn]\t\t\tDefine a symbol\n"
            "  -E\t\t\t\tStop after the preprocessing stage\n"
            "  -I dir\t\t\tSet an include directory search path\n"
            "  -O\t\t\t\tOptimize code\n"
            "  -O1\t\t\t\tThe same as -O\n"
            "  -O2\t\t\t\tOptimize code, spending bytes for speed\n"
            "  -Oi\t\t\t\tOptimize code, code size factor 200\n"
            "  -Os\t\t\t\tOptimize code, favouring size (as -O for now)\n"
            "  -T\t\t\t\tInclude source as comment\n"
            "  -V\t\t\t\tPrint the compiler version number\n"
            "  -W [-+]warning[,...]\t\tControl warnings ('-' disables, '+' enables)\n"
            "  -d\t\t\t\tDebug mode\n"
            "  -dM\t\t\t\tOutput all user macros (needs -E)\n"
            "  -dP\t\t\t\tOutput all predefined macros (needs -E)\n"
            "  -g\t\t\t\tAdd debug info to object file\n"
            "  -h\t\t\t\tHelp (this text)\n"
            "  -j\t\t\t\tDefault characters are signed\n"
            "  -muldiv\t\t\tMultiply and divide on the NorthBridge's unit (oocc)\n"
            "  -o name\t\t\tName the output file\n"
            "  -t sys\t\t\tSet the target system\n"
            "  -v\t\t\t\tIncrease verbosity\n"
            "\n"
            "Long options:\n"
            "  --add-source\t\t\tInclude source as comment\n"
            "  --all-cdecl\t\t\tMake functions default to __cdecl__\n"
            "  --bss-name seg\t\tSet the name of the BSS segment\n"
            "  --code-bank-limit n\t\tNatively, split a file's code at n bytes a segment (oocc)\n"
            "  --code-name seg\t\tSet the name of the CODE segment\n"
            "  --codesize x\t\t\tAccept larger code by factor x\n"
            "  --cpu type\t\t\tSet cpu type (65816 only)\n"
            "  --create-dep name\t\tCreate a make dependency file\n"
            "  --create-full-dep name\tCreate a full make dependency file\n"
            "  --data-name seg\t\tSet the name of the DATA segment\n"
            "  --debug\t\t\tDebug mode\n"
            "  --debug-tables name\t\tWrite symbol table debug info to a file\n"
            "  --debug-info\t\t\tAdd debug info to object file\n"
            "  --dep-target target\t\tUse this dependency target\n"
            "  --far-rodata\t\t\tRead-only data outside the data bank, in FARRODATA (oocc)\n"
            "  --help\t\t\tHelp (this text)\n"
            "  --include-dir dir\t\tSet an include directory search path\n"
            "  --int-enums\t\t\tMake enum types int where their constants fit (oocc)\n"
            "  --list-warnings\t\tList available warning types for -W\n"
            "  --local-strings\t\tEmit string literals immediately\n"
            "  --model model\t\t\tThe memory model: medium or large (oocc)\n"
            "  --objc\t\t\tRead the input as Objective-C, as a .m file is (oocc)\n"
            "  --opt-off name[,...]\t\tTurn these optimizer steps off (oocc)\n"
            "  --rodata-name seg\t\tSet the name of the RODATA segment\n"
            "  --signed-chars\t\tDefault characters are signed\n"
            "  --standard std\t\tLanguage standard (c89, c99, cc65)\n"
            "  --static-locals\t\tMake local variables static\n"
            "  --target sys\t\t\tSet the target system\n"
            "  --verbose\t\t\tIncrease verbosity\n"
            "  --version\t\t\tPrint the compiler version number\n"
            "  --warnings-as-errors\t\tTreat warnings as errors\n"
            "  --writable-strings\t\tMake string literals writable\n",
            ProgName);
}



static void SetSys (const char* Sys)
/* Define a target system. oocc: the compiler's targets are none and oodos
** (plans/clean-fork.md, unit 3, answer 2); cc65's 6502 targets went with the
** 6502 back end, and from src/common/target.c's table, which ca65, ld65 and
** cl65 share, in unit 4.
*/
{
    switch (Target = FindTarget (Sys)) {

        case TGT_NONE:
            break;

        case TGT_OODOS:
            /* oocc: OODOS 2.x's programs are native code of the large data
            ** model only (plans/c6-oodos-programs.md, answer 2)
            */
            DefineNumericMacro ("__OODOS__", 1);
            DataModelLarge = 1;
            break;

        default:
            AbEnd ("Unknown target system '%s'", Sys);
    }

    /* Initialize the translation tables for the target system */
    TgtTranslateInit ();
}



static void DefineCpuMacros (void)
/* Define macros for the target CPU: oocc, the 65816's (OptCPU accepts no other) */
{
    DefineNumericMacro ("__CPU_65816__", 1);

    /* Define the macros for instruction sets. We only include the ones for
    ** the available CPUs.
    */
    DefineNumericMacro ("__CPU_ISET_6502__", CPU_ISET_6502);
    DefineNumericMacro ("__CPU_ISET_65SC02__", CPU_ISET_65SC02);
    DefineNumericMacro ("__CPU_ISET_65C02__", CPU_ISET_65C02);
    DefineNumericMacro ("__CPU_ISET_W65C02__", CPU_ISET_W65C02);
    DefineNumericMacro ("__CPU_ISET_65816__", CPU_ISET_65816);

    /* Now define the macro that contains the bit set with the available
    ** cpu instructions.
    */
    DefineNumericMacro ("__CPU__", CPUIsets[CPU]);
}



static void FileNameOption (const char* Opt, const char* Arg, StrBuf* Name)
/* Handle an option that remembers a file name for later */
{
    /* Cannot have the option twice */
    if (SB_NotEmpty (Name)) {
        AbEnd ("Cannot use option '%s' twice", Opt);
    }
    /* A typo in OptTab[] might allow a NULL Arg */
    if (Arg == 0) {
        Internal ("Typo in OptTab[]; option '%s' should require an argument", Opt);
    }
    /* Remember the file name for later */
    SB_CopyStr (Name, Arg);
    SB_Terminate (Name);
}



static void DefineSym (const char* Def)
/* Define a symbol on the command line */
{
    const char* P = Def;

    /* The symbol must start with a character or underline */
    if (Def [0] != '_' && !IsAlpha (Def [0])) {
        InvDef (Def);
    }

    /* Check the symbol name */
    while (IsAlNum (*P) || *P == '_') {
        ++P;
    }

    /* Do we have a value given? */
    if (*P != '=') {
        if (*P != '\0') {
            InvDef (Def);
        }
        /* No value given. Define the macro with the value 1 */
        DefineNumericMacro (Def, 1);
    } else {
        /* We have a value, P points to the '=' character. Since the argument
        ** is const, create a copy and replace the '=' in the copy by a zero
        ** terminator.
        */
        char* Q;
        unsigned Len = strlen (Def)+1;
        char* S = (char*) xmalloc (Len);
        memcpy (S, Def, Len);
        Q = S + (P - Def);
        *Q++ = '\0';

        /* Define this as a macro */
        DefineTextMacro (S, Q);

        /* Release the allocated memory */
        xfree (S);
    }
}



static void CheckSegName (const char* Seg)
/* Abort if the given name is not a valid segment name */
{
    /* Print an error and abort if the name is not ok */
    if (!ValidSegName (Seg)) {
        AbEnd ("Segment name '%s' is invalid", Seg);
    }
}



static void OptAddSource (const char* Opt attribute ((unused)),
                          const char* Arg attribute ((unused)))
/* Add source lines as comments in generated assembler file */
{
    AddSource = 1;
}



static void OptAllCDecl (const char* Opt attribute ((unused)),
                         const char* Arg attribute ((unused)))
/* Make functions default to cdecl instead of fastcall. */
{
    AutoCDecl = 1;
}



static void OptBssName (const char* Opt attribute ((unused)), const char* Arg)
/* Handle the --bss-name option */
{
    /* Check for a valid name */
    CheckSegName (Arg);

    /* Set the name */
    SetSegName (SEG_BSS, Arg);
}



static void OptCodeBankLimit (const char* Opt, const char* Arg)
/* Handle the --code-bank-limit option (oocc): natively, the most bytes of code
** a code segment gets before the functions after it go in the next segment
** (plans/code-split.md); 0 turns the split off
*/
{
    unsigned long N;
    char C;
    if (Arg[0] < '0' || Arg[0] > '9' || sscanf (Arg, "%lu%c", &N, &C) != 1 || N > 0x10000) {
        AbEnd ("Invalid argument for %s: '%s' (0 to 65536)", Opt, Arg);
    }
    CodeBankLimit = (unsigned) N;
}



static void OptCodeName (const char* Opt attribute ((unused)), const char* Arg)
/* Handle the --code-name option */
{
    /* Check for a valid name */
    CheckSegName (Arg);

    /* Set the name */
    SetSegName (SEG_CODE, Arg);
}



static void OptCodeSize (const char* Opt, const char* Arg)
/* Handle the --codesize option */
{
    unsigned Factor;
    char     BoundsCheck;

    /* Numeric argument expected */
    if (sscanf (Arg, "%u%c", &Factor, &BoundsCheck) != 1 ||
        Factor < 10 || Factor > 1000) {
        AbEnd ("Argument for %s is invalid", Opt);
    }
    IS_Set (&CodeSizeFactor, Factor);
}



static void OptOptOff (const char* Opt, const char* Arg)
/* oocc#128: --opt-off Name[,Name...] (or --opt-off=...): those optimizer
** steps off, as OOCC_OPT_OFF turns them off; given again, more are added
*/
{
    if (Arg[0] == '\0') {
        AbEnd ("Argument for %s is empty: name a step of the optimizer", Opt);
    }
    if (OptOffList == 0) {
        OptOffList = xstrdup (Arg);
    } else {
        size_t Len = strlen (OptOffList);
        OptOffList = xrealloc (OptOffList, Len + strlen (Arg) + 2);
        OptOffList[Len] = ',';
        strcpy (OptOffList + Len + 1, Arg);
    }
}



static void OptCreateDep (const char* Opt, const char* Arg)
/* Handle the --create-dep option */
{
    FileNameOption (Opt, Arg, &DepName);
}



static void OptCreateFullDep (const char* Opt attribute ((unused)),
                              const char* Arg)
/* Handle the --create-full-dep option */
{
    FileNameOption (Opt, Arg, &FullDepName);
}



static void OptCPU (const char* Opt, const char* Arg)
/* Handle the --cpu option */
{
    /* Find the CPU from the given name. oocc: the compiler generates 65816
    ** code only, so it accepts only the 65816 (plans/clean-fork.md, unit 3)
    */
    CPU = FindCPU (Arg);
    if (CPU != CPU_65816) {
        AbEnd ("Invalid argument for %s: '%s' (the compiler is the 65816's)", Opt, Arg);
    }
}



static void OptDataName (const char* Opt attribute ((unused)), const char* Arg)
/* Handle the --data-name option */
{
    /* Check for a valid name */
    CheckSegName (Arg);

    /* Set the name */
    SetSegName (SEG_DATA, Arg);
}



static void OptDebug (const char* Opt attribute ((unused)),
                      const char* Arg attribute ((unused)))
/* Compiler debug mode */
{
    ++Debug;
}

static void OptDebugTables (const char* Opt, const char* Arg)
/* Dump tables to file */
{
    FileNameOption (Opt, Arg, &DebugTableName);
}

static void OptDebugInfo (const char* Opt attribute ((unused)),
                          const char* Arg attribute ((unused)))
/* Add debug info to the object file */
{
    DebugInfo = 1;
}



static void OptDepTarget (const char* Opt attribute ((unused)), const char* Arg)
/* Handle the --dep-target option */
{
    FileNameOption (Opt, Arg, &DepTarget);
}



static void OptHelp (const char* Opt attribute ((unused)),
                     const char* Arg attribute ((unused)))
/* Print usage information and exit */
{
    Usage ();
    exit (EXIT_SUCCESS);
}



static void OptIncludeDir (const char* Opt attribute ((unused)), const char* Arg)
/* Add an include search path */
{
    AddSearchPath (SysIncSearchPath, Arg);
    AddSearchPath (UsrIncSearchPath, Arg);
}



static void OptListWarnings (const char* Opt attribute ((unused)),
                             const char* Arg attribute ((unused)))
/* List all warning types */
{
    /* List the warnings */
    ListWarnings (stdout);

    /* Terminate */
    exit (EXIT_SUCCESS);
}



static void OptLocalStrings (const char* Opt attribute ((unused)),
                             const char* Arg attribute ((unused)))
/* Emit string literals immediately */
{
    IS_Set (&LocalStrings, 1);
}



/* oocc: the last model given was MEDIUM, by this option (refused with -t oodos) */
static const char* MediumGiven = 0;



static void OptObjC (const char* Opt attribute ((unused)),
                     const char* Arg attribute ((unused)))
/* oocc#185: read the input as Objective-C, whatever its name */
{
    ObjC = 1;
}



static void SetModel (const char* Opt, unsigned char Large)
/* oocc: natively, the memory model (spec/abi-65816.md 9.1), given by Opt:
** MEDIUM (16-bit data pointers, data in bank 0) or LARGE (24-bit data
** pointers, static data in a data bank: section 9). SMALL isn't built yet.
*/
{
    DataModelLarge = Large;
    MediumGiven = Large? 0 : Opt;
}



static void OptModel (const char* Opt attribute ((unused)), const char* Arg)
/* Handle the --model option (oocc): small, medium or large (spec/abi-65816.md 9.1) */
{
    if (strcmp (Arg, "small") == 0) {
        AbEnd ("--model small: SMALL is not built: oocc 1.5 unit 6 (--model medium or large)");
    } else if (strcmp (Arg, "medium") == 0) {
        SetModel ("--model medium", 0);
    } else if (strcmp (Arg, "large") == 0) {
        SetModel ("--model large", 1);
    } else {
        AbEnd ("Invalid argument for --model: '%s' (small, medium or large)", Arg);
    }
}



static void OptDataModel (const char* Opt attribute ((unused)), const char* Arg)
/* Handle the --data-model option (oocc 1.0's), removed in 1.6 (spec/abi-65816.md
** 9.1): refused, naming --model. small was MEDIUM (1.0's small data model, not
** SMALL), large LARGE.
*/
{
    if (strcmp (Arg, "small") == 0) {
        AbEnd ("--data-model was removed in oocc 1.6: use --model medium (--data-model small was MEDIUM)");
    } else if (strcmp (Arg, "large") == 0) {
        AbEnd ("--data-model was removed in oocc 1.6: use --model large");
    } else {
        AbEnd ("--data-model was removed in oocc 1.6: use --model (medium or large)");
    }
}



static void OptIntEnums (const char* Opt attribute ((unused)),
                         const char* Arg attribute ((unused)))
/* oocc#173: make every enum type int, two bytes and signed, as 16-bit DOS
** compilers do, whatever its constants (one outside int's range keeps the
** usual rule, and warns)
*/
{
    IS_Set (&IntEnums, 1);
}



static void OptFarRodata (const char* Opt attribute ((unused)),
                          const char* Arg attribute ((unused)))
/* oocc#265: in LARGE, the read-only data in a segment of its own, FARRODATA
** (unless --rodata-name names another), outside the data bank, and reached
** by long addressing (spec/abi-65816.md 9.3)
*/
{
    FarRodata = 1;
    SetSegName (SEG_RODATA, "FARRODATA");
}



static void OptRodataName (const char* Opt attribute ((unused)), const char* Arg)
/* Handle the --rodata-name option */
{
    /* Check for a valid name */
    CheckSegName (Arg);

    /* Set the name */
    SetSegName (SEG_RODATA, Arg);
}



static void OptSignedChars (const char* Opt attribute ((unused)),
                            const char* Arg attribute ((unused)))
/* Use 'signed char' as the underlying type of 'char' */
{
    IS_Set (&SignedChars, 1);
}



static void OptStandard (const char* Opt, const char* Arg)
/* Handle the --standard option */
{
    /* Find the standard from the given name */
    standard_t Std = FindStandard (Arg);
    if (Std == STD_UNKNOWN) {
        AbEnd ("Invalid argument for %s: '%s'", Opt, Arg);
    } else if (IS_Get (&Standard) != STD_UNKNOWN) {
        AbEnd ("Option %s given more than once", Opt);
    } else {
        IS_Set (&Standard, Std);
    }
}



static void OptStaticLocals (const char* Opt attribute ((unused)),
                             const char* Arg attribute ((unused)))
/* Place local variables in static storage */
{
    IS_Set (&StaticLocals, 1);
}



static void OptTarget (const char* Opt attribute ((unused)), const char* Arg)
/* Set the target system */
{
    SetSys (Arg);
}



static void OptVerbose (const char* Opt attribute ((unused)),
                        const char* Arg attribute ((unused)))
/* Increase verbosity */
{
    ++Verbosity;
}



static void OptVersion (const char* Opt attribute ((unused)),
                        const char* Arg attribute ((unused)))
/* Print the compiler version */
{
    fprintf (stderr, "%s (oocc) %s\n", ProgName, GetVersionAsString ());
    exit (EXIT_SUCCESS);
}



static void OptWarning (const char* Opt attribute ((unused)), const char* Arg)
/* Handle the -W option */
{
    StrBuf W = AUTO_STRBUF_INITIALIZER;

    /* Arg is a list of suboptions, separated by commas */
    while (Arg) {

        const char* Pos;
        int         Enabled = 1;
        IntStack*   S;

        /* The suboption may be prefixed with '-' or '+' */
        if (*Arg == '-') {
            Enabled = 0;
            ++Arg;
        } else if (*Arg == '+') {
            /* This is the default */
            ++Arg;
        }

        /* Get the next suboption */
        Pos = strchr (Arg, ',');
        if (Pos) {
            SB_CopyBuf (&W, Arg, Pos - Arg);
            Arg = Pos + 1;
        } else {
            SB_CopyStr (&W, Arg);
            Arg = 0;
        }
        SB_Terminate (&W);

        /* Search for the warning */
        S = FindWarning (SB_GetConstBuf (&W));
        if (S == 0) {
            InvArg (Opt, SB_GetConstBuf (&W));
        }
        IS_Set (S, Enabled);
    }

    /* Free allocated memory */
    SB_Done (&W);
}



static void OptWarningsAsErrors (const char* Opt attribute ((unused)),
                                 const char* Arg attribute ((unused)))
/* Generate an error if any warnings occur */
{
    IS_Set (&WarningsAreErrors, 1);
}



static void OptWritableStrings (const char* Opt attribute ((unused)),
                                const char* Arg attribute ((unused)))
/* Make string literals writable */
{
    IS_Set (&WritableStrings, 1);
}



int main (int argc, char* argv[])
{
    /* Program long options */
    static const LongOpt OptTab[] = {
        { "--add-source",           0,      OptAddSource            },
        { "--all-cdecl",            0,      OptAllCDecl             },
        { "--bss-name",             1,      OptBssName              },
        { "--code-bank-limit",      1,      OptCodeBankLimit        },
        { "--code-name",            1,      OptCodeName             },
        { "--codesize",             1,      OptCodeSize             },
        { "--cpu",                  1,      OptCPU                  },
        { "--create-dep",           1,      OptCreateDep            },
        { "--create-full-dep",      1,      OptCreateFullDep        },
        { "--data-name",            1,      OptDataName             },
        { "--debug",                0,      OptDebug                },
        { "--debug-tables",         1,      OptDebugTables          },
        { "--debug-info",           0,      OptDebugInfo            },
        { "--dep-target",           1,      OptDepTarget            },
        { "--far-rodata",           0,      OptFarRodata            },
        { "--data-model",           1,      OptDataModel            },
        { "--help",                 0,      OptHelp                 },
        { "--include-dir",          1,      OptIncludeDir           },
        { "--int-enums",            0,      OptIntEnums             },
        { "--list-warnings",        0,      OptListWarnings         },
        { "--local-strings",        0,      OptLocalStrings         },
        { "--model",                1,      OptModel                },
        { "--objc",                 0,      OptObjC                 },
        { "--opt-off",              1,      OptOptOff               },
        { "--rodata-name",          1,      OptRodataName           },
        { "--signed-chars",         0,      OptSignedChars          },
        { "--standard",             1,      OptStandard             },
        { "--static-locals",        0,      OptStaticLocals         },
        { "--target",               1,      OptTarget               },
        { "--verbose",              0,      OptVerbose              },
        { "--version",              0,      OptVersion              },
        { "--warnings-as-errors",   0,      OptWarningsAsErrors     },
        { "--writable-strings",     0,      OptWritableStrings      },
    };

    unsigned I;
    int Finished;               /* oocc: FinishCompile ran */

    /* Initialize the input file name */
    const char* InputFile  = 0;

    /* Initialize the cmdline module */
    InitCmdLine (&argc, &argv, "cc65");

    /* Initialize the default segment names */
    InitSegNames ();

    /* Initialize the segment address sizes table */
    InitSegAddrSizes ();

    /* Initialize the include search paths */
    InitIncludePaths ();

    /* Parse the command line */
    I = 1;
    while (I < ArgCount) {

        const char* P;

        /* Get the argument */
        const char* Arg = ArgVec[I];

        /* Check for an option */
        if (Arg[0] == '-') {

            switch (Arg[1]) {

                case '-':
                    if (strncmp (Arg, "--opt-off=", 10) == 0) {
                        OptOptOff ("--opt-off", Arg + 10);
                    } else {
                        LongOption (&I, OptTab, sizeof(OptTab)/sizeof(OptTab[0]));
                    }
                    break;

                case 'd':
                    P = Arg + 2;
                    if (*P == '\0') {
                        OptDebug (Arg, 0);
                    } else {
                        while (*P) {
                            switch (*P) {
                                case 'M':
                                    DumpUserMacros = 1;
                                    break;
                                case 'P':
                                    DumpPredefMacros = 1;
                                    break;
                                default:
                                    UnknownOption (Arg);
                                    break;
                            }
                            ++P;
                        }
                    }
                    break;

                case 'h':
                case '?':
                    OptHelp (Arg, 0);
                    break;

                case 'g':
                    OptDebugInfo (Arg, 0);
                    break;

                case 'j':
                    OptSignedChars (Arg, 0);
                    break;

                case 'm':
                    /* oocc#293: -muldiv, the one option of this letter */
                    if (strcmp (Arg, "-muldiv") == 0) {
                        MulDiv = 1;
                    } else {
                        UnknownOption (Arg);
                    }
                    break;

                case 'o':
                    SetOutputName (GetArg (&I, 2));
                    break;

                case 't':
                    OptTarget (Arg, GetArg (&I, 2));
                    break;

                case 'v':
                    OptVerbose (Arg, 0);
                    break;

                case 'C':
                    P = Arg + 2;
                    while (*P) {
                        switch (*P++) {
                            case 'l':
                                OptStaticLocals (Arg, 0);
                                break;
                            default:
                                UnknownOption (Arg);
                                break;
                        }
                    }
                    break;

                case 'D':
                    DefineSym (GetArg (&I, 2));
                    break;

                case 'E':
                    PreprocessOnly = 1;
                    break;

                case 'I':
                    OptIncludeDir (Arg, GetArg (&I, 2));
                    break;

                case 'O':
                    /* oocc#127: -O and -O1 are one level; -O2 and -Os.
                    ** The last given counts.
                    */
                    P = Arg + 2;
                    if (strcmp (P, "1") == 0) {
                        IS_Set (&Optimize, OPT_1);
                    } else if (strcmp (P, "2") == 0) {
                        IS_Set (&Optimize, OPT_2);
                    } else if (strcmp (P, "s") == 0) {
                        IS_Set (&Optimize, OPT_S);
                    } else {
                        IS_Set (&Optimize, OPT_1);
                        while (*P) {
                            switch (*P++) {
                                case 'i':
                                    IS_Set (&CodeSizeFactor, 200);
                                    break;
                                default:
                                    UnknownOption (Arg);
                                    break;
                            }
                        }
                    }
                    break;

                case 'T':
                    OptAddSource (Arg, 0);
                    break;

                case 'V':
                    OptVersion (Arg, 0);
                    break;

                case 'W':
                    OptWarning (Arg, GetArg (&I, 2));
                    break;

                default:
                    UnknownOption (Arg);
                    break;
            }
        } else {
            if (InputFile) {
                fprintf (stderr, "additional file specs ignored\n");
            } else {
                InputFile = Arg;
            }
        }

        /* Next argument */
        ++I;
    }

    /* oocc#127: the level #pragma optimize (on) returns to */
    OptCmdLevel = (unsigned char) IS_Get (&Optimize);

    /* Did we have a file spec on the command line? */
    if (InputFile == 0) {
        AbEnd ("No input files");
    }

    /* oocc#185: a .m file is Objective-C (not .M, which is Objective-C++ to
    ** gcc and clang: R239-6)
    */
    {
        const char* Ext = FindExt (InputFile);
        if (Ext != 0 && strcmp (Ext, ".m") == 0) {
            ObjC = 1;
        }
    }

    /* The options to output macros can only be used with -E */
    if ((DumpPredefMacros || DumpUserMacros) && !PreprocessOnly) {
        AbEnd ("Preprocessor macro output can only be used together with -E");
    }

    /* Add the default include search paths. */
    FinishIncludePaths ();

    /* Create the output file name if it was not explicitly given */
    MakeDefaultOutputName (InputFile);

    /* oocc: OODOS's programs are LARGE only; a MEDIUM one would compile, then
    ** fail to link with oodos.lib (plans/cleanup-after-1.0.md, item 4;
    ** spec/abi-65816.md 9.1). -t oodos with --model medium, in either order,
    ** stops here.
    */
    if (Target == TGT_OODOS && MediumGiven) {
        AbEnd ("-t oodos is the LARGE model: %s can't be used with it", MediumGiven);
    }

    /* oocc#265: read-only data outside the data bank is LARGE's alone: a
    ** MEDIUM program's data pointers are 16 bits, in bank 0
    */
    if (FarRodata && !DataModelLarge) {
        AbEnd ("--far-rodata needs the LARGE model (--model large, or -t oodos)");
    }

    /* The CPU is the 65816, the native back end's. Define macros that allow
    ** to query the CPU.
    */
    CPU = CPU_65816;
    if (DataModelLarge) {
        DefineNumericMacro ("__OOCC_LARGE__", 1);
    } else {
        DefineNumericMacro ("__OOCC_MEDIUM__", 1);
    }
    DefineCpuMacros ();
    /* oocc#293: a program built for the NorthBridge's multiply and divide
    ** unit (chipset revision 7) says so
    */
    if (MulDiv) {
        DefineNumericMacro ("__OOCC_MULDIV__", 1);
    }

    /* The memory model is near: natively, every call is JSL whatever it is,
    ** and -mm went (plans/cleanup-after-1.0.md, item 5)
    */
    SetMemoryModel (MMODEL_NEAR);

    /* If no language standard was given, use the default one */
    if (IS_Get (&Standard) == STD_UNKNOWN) {
        IS_Set (&Standard, STD_DEFAULT);
    }

    /* Track string buffer allocation */
    InitDiagnosticStrBufs ();

    /* Go! */
    Compile (InputFile);
    Finished = 0;

    /* Create the output file if we didn't had any errors */
    if (PreprocessOnly == 0 && (GetTotalErrors () == 0 || Debug)) {

        /* Emit literals, do cleanup and optimizations. oocc: natively, the
        ** code split may refuse a function here, after Compile's report, so
        ** errors found here are reported again
        */
        unsigned Errors = GetTotalErrors ();
        FinishCompile ();
        Finished = 1;
        if (GetTotalErrors () > Errors) {
            ErrorReport ();
        }
    }

    /* oocc: natively, FinishCompile may refuse a function larger than the code
    ** bank limit (the code split); then there is no output, as for any error
    */
    if (Finished && (GetTotalErrors () == 0 || Debug)) {

        /* Open the file */
        OpenOutputFile ();

        /* Write the output to the file */
        WriteAsmOutput ();
        Print (stdout, 1, "Wrote output to '%s'\n", OutputFilename);

        /* Close the file, check for errors */
        CloseOutputFile ();

        /* Create dependencies if requested */
        CreateDependencies ();
    }

    /* Done with tracked string buffer allocation */
    DoneDiagnosticStrBufs ();

    /* Free up the segment address sizes table */
    DoneSegAddrSizes ();

    /* Return an apropriate exit code */
    return (GetTotalErrors () > 0)? EXIT_FAILURE : EXIT_SUCCESS;
}
