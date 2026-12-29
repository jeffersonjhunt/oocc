/*****************************************************************************/
/*                                                                           */
/*                                fmtcheck.c                                 */
/*                                                                           */
/*      oocc: printf and scanf formats checked against their arguments       */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



/* oocc#120: a call's format, when it is a string literal, is read conversion
** by conversion, and each argument it formats is checked against what its
** conversion wants. Under oocc a long is pushed as 4 bytes and an int as 2,
** so "%i" given a long prints the wrong number, and every argument after it.
** The functions checked are those with __attribute__ ((format (printf, N,
** M))) or (scanf, N, M), and the printf and scanf families of the C library
** and conio, by name, when declared at file scope. The warning is "format",
** on by default.
*/



#include <string.h>

/* common */
#include "xmalloc.h"

/* cc65 */
#include "codegen.h"
#include "datatype.h"
#include "declattr.h"
#include "error.h"
#include "fmtcheck.h"
#include "funcdesc.h"
#include "litpool.h"
#include "symentry.h"
#include "symtab.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* What an argument must be */
enum {
    W_NONE,                     /* Not checked */
    W_INT,                      /* An integer of WantSize bytes, as promoted */
    W_DOUBLE,                   /* A floating-point value */
    W_STR,                      /* A pointer to char (or void) */
    W_PTR,                      /* Any pointer */
    W_IPTR,                     /* A pointer to an integer of WantSize bytes */
    W_CPTR,                     /* A pointer to char */
    W_FPTR,                     /* A pointer to a floating-point value */
    W_NPTR,                     /* %n's: a pointer to its size's integer type, by rank (NRank) */
};

/* The library's functions, checked by name */
typedef struct FmtFunc FmtFunc;
struct FmtFunc {
    const char* Name;
    unsigned    Kind;
    unsigned    FmtArg;
    unsigned    FirstArg;
};
static const FmtFunc FmtFuncs[] = {
    { "cprintf",    FMT_PRINTF, 1, 2 },
    { "cscanf",     FMT_SCANF,  1, 2 },
    { "fprintf",    FMT_PRINTF, 2, 3 },
    { "fscanf",     FMT_SCANF,  2, 3 },
    { "printf",     FMT_PRINTF, 1, 2 },
    { "scanf",      FMT_SCANF,  1, 2 },
    { "snprintf",   FMT_PRINTF, 3, 4 },
    { "sprintf",    FMT_PRINTF, 2, 3 },
    { "sscanf",     FMT_SCANF,  2, 3 },
};



/*****************************************************************************/
/*                             Helper functions                              */
/*****************************************************************************/



static void Want (FmtCheck* F, unsigned What, unsigned Size)
/* Add an argument the current conversion wants */
{
    if (F->Pending < sizeof (F->Want) / sizeof (F->Want[0])) {
        F->Want[F->Pending]     = What;
        F->WantSize[F->Pending] = Size;
        ++F->Pending;
    }
}



static unsigned IntSize (const char* Len)
/* The size an integer conversion's length modifier means, 0 if it isn't
** checked
*/
{
    if (strcmp (Len, "") == 0 || strcmp (Len, "h") == 0) {
        return SizeOf (type_int);
    } else if (strcmp (Len, "hh") == 0) {
        return SIZEOF_CHAR;
    } else if (strcmp (Len, "l") == 0) {
        return SizeOf (type_long);
    } else if (strcmp (Len, "ll") == 0 || strcmp (Len, "j") == 0) {
        /* oocc#216: long long, and intmax_t, which is long long (D2) */
        return 8;
    } else if (strcmp (Len, "z") == 0) {
        return SizeOf (type_size_t);
    } else if (strcmp (Len, "t") == 0) {
        return SizeOf (type_int);
    }
    /* L: oocc has no long double */
    return 0;
}



static unsigned NRank (const char* Len)
/* oocc#233: the integer type %n's length modifier writes, as a T_RANK_ (either
** sign: as gcc's -Wformat, the sign isn't checked): hh signed char, h short,
** none int, l long, ll long long, j intmax_t (long long), z size_t and t
** ptrdiff_t (each an int's rank under oocc); 0 if it isn't checked (L)
*/
{
    if (strcmp (Len, "hh") == 0) {
        return T_RANK_CHAR;
    } else if (strcmp (Len, "h") == 0) {
        return T_RANK_SHORT;
    } else if (strcmp (Len, "") == 0 || strcmp (Len, "z") == 0 || strcmp (Len, "t") == 0) {
        return T_RANK_INT;
    } else if (strcmp (Len, "l") == 0) {
        return T_RANK_LONG;
    } else if (strcmp (Len, "ll") == 0 || strcmp (Len, "j") == 0) {
        return T_RANK_LONGLONG;
    }
    return 0;
}



static int HasRank (const Type* T, unsigned Rank)
/* T is an integer type of that rank */
{
    switch (Rank) {
        case T_RANK_CHAR:     return IsRankChar (T);
        case T_RANK_SHORT:    return IsRankShort (T);
        case T_RANK_INT:      return IsRankInt (T);
        case T_RANK_LONG:     return IsRankLong (T);
        case T_RANK_LONGLONG: return IsRankLongLong (T);
        default:              return 0;
    }
}



static const char* RankName (unsigned Rank)
/* A rank's type, for a message */
{
    switch (Rank) {
        case T_RANK_CHAR:     return "'signed char'";
        case T_RANK_SHORT:    return "'short'";
        case T_RANK_INT:      return "'int'";
        case T_RANK_LONG:     return "'long'";
        case T_RANK_LONGLONG: return "'long long'";
        default:              return "an integer";
    }
}



static void ImportLL (const FmtCheck* F)
/* oocc#216 (review R216-2): a literal format with an ll or j conversion links
** printf's or scanf's 64-bit conversions, by the import the arguments' rule
** gives (expr.c, g_forceimport_ll), whatever its argument's type is: a
** long long's address passed as a void *, or a suppressed %*lld, which
** has none. On whether or not the format warning is.
*/
{
    const char* P = F->Fmt;

    while (*P != '\0') {
        if (*P++ != '%') {
            continue;
        }
        if (*P == '%') {
            ++P;
            continue;
        }
        /* Flags, width, precision, an argument's position, scanf's '*' */
        while (*P != '\0' && strchr ("-+ #0'*.$123456789", *P) != 0) {
            ++P;
        }
        if ((P[0] == 'l' && P[1] == 'l') || P[0] == 'j') {
            g_forceimport_ll (F->Kind == FMT_SCANF);
            P += P[0] == 'j' ? 1 : 2;
        } else if (F->Kind == FMT_SCANF && *P == '[') {
            /* A scan set: what is inside isn't a conversion */
            ++P;
            if (*P == '^') {
                ++P;
            }
            if (*P == ']') {
                ++P;
            }
            while (*P != '\0' && *P != ']') {
                ++P;
            }
        }
    }
}



static int NextConv (FmtCheck* F)
/* Read the next conversion that takes an argument into F; 0 at the end of the
** format, or at a conversion not known, after which nothing is checked
*/
{
    const char* P = F->Pos;

    F->Pending = 0;
    while (P != 0 && *P != '\0') {

        const char* Start;
        char        Len[3];
        unsigned    L = 0;
        int         Suppress = 0;
        unsigned    Size;
        char        C;

        if (*P++ != '%') {
            continue;
        }
        Start = P - 1;
        if (*P == '%') {
            ++P;
            continue;
        }

        if (F->Kind == FMT_PRINTF) {
            /* Flags, width and precision, each maybe an argument */
            while (*P != '\0' && strchr ("-+ #0'", *P) != 0) {
                ++P;
            }
            if (*P == '*') {
                Want (F, W_INT, SizeOf (type_int));
                ++P;
            }
            while (*P >= '0' && *P <= '9') {
                ++P;
            }
            if (*P == '.') {
                ++P;
                if (*P == '*') {
                    Want (F, W_INT, SizeOf (type_int));
                    ++P;
                }
                while (*P >= '0' && *P <= '9') {
                    ++P;
                }
            }
        } else {
            /* Assignment suppressed, and width */
            if (*P == '*') {
                Suppress = 1;
                ++P;
            }
            while (*P >= '0' && *P <= '9') {
                ++P;
            }
        }

        /* The length modifier */
        while (*P != '\0' && strchr ("hljztL", *P) != 0 && L < sizeof (Len) - 1) {
            Len[L++] = *P++;
        }
        Len[L] = '\0';
        Size = IntSize (Len);

        C = *P;
        if (C == '\0') {
            break;
        }
        ++P;

        if (F->Kind == FMT_PRINTF) {
            switch (C) {
                case 'd': case 'i': case 'o': case 'u': case 'x': case 'X':
                    Want (F, Size? W_INT : W_NONE, Size);
                    break;
                case 'c':
                    Want (F, W_INT, SizeOf (type_int));
                    break;
                case 's':
                    Want (F, L == 0? W_STR : W_NONE, 0);
                    break;
                case 'p':
                    Want (F, W_PTR, 0);
                    break;
                case 'n':
                    /* oocc#233: a pointer to the type the size writes */
                    Want (F, NRank (Len)? W_NPTR : W_NONE, NRank (Len));
                    break;
                case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': case 'a': case 'A':
                    Want (F, W_DOUBLE, 0);
                    break;
                default:
                    F->Pending = 0;
                    F->Pos = 0;
                    return 0;
            }
        } else {
            switch (C) {
                case 'd': case 'i': case 'o': case 'u': case 'x': case 'X':
                    Want (F, Size? W_IPTR : W_NONE, Size);
                    break;
                case 'n':
                    /* oocc#233: as printf's */
                    Want (F, NRank (Len)? W_NPTR : W_NONE, NRank (Len));
                    break;
                case 's': case 'c':
                    Want (F, L == 0? W_CPTR : W_NONE, 0);
                    break;
                case '[':
                    /* The scanset: a ']' first is one of its characters */
                    if (*P == '^') {
                        ++P;
                    }
                    if (*P == ']') {
                        ++P;
                    }
                    while (*P != '\0' && *P != ']') {
                        ++P;
                    }
                    if (*P == ']') {
                        ++P;
                    }
                    Want (F, L == 0? W_CPTR : W_NONE, 0);
                    break;
                case 'p':
                    Want (F, W_PTR, 0);
                    break;
                case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': case 'a': case 'A':
                    Want (F, W_FPTR, 0);
                    break;
                default:
                    F->Pending = 0;
                    F->Pos = 0;
                    return 0;
            }
            if (Suppress) {
                F->Pending = 0;
            }
        }

        if (F->Pending > 0) {
            unsigned N = (unsigned) (P - Start);
            if (N >= sizeof (F->Spec)) {
                N = sizeof (F->Spec) - 1;
            }
            memcpy (F->Spec, Start, N);
            F->Spec[N] = '\0';
            F->Pos = P;
            return 1;
        }
    }
    F->Pos = P;
    return 0;
}



static const char* IntName (unsigned Size)
/* An integer of Size bytes, for a message */
{
    switch (Size) {
        case 1:  return "an 8-bit 'char'";
        case 2:  return "a 16-bit 'int'";
        case 4:  return "a 32-bit 'long'";
        case 8:  return "a 64-bit 'long long'";
        default: return "an integer";
    }
}



static void Check (const FmtCheck* F, unsigned What, unsigned Size, unsigned N, const Type* T)
/* Warn if argument N, of type T as promoted, isn't what is wanted */
{
    int         Ok;
    const char* Expects;
    const char* PtrTo = "";

    switch (What) {
        case W_INT:
            if (Size == SIZEOF_CHAR) {
                /* oocc#219: hh's argument is promoted to int as it is passed,
                ** and converted back by the conversion (C11 7.21.6.1), so a
                ** char, a short or an int is right: only an integer wider
                ** than an int, or what isn't an integer, is wrong
                */
                Ok = IsClassInt (T) && SizeOf (T) == SizeOf (type_int);
                Expects = "a 'char' or a 16-bit 'int'";
            } else {
                Ok = IsClassInt (T) && SizeOf (T) == Size;
                Expects = IntName (Size);
            }
            break;
        case W_DOUBLE:
            Ok = IsClassFloat (T);
            Expects = "a floating-point value";
            break;
        case W_STR:
            Ok = IsClassPtr (T) && (IsRankChar (Indirect (T)) || IsTypeVoid (Indirect (T)));
            Expects = "a string ('char *')";
            break;
        case W_PTR:
            Ok = IsClassPtr (T);
            Expects = "a pointer";
            break;
        case W_IPTR:
            Ok = IsClassPtr (T) && IsClassInt (Indirect (T)) && SizeOf (Indirect (T)) == Size;
            PtrTo = "a pointer to ";
            Expects = IntName (Size);
            break;
        case W_CPTR:
            Ok = IsClassPtr (T) && IsRankChar (Indirect (T));
            Expects = "a pointer to 'char'";
            break;
        case W_FPTR:
            Ok = IsClassPtr (T) && IsClassFloat (Indirect (T));
            Expects = "a pointer to a floating-point value";
            break;
        case W_NPTR:
            Ok = IsClassPtr (T) && IsClassInt (Indirect (T)) && HasRank (Indirect (T), Size);
            PtrTo = "a pointer to ";
            Expects = RankName (Size);
            break;
        default:
            return;
    }
    if (!Ok) {
        Warning ("Format '%s' expects %s%s, but argument %u is '%s'",
                 F->Spec, PtrTo, Expects, N, GetFullTypeName (T));
    }
}



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



void FC_Init (FmtCheck* F, const ExprDesc* Func)
/* Start the check of a call to Func: one with the format attribute, or one of
** the printf and scanf families declared at file scope
*/
{
    const SymEntry* Sym = Func->Sym;
    const DeclAttr* A;

    F->FmtArg   = 0;
    F->FirstArg = 0;
    F->Fmt      = 0;
    F->Pos      = 0;
    F->Pending  = 0;
    F->Spec[0]  = '\0';
    F->Warn     = IS_Get (&WarnFormat);

    /* oocc#216: the format is read for its ll and j conversions (ImportLL)
    ** whether or not it is checked
    */
    if (Sym == 0 || !IsTypeFunc (Sym->Type)) {
        return;
    }

    A = SymGetAttr (Sym, atFormat);
    if (A != 0) {
        F->Kind     = A->FmtKind;
        F->FmtArg   = A->FmtArg;
        F->FirstArg = A->FirstArg;
    } else if (SymIsGlobal (Sym) && (GetFuncDesc (Sym->Type)->Flags & FD_VARIADIC) != 0) {
        unsigned I;
        for (I = 0; I < sizeof (FmtFuncs) / sizeof (FmtFuncs[0]); ++I) {
            if (strcmp (Sym->Name, FmtFuncs[I].Name) == 0) {
                F->Kind     = FmtFuncs[I].Kind;
                F->FmtArg   = FmtFuncs[I].FmtArg;
                F->FirstArg = FmtFuncs[I].FirstArg;
                break;
            }
        }
    }
}



void FC_Arg (FmtCheck* F, unsigned N, const ExprDesc* Arg)
/* Argument N (from 1) of the call, as it was parsed, before its conversion */
{
    if (F->FmtArg == 0) {
        return;
    }

    if (N == F->FmtArg) {
        /* The format: checked only if it is a string literal */
        if (ED_GetLoc (Arg) == E_LOC_LITERAL && Arg->IVal == 0 && Arg->V.LVal != 0 &&
            IsTypeArray (Arg->Type)) {
            unsigned Size = GetLiteralSize (Arg->V.LVal);
            F->Fmt = xmalloc (Size + 1);
            memcpy (F->Fmt, GetLiteralStr (Arg->V.LVal), Size);
            F->Fmt[Size] = '\0';
            F->Pos = F->Fmt;
            ImportLL (F);
            if (!F->Warn) {
                /* Read for its imports only */
                xfree (F->Fmt);
                F->Fmt    = 0;
                F->FmtArg = 0;
            }
        }
        return;
    }

    if (F->Fmt == 0 || F->FirstArg == 0 || N < F->FirstArg) {
        return;
    }

    /* The next argument the format wants (more than it wants aren't checked) */
    if (F->Pending == 0 && !NextConv (F)) {
        return;
    }
    {
        unsigned I = 0;
        unsigned What = F->Want[I];
        unsigned Size = F->WantSize[I];
        for (I = 1; I < F->Pending; ++I) {
            F->Want[I - 1]     = F->Want[I];
            F->WantSize[I - 1] = F->WantSize[I];
        }
        --F->Pending;
        Check (F, What, Size, N, StdConversion (Arg->Type));
    }
}



void FC_Done (FmtCheck* F)
/* The call's arguments are all seen: warn if the format wants more */
{
    if (F->Fmt != 0) {
        if (F->FirstArg != 0 && (F->Pending > 0 || NextConv (F))) {
            Warning ("Too few arguments for format '%s'", F->Spec);
        }
        xfree (F->Fmt);
        F->Fmt = 0;
    }
    F->FmtArg = 0;
}
