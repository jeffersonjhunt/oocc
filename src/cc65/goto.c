/*****************************************************************************/
/*                                                                           */
/*                                  goto.c                                   */
/*                                                                           */
/*              Goto and label handling for the cc65 C compiler              */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 2000     Ullrich von Bassewitz                                        */
/*              Wacholderweg 14                                              */
/*              D-70597 Stuttgart                                            */
/* EMail:       uz@musoftware.de                                             */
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



#include "asmlabel.h"
#include "codeent.h"
#include "codegen.h"
#include "global.h"
#include "codeseg.h"
#include "cpu.h"
#include "error.h"
#include "exprdesc.h"
#include "expr.h"
#include "function.h"
#include "loadexpr.h"
#include "scanner.h"
#include "seqpoint.h"
#include "standard.h"
#include "stmt.h"
#include "symtab.h"
#include "goto.h"
#include "objcpool.h"
#include "unroll.h"



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



StatementFlags GotoStatement (void)
/* Process a goto statement and return one of the SF_xxx flags from stmt.h. */
{
    /* Eat the "goto" */
    NextToken ();
    ++UnrollLabels;             /* oocc#127: a loop holding it isn't unrolled */

    /* Label name must follow */
    if (CurTok.Tok == TOK_IDENT) {

        /* Add a new label symbol if we don't have one until now. oocc#248:
        ** first, the drain of the @autoreleasepool blocks it leaves, while
        ** their pools are where the goto is
        */
        SymEntry* Entry;
        ObjCPoolGoto (CurTok.Ident);
        Entry = AddLabelSym (CurTok.Ident, SC_REF | SC_GOTO);

        /* Jump to the label */
        g_jump (Entry->V.L.Label);

        /* Eat the label name */
        NextToken ();

    } else if (CurTok.Tok == TOK_STAR && IS_Get (&Standard) >= STD_CC65) {
        SymEntry *arr, *idx;
        ExprDesc desc;

        ED_Init (&desc);

        NextToken ();

        /* arr[foo], we only support simple foo for now */
        if (CurTok.Tok == TOK_IDENT &&
            (arr = FindSym (CurTok.Ident))) {
            NextToken ();

            /* Find array size */
            if (!IsTypeArray (arr->Type) || SizeOf (arr->Type) == 0 ||
                (arr->Flags & SC_STORAGEMASK) != SC_STATIC ||
                SizeOf (GetElementType(arr->Type)) != 2) {
                Error ("Expected a static array");
            } else if (GetElementCount (arr->Type) > 127) {
                Error ("Only arrays with <= 127 labels are supported, got %lu",
                       GetElementCount (arr->Type));
            }

            ConsumeLBrack ();

            /* oocc: natively a computed goto is refused; its operand is
            ** parsed as before, so that the messages after it are the same.
            ** cc65's 6502 code for it went with the 6502 back end
            ** (plans/clean-fork.md, unit 3).
            */
            g_todo ("a computed goto");

            if (CurTok.Tok == TOK_ICONST) {
                NextToken ();

                /* Append deferred inc/dec at sequence point */
                DoDeferred (SQP_KEEP_NONE, &desc);
            } else if (CurTok.Tok == TOK_IDENT &&
                       (idx = FindSym (CurTok.Ident))) {
                hie10 (&desc);
                LoadExpr (CF_NONE, &desc);

                /* Append deferred inc/dec at sequence point */
                DoDeferred (SQP_KEEP_EAX, &desc);
            } else {
                Error ("Only simple expressions are supported for computed goto");
            }

            ConsumeRBrack ();
        } else {
            /* It was not TOK_IDENT, or we couldn't find the symbol */
            Error ("Array name expected");
        }
    } else {
        Error ("Label name expected");
    }

    return SF_GOTO | SF_ANY_GOTO;
}



void DoLabel (void)
/* Define a label. */
{
    /* Add a label symbol */
    SymEntry* Entry = AddLabelSym (CurTok.Ident, SC_DEF);

    /* Emit the jump label */
    CS_AddLabel (CS->Code, LocalLabelName (Entry->V.L.Label));
    ++UnrollLabels;             /* oocc#127: a loop holding it isn't unrolled */

    /* Eat the ident and colon */
    NextToken ();
    NextToken ();
}
