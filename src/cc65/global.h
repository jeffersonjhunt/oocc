/*****************************************************************************/
/*                                                                           */
/*                                 global.h                                  */
/*                                                                           */
/*                 Global variables for the cc65 C compiler                  */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 1998-2015, Ullrich von Bassewitz                                      */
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



#ifndef GLOBAL_H
#define GLOBAL_H



/* common */
#include "intstack.h"
#include "strbuf.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* Options */
extern unsigned char    AddSource;              /* Add source lines as comments */
extern unsigned char    AllowNewComments;       /* Allow new style comments in C89 mode */
extern unsigned char    AutoCDecl;              /* Make functions default to __cdecl__ */
extern unsigned char    DebugInfo;              /* Add debug info to the obj */
extern unsigned char    DumpPredefMacros;       /* Output predefined macros */
extern unsigned char    DumpUserMacros;         /* Output user macros */
extern unsigned char    PreprocessOnly;         /* Just preprocess the input */
extern unsigned char    DataModelLarge;         /* oocc: natively, the large data model (section 9) */
extern unsigned         CodeBankLimit;          /* oocc: natively, a code segment's most bytes before the next; 0 is no split */
extern char*            OptOffList;             /* oocc#128: --opt-off's step names, or 0 */
extern unsigned char    ObjC;                   /* oocc#185: Objective-C mode (a .m file, or --objc) */
extern unsigned char    FarRodata;              /* oocc#265: --far-rodata, read-only data outside the data bank */
extern unsigned char    MulDiv;                 /* oocc#293: -muldiv, the NorthBridge's multiply and divide unit */

/* Stackable options */
extern IntStack         WritableStrings;        /* Literal strings are r/w */
extern IntStack         LocalStrings;           /* Emit string literals immediately */
extern IntStack         StaticLocals;           /* Make local variables static */
extern IntStack         SignedChars;            /* Use 'signed char' as the underlying type of 'char' */
extern IntStack         IntEnums;               /* oocc#173: every enum type is int, as 16-bit DOS compilers */
extern IntStack         Optimize;               /* Optimize flag: off, or an OPT_ level (oocc#127) */
extern IntStack         CodeSizeFactor;         /* Size factor for generated code */

/* oocc#127: the optimizer's levels, Optimize's values (doc/guide/cc65.md) */
#define OPT_OFF         0                       /* no -O */
#define OPT_1           1                       /* -O, -O1: every step no bigger and no slower */
#define OPT_2           2                       /* -O2: -O1, and steps that spend bytes for speed */
#define OPT_S           3                       /* -Os: -O1, favouring size (for now -O1 itself) */
extern unsigned char    OptCmdLevel;            /* oocc#127: the command line's level (#pragma optimize on) */

/* File names */
extern StrBuf           DepName;                /* Name of dependencies file */
extern StrBuf           FullDepName;            /* Name of full dependencies file */
extern StrBuf           DepTarget;              /* Name of dependency target */
extern StrBuf           DebugTableName;         /* Name of debug table dump file */



/* End of global.h */

#endif
