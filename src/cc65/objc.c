/*****************************************************************************/
/*                                                                           */
/*                                  objc.c                                   */
/*                                                                           */
/*   oocc: Objective-C's '@' tokens, refused until they are built (#185)     */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



/* oocc#185 (the 2.0 plan's step C): in Objective-C mode (a .m file, or
** --objc) the scanner makes '@' and the '@' keywords tokens (scanner.c), and
** every construct one begins is refused here for now, where a declaration, a
** statement or an expression's operand may begin (compile.c, stmt.c and
** expr.c). The construct is skipped whole, to its @end, its ';', or its
** parentheses and braces, so that it gives one error, on its first line,
** and nothing in it is taken as C. The later steps (186: @interface and
** @implementation; 117: message expressions and @selector) replace these
** refusals one by one.
*/



#include <stdlib.h>
#include <string.h>

/* cc65 */
#include "error.h"
#include "objc.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* The '@' keywords */
/* CAUTION: table must be sorted for bsearch */
static const struct ObjCKey {
    const char* Name;
    token_t     Tok;
} ObjCKeys[] = {
/* BEGIN SORTED.SH */
    { "autoreleasepool",        TOK_AT_AUTORELEASEPOOL          },
    { "catch",                  TOK_AT_CATCH                    },
    { "class",                  TOK_AT_CLASS                    },
    { "compatibility_alias",    TOK_AT_COMPATIBILITY_ALIAS      },
    { "defs",                   TOK_AT_DEFS                     },
    { "dynamic",                TOK_AT_DYNAMIC                  },
    { "encode",                 TOK_AT_ENCODE                   },
    { "end",                    TOK_AT_END                      },
    { "finally",                TOK_AT_FINALLY                  },
    { "implementation",         TOK_AT_IMPLEMENTATION           },
    { "interface",              TOK_AT_INTERFACE                },
    { "optional",               TOK_AT_OPTIONAL                 },
    { "package",                TOK_AT_PACKAGE                  },
    { "private",                TOK_AT_PRIVATE                  },
    { "property",               TOK_AT_PROPERTY                 },
    { "protected",              TOK_AT_PROTECTED                },
    { "protocol",               TOK_AT_PROTOCOL                 },
    { "public",                 TOK_AT_PUBLIC                   },
    { "required",               TOK_AT_REQUIRED                 },
    { "selector",               TOK_AT_SELECTOR                 },
    { "synchronized",           TOK_AT_SYNCHRONIZED             },
    { "synthesize",             TOK_AT_SYNTHESIZE               },
    { "throw",                  TOK_AT_THROW                    },
    { "try",                    TOK_AT_TRY                      },
/* END SORTED.SH */
};
#define OBJC_KEY_COUNT  (sizeof (ObjCKeys) / sizeof (ObjCKeys[0]))



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



static int CmpObjCKey (const void* Key, const void* Elem)
/* Compare function for bsearch */
{
    return strcmp ((const char*) Key, ((const struct ObjCKey*) Elem)->Name);
}



token_t ObjCKeyword (const char* Name)
/* The token of '@' and Name: an '@' keyword's, or TOK_AT_NAME */
{
    const struct ObjCKey* K = bsearch (Name, ObjCKeys, OBJC_KEY_COUNT, sizeof (ObjCKeys[0]), CmpObjCKey);
    return K? K->Tok : TOK_AT_NAME;
}



static const char* KeyName (token_t Tok)
/* The name after the '@' of an '@' keyword's token */
{
    unsigned I;
    for (I = 0; I < OBJC_KEY_COUNT; ++I) {
        if (ObjCKeys[I].Tok == Tok) {
            return ObjCKeys[I].Name;
        }
    }
    return "?";
}



static int IsBoxedName (const char* Name)
/* R239-5: true if '@' and Name is a boxed literal, @YES, @NO, @true or @false */
{
    return strcmp (Name, "YES") == 0 || strcmp (Name, "NO") == 0 ||
           strcmp (Name, "true") == 0 || strcmp (Name, "false") == 0;
}



int ObjCExprAhead (void)
/* True if CurTok, an '@' token, begins an expression's operand: '@' (a
** literal), @selector, @encode or @protocol followed by '('
*/
{
    switch (CurTok.Tok) {
        case TOK_AT:
        case TOK_AT_SELECTOR:
        case TOK_AT_ENCODE:
            return 1;
        case TOK_AT_PROTOCOL:
            return NextTok.Tok == TOK_LPAREN;
        default:
            return 0;
    }
}



void ObjCSkipBalanced (void)
/* If CurTok opens a group, '(', '[' or '{', skip it to its end, nested
** groups in it, and the end
*/
{
    int Depth = 0;
    if (CurTok.Tok != TOK_LPAREN && CurTok.Tok != TOK_LBRACK && CurTok.Tok != TOK_LCURLY) {
        return;
    }
    do {
        switch (CurTok.Tok) {
            case TOK_LPAREN:
            case TOK_LBRACK:
            case TOK_LCURLY:
                ++Depth;
                break;
            case TOK_RPAREN:
            case TOK_RBRACK:
            case TOK_RCURLY:
                --Depth;
                break;
            default:
                break;
        }
        NextToken ();
    } while (Depth > 0 && CurTok.Tok != TOK_CEOF);
}



void ObjCSkipPast (token_t End)
/* Skip to End, outside any group, and past it */
{
    while (CurTok.Tok != End && CurTok.Tok != TOK_CEOF) {
        if (CurTok.Tok == TOK_LPAREN || CurTok.Tok == TOK_LBRACK || CurTok.Tok == TOK_LCURLY) {
            ObjCSkipBalanced ();
        } else {
            NextToken ();
        }
    }
    if (CurTok.Tok == End) {
        NextToken ();
    }
}



void ObjCRefuse (ObjCWhere Where, ExprDesc* E)
/* CurTok is an '@' token: the construct it begins is refused, one error on
** its line, and skipped, so that nothing after it is taken as C. In an
** expression (OBJC_EXPR) E is made the constant 0.
*/
{
    token_t Tok = CurTok.Tok;

    /* The error, on the construct's first line */
    if (Tok == TOK_AT) {
        if (NextTok.Tok == TOK_SCONST || NextTok.Tok == TOK_WCSCONST) {
            Error ("Objective-C string literals (@\"...\") are not supported yet");
        } else {
            Error ("Objective-C's '@' literals are not supported yet");
        }
    } else if (Tok == TOK_AT_END) {
        Error ("'@end' without its '@interface', '@implementation' or '@protocol'");
    } else if (Tok == TOK_AT_NAME && IsBoxedName (CurTok.Ident)) {
        /* R239-5: @YES, @NO, @true, @false: boxed literals */
        Error ("Objective-C's '@' literals are not supported yet");
    } else if (Tok == TOK_AT_NAME) {
        Error ("Unknown Objective-C directive '@%s'", CurTok.Ident);
    } else if (Tok == TOK_AT_INTERFACE || Tok == TOK_AT_IMPLEMENTATION || Tok == TOK_AT_CLASS ||
               Tok == TOK_AT_PROTOCOL) {
        /* oocc#186: built, at file scope only (in a function or a class's
        ** body, it is refused here); oocc#187: @protocol too
        */
        Error ("Objective-C's '@%s' is allowed only at file scope", KeyName (Tok));
    } else if (Tok == TOK_AT_OPTIONAL || Tok == TOK_AT_REQUIRED) {
        /* oocc#187: built, in a protocol only */
        Error ("Objective-C's '@%s' is allowed only in a '@protocol'", KeyName (Tok));
    } else {
        Error ("Objective-C's '@%s' is not supported yet", KeyName (Tok));
    }
    NextToken ();

    /* What it begins, skipped */
    switch (Tok) {

        case TOK_AT:
            /* @"...", @[...], @{...}, @(...), @42, @-1; R239-2: adjacent
            ** strings, @"a" @"b", one literal as in C
            */
            if (CurTok.Tok == TOK_SCONST || CurTok.Tok == TOK_WCSCONST) {
                NextToken ();
                while (CurTok.Tok == TOK_AT &&
                       (NextTok.Tok == TOK_SCONST || NextTok.Tok == TOK_WCSCONST)) {
                    NextToken ();
                    NextToken ();
                }
            } else if (CurTok.Tok == TOK_MINUS || CurTok.Tok == TOK_PLUS) {
                /* A signed number */
                NextToken ();
                if (CurTok.Tok != TOK_SEMI && CurTok.Tok != TOK_CEOF) {
                    NextToken ();
                }
            } else if (CurTok.Tok == TOK_LPAREN || CurTok.Tok == TOK_LBRACK || CurTok.Tok == TOK_LCURLY) {
                ObjCSkipBalanced ();
            } else if (CurTok.Tok != TOK_SEMI && CurTok.Tok != TOK_CEOF) {
                NextToken ();
            }
            break;

        case TOK_AT_INTERFACE:
        case TOK_AT_IMPLEMENTATION:
            ObjCSkipPast (TOK_AT_END);
            break;

        case TOK_AT_PROTOCOL:
            if (CurTok.Tok == TOK_LPAREN) {
                /* @protocol (P), an expression */
                ObjCSkipBalanced ();
            } else if (NextTok.Tok == TOK_SEMI || NextTok.Tok == TOK_COMMA) {
                /* @protocol P; or @protocol P, Q; */
                ObjCSkipPast (TOK_SEMI);
            } else {
                ObjCSkipPast (TOK_AT_END);
            }
            break;

        case TOK_AT_CLASS:
        case TOK_AT_COMPATIBILITY_ALIAS:
        case TOK_AT_PROPERTY:
        case TOK_AT_SYNTHESIZE:
        case TOK_AT_DYNAMIC:
        case TOK_AT_THROW:
            ObjCSkipPast (TOK_SEMI);
            break;

        case TOK_AT_SELECTOR:
        case TOK_AT_ENCODE:
        case TOK_AT_DEFS:
            ObjCSkipBalanced ();
            break;

        case TOK_AT_SYNCHRONIZED:
            ObjCSkipBalanced ();
            ObjCSkipBalanced ();
            break;

        case TOK_AT_AUTORELEASEPOOL:
            ObjCSkipBalanced ();
            break;

        case TOK_AT_TRY:
            /* @try { } @catch (...) { } ... @finally { } */
            ObjCSkipBalanced ();
            while (CurTok.Tok == TOK_AT_CATCH) {
                NextToken ();
                ObjCSkipBalanced ();
                ObjCSkipBalanced ();
            }
            if (CurTok.Tok == TOK_AT_FINALLY) {
                NextToken ();
                ObjCSkipBalanced ();
            }
            break;

        case TOK_AT_CATCH:
        case TOK_AT_FINALLY:
            /* Without its @try */
            if (CurTok.Tok == TOK_LPAREN) {
                ObjCSkipBalanced ();
            }
            ObjCSkipBalanced ();
            break;

        default:
            /* @end, @public and the rest: the keyword alone */
            break;
    }

    if (Where == OBJC_EXPR && E != 0) {
        ED_MakeConstAbsInt (E, 0);
    }
}
