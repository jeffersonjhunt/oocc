/*****************************************************************************/
/*                                                                           */
/*                                fmtcheck.h                                 */
/*                                                                           */
/*      oocc: printf and scanf formats checked against their arguments       */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



#ifndef FMTCHECK_H
#define FMTCHECK_H



/* cc65 */
#include "exprdesc.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* One call's check */
typedef struct FmtCheck FmtCheck;
struct FmtCheck {
    unsigned    Kind;           /* FMT_PRINTF or FMT_SCANF (declattr.h) */
    int         Warn;           /* oocc#216: the format warning is on */
    unsigned    FmtArg;         /* The format's argument, from 1; 0: no check */
    unsigned    FirstArg;       /* The first argument it formats, 0 for none */
    char*       Fmt;            /* The format, if it is a string literal */
    const char* Pos;            /* Where its next conversion is looked for */
    unsigned    Pending;        /* Arguments the current conversion still wants */
    unsigned    Want[3];        /* and what they are (fmtcheck.c's W_) */
    unsigned    WantSize[3];
    char        Spec[24];       /* The current conversion's text */
};



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



void FC_Init (FmtCheck* F, const ExprDesc* Func);
/* Start the check of a call to Func: one with the format attribute, or one of
** the printf and scanf families declared at file scope
*/

void FC_Arg (FmtCheck* F, unsigned N, const ExprDesc* Arg);
/* Argument N (from 1) of the call, as it was parsed, before its conversion */

void FC_Done (FmtCheck* F);
/* The call's arguments are all seen: warn if the format wants more */



/* End of fmtcheck.h */

#endif
