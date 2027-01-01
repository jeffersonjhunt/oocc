/*****************************************************************************/
/*                                                                           */
/*                                 global.c                                  */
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



#include "global.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



unsigned char AddSource         = 0;    /* Add source lines as comments */
unsigned char AllowNewComments  = 0;    /* Allow new style comments in C89 mode */
unsigned char AutoCDecl         = 0;    /* Make functions default to __cdecl__ */
unsigned char DebugInfo         = 0;    /* Add debug info to the obj */
unsigned char DumpPredefMacros  = 0;    /* Output predefined macros */
unsigned char DumpUserMacros    = 0;    /* Output user macros */
unsigned char PreprocessOnly    = 0;    /* Just preprocess the input */
unsigned char DataModelLarge    = 0;    /* oocc: natively, the large data model */
unsigned      CodeBankLimit     = 61440;/* oocc: natively, the most code a segment gets before the next */
char*         OptOffList        = 0;    /* oocc#128: --opt-off's step names */
unsigned char ObjC              = 0;    /* oocc#185: Objective-C mode (a .m file, or --objc) */
unsigned char FarRodata         = 0;    /* oocc#265: --far-rodata, read-only data outside the data bank */
unsigned char MulDiv            = 0;    /* oocc#293: -muldiv, the NorthBridge's multiply and divide unit */
unsigned char OptCmdLevel       = OPT_OFF;/* oocc#127: the command line's optimizer level */

/* Stackable options */
IntStack WritableStrings    = INTSTACK(0);  /* Literal strings are r/w */
IntStack LocalStrings       = INTSTACK(0);  /* Emit string literals immediately */
IntStack StaticLocals       = INTSTACK(0);  /* Make local variables static */
IntStack SignedChars        = INTSTACK(0);  /* Make characters signed by default */
IntStack IntEnums           = INTSTACK(0);  /* oocc#173: every enum type is int */
IntStack Optimize           = INTSTACK(0);  /* Optimize flag: off, or an OPT_ level (oocc#127) */
IntStack CodeSizeFactor     = INTSTACK(100);/* Size factor for generated code */

/* File names */
StrBuf DepName        = STATIC_STRBUF_INITIALIZER; /* Name of dependencies file */
StrBuf FullDepName    = STATIC_STRBUF_INITIALIZER; /* Name of full dependencies file */
StrBuf DepTarget      = STATIC_STRBUF_INITIALIZER; /* Name of dependency target */
StrBuf DebugTableName = STATIC_STRBUF_INITIALIZER; /* Name of debug table dump file */
