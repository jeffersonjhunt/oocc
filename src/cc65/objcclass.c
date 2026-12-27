/*****************************************************************************/
/*                                                                           */
/*                                objcclass.c                                */
/*                                                                           */
/*    oocc: Objective-C classes from source, and their records (#186)        */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



/* oocc#186 (the 2.0 plan's step D): @class, @interface and @implementation.
**
** A class is a struct type of the front end's own, tagged "@Name" (no C tag
** can be spelt so) and __far, and a typedef of its name, so that "Name *" is
** a far pointer in every model (spec/abi-65816.md 9.10). Its members are its
** superclass's, at their offsets, then its own instance variables; a root's
** begin with "Class isa". A method is a C function, "T m (Name *self, SEL
** _cmd, ...)" (a class method's self a Class), named for its class and
** selector, and an instance variable is reached in it by its bare name, as
** self->name. At the end of the file each class it implements gets its
** records, in assembly (spec/abi-65816.md section 14): its class and its
** metaclass in OBJC_CLASS, its method lists, its name and the list of the
** protocols it adopts in OBJC_CONST, its state in DATA; each class is marked
** for ld65's table of classes (.CONDES type 5), and the module imports the
** records' layout (__objc_abi_2) and the runtime's constructor's member
** (__objc_cattab, oocc#186 comment 8073), so that a program with classes links
** the runtime that links categories and sends +load.
**
** The names (spec/abi-65816.md section 14), each name mangled as a selector
** is ("_" written "__", ":" written "_C"): __OBJC_CLASS_Name, __OBJC_META_Name
** and __OBJC_STATE_Name; a method __i_Name_sel or __c_Name_sel (instance or
** class), whose C name has one "_" fewer; a protocol's record, which the
** front end doesn't write yet (step F), __OBJC_PROTOCOL_Name.
*/



#include <string.h>

/* common */
#include "coll.h"
#include "strbuf.h"
#include "xmalloc.h"

/* cc65 */
#include "codegen.h"
#include "datatype.h"
#include "declare.h"
#include "error.h"
#include "expr.h"
#include "funcdesc.h"
#include "lineinfo.h"
#include "function.h"
#include "global.h"
#include "objc.h"
#include "objcclass.h"
#include "scanner.h"
#include "segments.h"
#include "symentry.h"
#include "symtab.h"
#include "typeconv.h"
#include "stackptr.h"
#include "seqpoint.h"
#include "loadexpr.h"
#include "exprdesc.h"
#include "textseg.h"
#include "typecmp.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* A method this file defines */
typedef struct ObjCMethod ObjCMethod;
struct ObjCMethod {
    char*       Sel;            /* The selector */
    char*       CName;          /* Its function's C name */
};

/* A method a class's @interface declares, with its types */
typedef struct ObjCDecl ObjCDecl;
struct ObjCDecl {
    char*       Sel;            /* The selector */
    Type*       Ret;            /* Its result's type */
    Collection  PTypes;         /* Type*: its parameters' */
    int         Variadic;       /* It ends with ", ..." */
    LineInfo*   LI;             /* Where it is declared */
    struct ObjCClass* Owner;    /* oocc#117: the class that declares it */
    int         IsClass;        /* oocc#117: a class method */
};

/* A class */
typedef struct ObjCClass ObjCClass;
struct ObjCClass {
    char*       Name;
    ObjCClass*  Super;          /* 0 for a root */
    SymEntry*   Tag;            /* The struct tag, "@Name" */
    int         Declared;       /* Its @interface has been read */
    int         Implemented;    /* Its @implementation is in this file */
    Collection  Protos;         /* char*: the protocols it adopts */
    Collection  IDecls;         /* ObjCDecl*: its instance methods */
    Collection  CDecls;         /* ObjCDecl*: its class methods */
    Collection  IDefs;          /* ObjCMethod*: its instance methods here */
    Collection  CDefs;          /* ObjCMethod*: its class methods here */
};

/* Every class the file names */
static Collection Classes = STATIC_COLLECTION_INITIALIZER;

/* oocc#117: every method declaration, in the order the file gives them */
static Collection AllDecls = STATIC_COLLECTION_INITIALIZER;

/* The method being compiled: its class, and whether it is a class method */
static ObjCClass* MethodClass = 0;
static int        MethodIsClass = 0;



/*****************************************************************************/
/*                                  Helpers                                  */
/*****************************************************************************/



static void Mangle (StrBuf* B, const char* S)
/* Append S to B as an assembler name: "_" written "__", ":" written "_C" */
{
    for (; *S; ++S) {
        if (*S == '_') {
            SB_AppendStr (B, "__");
        } else if (*S == ':') {
            SB_AppendStr (B, "_C");
        } else {
            SB_AppendChar (B, *S);
        }
    }
}



static char* MangledName (const char* Prefix, const char* Name)
/* Prefix and Name mangled, xmalloc()'s */
{
    StrBuf B = AUTO_STRBUF_INITIALIZER;
    char*  R;
    SB_AppendStr (&B, Prefix);
    Mangle (&B, Name);
    SB_Terminate (&B);
    R = xstrdup (SB_GetConstBuf (&B));
    SB_Done (&B);
    return R;
}



static ObjCClass* FindClass (const char* Name)
/* The class Name, or 0 */
{
    unsigned I;
    for (I = 0; I < CollCount (&Classes); ++I) {
        ObjCClass* C = CollAt (&Classes, I);
        if (strcmp (C->Name, Name) == 0) {
            return C;
        }
    }
    return 0;
}



static const Type* ObjCType (const char* Name)
/* The type of <objc/objc.h>'s typedef Name (id, Class or SEL); if the file
** hasn't declared it, the same type, made here: a SEL is an unsigned short,
** an id a far pointer to struct objc_object, a Class a far pointer to a
** const struct objc_class (their tags declared, as <objc/objc.h> would)
*/
{
    static Type* Made[2];
    SymEntry*    Sym = FindSym (Name);
    unsigned     K;
    Type*        T;

    if (Sym != 0 && SymIsTypeDef (Sym)) {
        return Sym->Type;
    }
    if (strcmp (Name, "SEL") == 0) {
        return type_ushort;
    }
    K = strcmp (Name, "Class") == 0;
    if (Made[K] == 0) {
        T = TypeAlloc (3);
        T[0].C = T_PTR;
        T[1].C = T_STRUCT | T_QUAL_FARDATA | (K? T_QUAL_CONST : 0);
        SetESUTagSym (T + 1, AddStructSym (K? "objc_class" : "objc_object", SC_STRUCT, 0, 0, 0));
        T[2].C = T_END;
        Made[K] = T;
    }
    return Made[K];
}



static ObjCClass* NewClass (const char* Name)
/* A class named Name, its struct tag forward and its typedef declared */
{
    ObjCClass* C = xmalloc (sizeof (ObjCClass));
    StrBuf     Tag = AUTO_STRBUF_INITIALIZER;
    Type       T[2];

    C->Name        = xstrdup (Name);
    C->Super       = 0;
    C->Declared    = 0;
    C->Implemented = 0;
    InitCollection (&C->Protos);
    InitCollection (&C->IDecls);
    InitCollection (&C->CDecls);
    InitCollection (&C->IDefs);
    InitCollection (&C->CDefs);

    SB_AppendChar (&Tag, '@');
    SB_AppendStr (&Tag, Name);
    SB_Terminate (&Tag);
    C->Tag = AddStructSym (SB_GetConstBuf (&Tag), SC_STRUCT, 0, 0, 0);
    SB_Done (&Tag);

    /* "Name" is the class's type, __far: a pointer to it is 4 bytes */
    T[0].C = T_STRUCT | T_QUAL_FARDATA;
    SetESUTagSym (T, C->Tag);
    T[1].C = T_END;
    AddGlobalSym (Name, T, SC_TYPEDEF | SC_DEF);

    CollAppend (&Classes, C);
    return C;
}



static int InList (const Collection* L, const char* S)
/* True if the collection of strings L holds S */
{
    unsigned I;
    for (I = 0; I < CollCount (L); ++I) {
        if (strcmp (CollConstAt (L, I), S) == 0) {
            return 1;
        }
    }
    return 0;
}



static int IsObjCTag (const SymEntry* Tag)
/* True if Tag is a class's, or <objc/objc.h>'s object or class struct's */
{
    return Tag != 0 && (Tag->Name[0] == '@' || strcmp (Tag->Name, "objc_object") == 0 ||
                        strcmp (Tag->Name, "objc_class") == 0);
}



/*****************************************************************************/
/*                               Declarations                                */
/*****************************************************************************/



static void ParseIvars (unsigned* Size)
/* CurTok is '{': the instance variables, added to the struct level, after
** *Size bytes, which grows by theirs
*/
{
    NextToken ();
    while (CurTok.Tok != TOK_RCURLY && CurTok.Tok != TOK_CEOF) {

        DeclSpec Spec;

        /* The visibility keywords: every instance variable is reached alike */
        if (CurTok.Tok == TOK_AT_PUBLIC || CurTok.Tok == TOK_AT_PRIVATE ||
            CurTok.Tok == TOK_AT_PROTECTED || CurTok.Tok == TOK_AT_PACKAGE ||
            CurTok.Tok == TOK_SEMI) {
            NextToken ();
            continue;
        }

        ParseDeclSpec (&Spec, TS_DEFAULT_TYPE_NONE, SC_NONE);
        if ((Spec.Flags & DS_TYPE_MASK) == DS_NONE) {
            Error ("Instance variable declaration expected");
            SmartErrorSkip (0);
            continue;
        }

        while (1) {
            Declarator Decl;
            if (ParseDecl (&Spec, &Decl, DM_IDENT_OR_EMPTY) <= 0) {
                break;
            }
            if (CurTok.Tok == TOK_COLON) {
                Error ("An instance variable can't be a bit-field");
                SmartErrorSkip (0);
                break;
            }
            if (Decl.Ident[0] == '\0') {
                Error ("Instance variable name expected");
            } else if (IsIncompleteType (Decl.Type)) {
                Error ("Instance variable '%s' has incomplete type '%s'", Decl.Ident,
                       GetFullTypeName (Decl.Type));
            } else {
                AddLocalSym (Decl.Ident, Decl.Type, SC_STRUCTFIELD, *Size);
                *Size += SizeOf (Decl.Type);
            }
            if (CurTok.Tok != TOK_COMMA) {
                break;
            }
            NextToken ();
        }
        ConsumeSemi ();
    }
    ConsumeRCurly ();
}



static ObjCDecl* FindDecl (const Collection* L, const char* Sel)
/* The declaration of Sel in the list L, or 0 */
{
    unsigned I;
    for (I = 0; I < CollCount (L); ++I) {
        ObjCDecl* D = CollAt ((Collection*) L, I);
        if (strcmp (D->Sel, Sel) == 0) {
            return D;
        }
    }
    return 0;
}



static ObjCDecl* FindMethodDecl (const ObjCClass* C, int IsClass, const char* Sel)
/* The declaration of a method Sel (a class method if IsClass) in the
** @interface of C or of a superclass of it, the nearest; or 0
*/
{
    for (; C != 0; C = C->Super) {
        ObjCDecl* D = FindDecl (IsClass? &C->CDecls : &C->IDecls, Sel);
        if (D != 0) {
            return D;
        }
    }
    return 0;
}



static int SameTypes (const ObjCDecl* D, const Type* Ret, const Collection* PTypes, int Variadic)
/* True if a method's definition, its result Ret, its parameters' PTypes and
** Variadic, has the types its declaration D gives
*/
{
    unsigned I;
    if (TypeCmp (D->Ret, Ret).C < TC_EQUAL || CollCount (&D->PTypes) != CollCount (PTypes) ||
        D->Variadic != Variadic) {
        return 0;
    }
    for (I = 0; I < CollCount (PTypes); ++I) {
        if (TypeCmp (CollConstAt (&D->PTypes, I), CollConstAt (PTypes, I)).C < TC_EQUAL) {
            return 0;
        }
    }
    return 1;
}



static void SkipMethod (void)
/* After an error in a method: skip to its body or its ';', and past it */
{
    while (CurTok.Tok != TOK_LCURLY && CurTok.Tok != TOK_SEMI && CurTok.Tok != TOK_AT_END &&
           CurTok.Tok != TOK_CEOF) {
        if (CurTok.Tok == TOK_LPAREN || CurTok.Tok == TOK_LBRACK) {
            ObjCSkipBalanced ();
        } else {
            NextToken ();
        }
    }
    if (CurTok.Tok == TOK_LCURLY) {
        ObjCSkipBalanced ();
    } else if (CurTok.Tok == TOK_SEMI) {
        NextToken ();
    }
}



static void ParseMethod (ObjCClass* C, int Define)
/* CurTok is '-' or '+': a method's declaration (Define 0, in an @interface) or
** definition (in an @implementation), with its body
*/
{
    int        IsClass = (CurTok.Tok == TOK_PLUS);
    Type       Ret[MAXTYPELEN];
    StrBuf     Sel = AUTO_STRBUF_INITIALIZER;
    Collection PTypes = STATIC_COLLECTION_INITIALIZER;
    Collection PNames = STATIC_COLLECTION_INITIALIZER;
    int        Variadic = 0;
    unsigned   I;
    char       What = IsClass? '+' : '-';

    NextToken ();

    /* The result's type, id if none is given */
    if (CurTok.Tok == TOK_LPAREN) {
        ParseType (Ret);
    } else {
        TypeCopy (Ret, ObjCType ("id"));
    }

    /* The selector, with its parameters */
    if (CurTok.Tok == TOK_IDENT && NextTok.Tok != TOK_COLON) {
        SB_AppendStr (&Sel, CurTok.Ident);
        NextToken ();
    } else {
        while ((CurTok.Tok == TOK_IDENT && NextTok.Tok == TOK_COLON) || CurTok.Tok == TOK_COLON) {
            Type PT[MAXTYPELEN];
            if (CurTok.Tok == TOK_IDENT) {
                SB_AppendStr (&Sel, CurTok.Ident);
                NextToken ();
            }
            SB_AppendChar (&Sel, ':');
            NextToken ();
            if (CurTok.Tok == TOK_LPAREN) {
                ParseType (PT);
            } else {
                TypeCopy (PT, ObjCType ("id"));
            }
            if (CurTok.Tok != TOK_IDENT) {
                Error ("Parameter name expected");
                break;
            }
            CollAppend (&PTypes, TypeDup (PT));
            CollAppend (&PNames, xstrdup (CurTok.Ident));
            NextToken ();
        }
        if (CurTok.Tok == TOK_COMMA && NextTok.Tok == TOK_ELLIPSIS) {
            NextToken ();
            NextToken ();
            Variadic = 1;
        }
    }
    SB_Terminate (&Sel);

    if (SB_GetLen (&Sel) == 0) {
        Error ("Method selector expected");
        SkipMethod ();
        goto Done;
    }

    if (!Define) {

        /* A declaration, with its types; declared again, the same types */
        Collection* L = IsClass? &C->CDecls : &C->IDecls;
        ObjCDecl*   D = FindDecl (L, SB_GetConstBuf (&Sel));
        if (D != 0) {
            if (!SameTypes (D, Ret, &PTypes, Variadic)) {
                Error ("Conflicting types for the method '%c%s'", What, SB_GetConstBuf (&Sel));
            }
        } else {
            D = xmalloc (sizeof (ObjCDecl));
            D->Sel = xstrdup (SB_GetConstBuf (&Sel));
            D->Ret = TypeDup (Ret);
            InitCollection (&D->PTypes);
            for (I = 0; I < CollCount (&PTypes); ++I) {
                CollAppend (&D->PTypes, CollAt (&PTypes, I));
            }
            CollDeleteAll (&PTypes);
            D->Variadic = Variadic;
            D->LI = UseLineInfo (GetDiagnosticLI ());
            D->Owner = C;
            D->IsClass = IsClass;
            CollAppend (L, D);
            CollAppend (&AllDecls, D);
        }
        ConsumeSemi ();

    } else {

        /* A definition: a C function of its own */
        FuncDesc*   F;
        SymEntry*   Sym;
        SymEntry*   P;
        Type        FT[MAXTYPELEN];
        Type        SelfT[3];
        ObjCMethod* M;
        Collection* Defs = IsClass? &C->CDefs : &C->IDefs;
        StrBuf      CName = AUTO_STRBUF_INITIALIZER;
        const Type* CmdT;
        ObjCDecl*   D;

        if (CurTok.Tok == TOK_SEMI) {
            NextToken ();
        }
        if (CurTok.Tok != TOK_LCURLY) {
            Error ("'{' expected for the method '%c%s'", What, SB_GetConstBuf (&Sel));
            SkipMethod ();
            goto Done;
        }

        /* Declared by its class's @interface or a superclass's (an override
        ** needs no declaration of its own), with the same types
        */
        D = FindMethodDecl (C, IsClass, SB_GetConstBuf (&Sel));
        if (D == 0) {
            Error ("Method '%c%s' is not declared in the @interface of '%s' or of a superclass", What,
                   SB_GetConstBuf (&Sel), C->Name);
        } else if (!SameTypes (D, Ret, &PTypes, Variadic)) {
            Error ("Conflicting types for the method '%c%s', declared otherwise in an @interface", What,
                   SB_GetConstBuf (&Sel));
        }
        for (I = 0; I < CollCount (Defs); ++I) {
            M = CollAt (Defs, I);
            if (strcmp (M->Sel, SB_GetConstBuf (&Sel)) == 0) {
                Error ("Method '%c%s' is already defined", What, SB_GetConstBuf (&Sel));
                break;
            }
        }

        /* self: the class's object (a far pointer to its struct), or a class
        ** (the types made at file scope, before the function's)
        */
        CmdT = ObjCType ("SEL");
        if (IsClass) {
            TypeCopy (SelfT, ObjCType ("Class"));
        } else {
            SelfT[0].C = T_PTR;
            SelfT[1].C = T_STRUCT | T_QUAL_FARDATA;
            SetESUTagSym (SelfT + 1, C->Tag);
            SelfT[2].C = T_END;
        }

        /* The parameters: self, _cmd, then the method's own */
        F = NewFuncDesc ();
        EnterFunctionLevel ();
        PushLexicalLevel (LEX_LEVEL_PARAM_LIST);
        P = AddLocalSym ("self", SelfT, SC_AUTO | SC_PARAM | SC_DEF, 0);
        P->Flags |= SC_REF;
        P = AddLocalSym ("_cmd", CmdT, SC_AUTO | SC_PARAM | SC_DEF, 0);
        P->Flags |= SC_REF;
        F->ParamCount = 2;
        for (I = 0; I < CollCount (&PTypes); ++I) {
            AddLocalSym (CollAt (&PNames, I), PtrConversion (CollAt (&PTypes, I)),
                         SC_AUTO | SC_PARAM | SC_DEF, 0);
            ++F->ParamCount;
        }
        if (Variadic) {
            F->Flags |= FD_VARIADIC;
        }
        PopLexicalLevel ();
        F->LastParam = GetSymTab ()->SymTail;
        RememberFunctionLevel (F);
        F->Flags |= FD_INCOMPLETE_PARAM;

        /* The function, under its C name (an assembler name with one "_"
        ** fewer): _i_Name_sel or _c_Name_sel
        */
        FT[0].C = T_FUNC;
        FT[0].A.F = F;
        TypeCopy (FT + 1, Ret);
        SB_AppendStr (&CName, IsClass? "_c_" : "_i_");
        Mangle (&CName, C->Name);
        SB_AppendChar (&CName, '_');
        Mangle (&CName, SB_GetConstBuf (&Sel));
        SB_Terminate (&CName);
        Sym = AddGlobalSym (SB_GetConstBuf (&CName), FT, SC_FUNC | SC_DEF);

        M = xmalloc (sizeof (ObjCMethod));
        M->Sel = xstrdup (SB_GetConstBuf (&Sel));
        M->CName = xstrdup (SB_GetConstBuf (&CName));
        CollAppend (Defs, M);
        SB_Done (&CName);

        /* Its body */
        MethodClass = C;
        MethodIsClass = IsClass;
        NewFunc (Sym, F);
        CheckDeferredOpAllDone ();
        MethodClass = 0;
    }

Done:
    SB_Done (&Sel);
    for (I = 0; I < CollCount (&PNames); ++I) {
        xfree (CollAt (&PNames, I));
    }
    DoneCollection (&PNames);
    DoneCollection (&PTypes);
}



static void ParseClassList (void)
/* @class A, B; */
{
    NextToken ();
    while (CurTok.Tok == TOK_IDENT) {
        if (FindClass (CurTok.Ident) == 0) {
            NewClass (CurTok.Ident);
        }
        NextToken ();
        if (CurTok.Tok != TOK_COMMA) {
            break;
        }
        NextToken ();
    }
    ConsumeSemi ();
}



static void ParseBody (ObjCClass* C, int Define)
/* The methods of an @interface or an @implementation, to its @end */
{
    while (CurTok.Tok != TOK_AT_END && CurTok.Tok != TOK_CEOF) {
        if (CurTok.Tok == TOK_MINUS || CurTok.Tok == TOK_PLUS) {
            ParseMethod (C, Define);
        } else if (CurTok.Tok == TOK_SEMI) {
            NextToken ();
        } else if (TokIsObjC (&CurTok)) {
            /* @property and the rest: refused, as at file scope */
            ObjCRefuse (OBJC_DECL, 0);
        } else {
            /* One error, then on to the next method or the @end: C's
            ** declarations in a class's body aren't supported yet
            */
            token_t Prev = TOK_INVALID;
            Error (Define? "Method definition or '@end' expected (C declarations in an @implementation are not "
                           "supported yet)" :
                           "Method declaration or '@end' expected (C declarations in an @interface are not "
                           "supported yet)");
            while (CurTok.Tok != TOK_AT_END && CurTok.Tok != TOK_CEOF &&
                   !((CurTok.Tok == TOK_MINUS || CurTok.Tok == TOK_PLUS) &&
                     (Prev == TOK_SEMI || Prev == TOK_RCURLY))) {
                if (CurTok.Tok == TOK_LPAREN || CurTok.Tok == TOK_LBRACK || CurTok.Tok == TOK_LCURLY) {
                    ObjCSkipBalanced ();
                    Prev = TOK_RCURLY;
                } else {
                    Prev = CurTok.Tok;
                    NextToken ();
                }
            }
        }
    }
    if (CurTok.Tok == TOK_AT_END) {
        NextToken ();
    } else {
        Error ("'@end' expected for '%s'", C->Name);
    }
}



static void ParseInterface (void)
/* @interface Name [: Super] [<P, ...>] [{ ivars }] methods @end */
{
    ObjCClass* C;
    ObjCClass* S = 0;
    unsigned   Size;
    SymTable*  FieldTab;

    NextToken ();
    if (CurTok.Tok != TOK_IDENT) {
        Error ("Class name expected after '@interface'");
        ObjCSkipPast (TOK_AT_END);
        return;
    }
    if (NextTok.Tok == TOK_LPAREN) {
        Error ("Objective-C categories are not supported yet");
        ObjCSkipPast (TOK_AT_END);
        return;
    }
    C = FindClass (CurTok.Ident);
    if (C == 0) {
        C = NewClass (CurTok.Ident);
    } else if (C->Declared) {
        Error ("Class '%s' is already declared", C->Name);
        ObjCSkipPast (TOK_AT_END);
        return;
    }
    NextToken ();

    /* Its superclass, which must be declared already: its layout is needed */
    if (CurTok.Tok == TOK_COLON) {
        NextToken ();
        if (CurTok.Tok != TOK_IDENT) {
            Error ("Superclass name expected");
        } else {
            S = FindClass (CurTok.Ident);
            if (S == 0 || !S->Declared) {
                Error ("Cannot find the @interface of the superclass '%s'", CurTok.Ident);
                S = 0;
            } else if (S == C) {
                Error ("Class '%s' can't be its own superclass", C->Name);
                S = 0;
            }
            NextToken ();
        }
    }
    C->Super = S;

    /* The protocols it adopts */
    if (CurTok.Tok == TOK_LT) {
        NextToken ();
        while (CurTok.Tok == TOK_IDENT) {
            if (!InList (&C->Protos, CurTok.Ident)) {
                CollAppend (&C->Protos, xstrdup (CurTok.Ident));
            }
            NextToken ();
            if (CurTok.Tok != TOK_COMMA) {
                break;
            }
            NextToken ();
        }
        if (CurTok.Tok == TOK_GT) {
            NextToken ();
        } else {
            Error ("'>' expected");
        }
    }

    /* Its layout: its superclass's members (a root's isa), then its own */
    EnterStructLevel ();
    if (S != 0) {
        const SymEntry* E;
        for (E = S->Tag->V.S.SymTab->SymHead; E != 0; E = E->NextSym) {
            AddLocalSym (E->Name, E->Type, SC_STRUCTFIELD, E->V.Offs);
        }
        Size = S->Tag->V.S.Size;
    } else {
        AddLocalSym ("isa", ObjCType ("Class"), SC_STRUCTFIELD, 0);
        Size = SizeOf (ObjCType ("Class"));
    }
    if (CurTok.Tok == TOK_LCURLY) {
        ParseIvars (&Size);
    }
    FieldTab = GetFieldSymTab ();
    LeaveStructLevel ();
    AddStructSym (C->Tag->Name, SC_STRUCT | SC_DEF, Size, FieldTab, 0);
    C->Declared = 1;

    /* Its methods */
    ParseBody (C, 0);
}



static void ParseImplementation (void)
/* @implementation Name [: Super] methods @end */
{
    ObjCClass* C;
    unsigned   I, J;

    NextToken ();
    if (CurTok.Tok != TOK_IDENT) {
        Error ("Class name expected after '@implementation'");
        ObjCSkipPast (TOK_AT_END);
        return;
    }
    if (NextTok.Tok == TOK_LPAREN) {
        Error ("Objective-C categories are not supported yet");
        ObjCSkipPast (TOK_AT_END);
        return;
    }
    C = FindClass (CurTok.Ident);
    if (C == 0 || !C->Declared) {
        Error ("Cannot find the @interface of the class '%s'", CurTok.Ident);
        ObjCSkipPast (TOK_AT_END);
        return;
    }
    if (C->Implemented) {
        Error ("Class '%s' is already implemented", C->Name);
        ObjCSkipPast (TOK_AT_END);
        return;
    }
    NextToken ();
    if (CurTok.Tok == TOK_COLON) {
        NextToken ();
        if (CurTok.Tok == TOK_IDENT) {
            if (C->Super == 0 || strcmp (C->Super->Name, CurTok.Ident) != 0) {
                Error ("Superclass '%s' isn't the one the @interface of '%s' names", CurTok.Ident, C->Name);
            }
            NextToken ();
        }
    }
    if (CurTok.Tok == TOK_LCURLY) {
        Error ("Instance variables belong in the @interface of '%s'", C->Name);
        ObjCSkipPast (TOK_RCURLY);
    }
    C->Implemented = 1;
    ParseBody (C, 1);

    /* A method its @interface declares and it doesn't define */
    for (I = 0; I < 2; ++I) {
        const Collection* Decls = I? &C->CDecls : &C->IDecls;
        const Collection* Defs = I? &C->CDefs : &C->IDefs;
        for (J = 0; J < CollCount (Decls); ++J) {
            const ObjCDecl* D = CollConstAt (Decls, J);
            unsigned K;
            for (K = 0; K < CollCount (Defs); ++K) {
                if (strcmp (((const ObjCMethod*) CollConstAt (Defs, K))->Sel, D->Sel) == 0) {
                    break;
                }
            }
            if (K == CollCount (Defs)) {
                LIWarning (EC_PARSER, D->LI, "Method '%c%s' is declared in the @interface of '%s' but not defined",
                           I? '+' : '-', D->Sel, C->Name);
            }
        }
    }
}



void ObjCDeclaration (void)
/* At file scope, CurTok is @interface, @implementation or @class: parse it */
{
    switch (CurTok.Tok) {
        case TOK_AT_INTERFACE:          ParseInterface ();          break;
        case TOK_AT_IMPLEMENTATION:     ParseImplementation ();     break;
        case TOK_AT_CLASS:              ParseClassList ();          break;
        default:                        ObjCRefuse (OBJC_DECL, 0);  break;
    }
}



/*****************************************************************************/
/*                               Expressions                                 */
/*****************************************************************************/



int ObjCIvarAhead (const char* Name)
/* True if Name, in an instance method's body, is an instance variable of the
** method's class and no local or parameter of that name hides it
*/
{
    SymEntry*       Sym;
    const SymEntry* E;

    if (MethodClass == 0 || MethodIsClass) {
        return 0;
    }
    Sym = FindSym (Name);
    if (Sym != 0 && !SymIsGlobal (Sym)) {
        return 0;
    }
    for (E = MethodClass->Tag->V.S.SymTab->SymHead; E != 0; E = E->NextSym) {
        if (strcmp (E->Name, Name) == 0) {
            return 1;
        }
    }
    return 0;
}



int ObjCPtrConvertible (const Type* To, const Type* From)
/* True if, in Objective-C, a pointer of type From converts to To without a
** cast: id and Class to and from any object pointer, and a class's to its
** superclass's
*/
{
    const SymEntry* T;
    const SymEntry* F;

    if (!ObjC || !IsTypePtr (To) || !IsTypePtr (From) ||
        !IsClassStruct (To + 1) || !IsClassStruct (From + 1)) {
        return 0;
    }
    T = GetESUTagSym (To + 1);
    F = GetESUTagSym (From + 1);
    if (!IsObjCTag (T) || !IsObjCTag (F)) {
        return 0;
    }
    if (T->Name[0] != '@' || F->Name[0] != '@') {
        /* id or Class on either side */
        return 1;
    } else {
        /* A class's object to its own class's, or a superclass's */
        ObjCClass* C = FindClass (F->Name + 1);
        while (C != 0) {
            if (strcmp (C->Name, T->Name + 1) == 0) {
                return 1;
            }
            C = C->Super;
        }
        return 0;
    }
}



int ObjCPtrQualDropOk (const Type* To, const Type* From)
/* True if, in Objective-C, the pointer From converts to To without a cast
** though it drops a qualifier: a Class (whose class is const) to an object
** pointer; a class pointer that drops const is warned of, as C's are
*/
{
    const SymEntry* F;
    if (!ObjCPtrConvertible (To, From)) {
        return 0;
    }
    F = GetESUTagSym (From + 1);
    return strcmp (F->Name, "objc_class") == 0;
}



/*****************************************************************************/
/*                         Message sends (oocc#117)                          */
/*****************************************************************************/



/* oocc#117 (the 2.0 plan's step E, the design on the oocs wiki page "oocc
** message send (117)"): [recv sel:arg ...] is a C call to one of the
** messenger's entries (spec/abi-65816.md section 14), its prototype the
** method's, "T (id self, SEL _cmd, P1, P2, ...)". The frame is made first,
** its size known at the end, as a variadic call's is (g_argframe_begin):
** the receiver is evaluated first, into the slot nearest S, then the
** arguments left to right, each once, into theirs; _cmd, a constant, goes
** into its slot last. Each argument is converted to the type its parameter
** has in the first declaration whose selector begins with the keywords read
** so far (the whole selector is known only at the ']'); the declaration the
** whole selector names must agree. Then self is pulled into A and X and the
** JSL made, or for a result by a hidden address or a variadic method the
** _stk entry, self left on the stack. [super m] loads Y with the low word of
** the superclass's record (a class method's: its metaclass's).
*/



static const char* EntryName (int Super, int Stk)
/* The messenger's entry, as g_call names it (one '_' fewer) */
{
    if (Super) {
        return Stk? "_objc_msgSendSuper_stk" : "_objc_msgSendSuper";
    }
    return Stk? "_objc_msgSend_stk" : "_objc_msgSend";
}



static int SelMatches (const ObjCDecl* D, const char* Sel, int Prefix)
/* True if D's selector is Sel, or if Prefix, begins with it */
{
    return Prefix? strncmp (D->Sel, Sel, strlen (Sel)) == 0 : strcmp (D->Sel, Sel) == 0;
}



static const ObjCDecl* LookupInClass (const ObjCClass* C, int IsClass, const char* Sel, int Prefix)
/* The nearest declaration of Sel (or of a selector beginning with it) in the
** @interface of C or a superclass's, a class method's if IsClass; or 0
*/
{
    unsigned I;
    for (; C != 0; C = C->Super) {
        const Collection* L = IsClass? &C->CDecls : &C->IDecls;
        for (I = 0; I < CollCount (L); ++I) {
            const ObjCDecl* D = CollConstAt (L, I);
            if (SelMatches (D, Sel, Prefix)) {
                return D;
            }
        }
    }
    return 0;
}



static const ObjCDecl* LookupAny (const char* Sel, int Prefix)
/* The first declaration of Sel (or of a selector beginning with it) in the
** file, of any class, instance or class method; or 0
*/
{
    unsigned I;
    for (I = 0; I < CollCount (&AllDecls); ++I) {
        const ObjCDecl* D = CollConstAt (&AllDecls, I);
        if (SelMatches (D, Sel, Prefix)) {
            return D;
        }
    }
    return 0;
}



static const ObjCDecl* LookupSend (const ObjCClass* C, int IsClass, const char* Sel, int Prefix)
/* The declaration a send of Sel takes its types from: for a receiver of a
** class's type, or a class, the class's (or a superclass's); else, or if it
** has none, the file's first
*/
{
    const ObjCDecl* D = C? LookupInClass (C, IsClass, Sel, Prefix) : 0;
    return D? D : LookupAny (Sel, Prefix);
}



static const Type* MadeType (const char* Name)
/* <objc/objc.h>'s id, Class or SEL, as ObjCType gives it */
{
    return ObjCType (Name);
}



static void SelExpr (ExprDesc* E, const char* Sel)
/* E is the selector Sel, a constant: the address of ld65's __sel_ symbol
** (the selector's number), of type SEL
*/
{
    E->Flags = E_LOC_GLOBAL | E_RTYPE_RVAL | E_ADDRESS_OF;
    E->Name  = (uintptr_t) MangledName ("_sel_", Sel);
    E->IVal  = 0;
    E->Sym   = 0;
    E->Type  = MadeType ("SEL");
}



static void LocalExpr (ExprDesc* E, SymEntry* Sym)
/* E is the local (a parameter) Sym, as Primary makes it */
{
    Sym->Flags |= SC_REF;
    ++Sym->Reads;
    E->Sym   = Sym;
    E->Type  = Sym->Type;
    E->Flags = (E->Flags & E_MASK_KEEP_SUBEXPR) | E_LOC_STACK | E_RTYPE_LVAL;
    E->IVal  = Sym->V.Offs;
}



static void PutArg (ExprDesc* A, const Type* T, int Declared, unsigned* FrameSize)
/* The argument A, converted to T, into the frame at *FrameSize, which grows
** by its slot (as a variadic call's, FunctionArgListOpen); if Declared (T a
** declaration's parameter), a struct or union of 1, 2 or 4 bytes in its slot,
** as a prototyped call's (FunctionArgList, R243-3)
*/
{
    CGFlags Flags;
    TypeConversion (A, T);
    if (IsPassByRefType (A->Type)) {
        LoadStructAddr (A);
        g_argframe_copy (CG_FarFlag (A->Type), SizeOf (A->Type), *FrameSize);
    } else {
        if ((IsClassStruct (A->Type) && !Declared) || (SizeOf (A->Type) > 4 && !IsRankLongLong (A->Type)) ||
            SizeOf (A->Type) == 3) {
            g_todo ("an argument of this type");
        }
        LoadExpr (CF_NONE, A);
        Flags = CG_TypeOf (A->Type);
        if ((Flags & CF_TYPEMASK) == CF_CHAR) {
            Flags = (Flags & ~CF_TYPEMASK) | CF_INT;
        }
        g_argframe_put (Flags, *FrameSize);
    }
    *FrameSize += ArgSlot (A->Type);
}



static int ObjectPtr (const Type* T)
/* True if T is an object's pointer: id, Class, or a class's (Name *) */
{
    return IsTypePtr (T) && IsClassStruct (T + 1) && IsObjCTag (GetESUTagSym (T + 1));
}



static int SameSendType (const Type* A, const Type* B)
/* True if a send passes or returns A and B the same way: the same type, or
** two objects' pointers, all far pointers (R243-5: a covariant override's
** result, -(id) init and -(Sub *) init)
*/
{
    return TypeCmp (A, B).C >= TC_EQUAL || (ObjectPtr (A) && ObjectPtr (B));
}



static void SkipMessage (void)
/* After an error in a message: on to its ']' */
{
    while (CurTok.Tok != TOK_RBRACK && CurTok.Tok != TOK_SEMI && CurTok.Tok != TOK_RCURLY &&
           CurTok.Tok != TOK_CEOF) {
        if (CurTok.Tok == TOK_LPAREN || CurTok.Tok == TOK_LBRACK || CurTok.Tok == TOK_LCURLY) {
            ObjCSkipBalanced ();
        } else {
            NextToken ();
        }
    }
    if (CurTok.Tok == TOK_RBRACK) {
        NextToken ();
    }
}



static ObjCClass* ClassNamed (const char* Name)
/* The class Name, if Name is a class's name in scope (its typedef, not hidden
** by a variable); or 0
*/
{
    SymEntry*  Sym = FindSym (Name);
    ObjCClass* C = FindClass (Name);
    if (C == 0 || Sym == 0 || !SymIsTypeDef (Sym) || !IsClassStruct (Sym->Type) ||
        GetESUTagSym (Sym->Type) != C->Tag) {
        return 0;
    }
    return C;
}



static int FromInit;     /* R243-7: ObjCMessageAhead took a '[' and a name for a message */



int ObjCMessageAhead (void)
/* True if CurTok, a '[' at the start of an initializer's element, begins a
** message expression rather than a designator, by the token after it (the
** scanner sees no further): a '[' (a nested send), or a name that is a
** variable, a parameter, a function, a class, self or super, none of which
** can be a designator's constant index
*/
{
    SymEntry* Sym;
    if (!ObjC || CurTok.Tok != TOK_LBRACK) {
        return 0;
    }
    FromInit = 0;
    if (NextTok.Tok == TOK_LBRACK) {
        return 1;
    }
    if (NextTok.Tok != TOK_IDENT) {
        return 0;
    }
    if (strcmp (NextTok.Ident, "super") == 0 || FindClass (NextTok.Ident) != 0) {
        return 1;
    }
    Sym = FindSym (NextTok.Ident);
    FromInit = Sym != 0 && (Sym->Flags & SC_CONST) != SC_CONST && !SymIsTypeDef (Sym);
    return FromInit;
}



void ObjCMessage (ExprDesc* E)
/* CurTok is a message's '[': the send, its result in E */
{
    ExprDesc        R;
    ObjCClass*      Cls = 0;        /* the class whose declarations type it */
    int             IsClass = 0;    /* its class methods' */
    ObjCClass*      SuperOf = 0;    /* [super m]: the method's class */
    int             Typed = 0;      /* the receiver is of a class's type, or a class */
    StrBuf          Sel = AUTO_STRBUF_INITIALIZER;
    Collection      Used = STATIC_COLLECTION_INITIALIZER;   /* each argument's type, 0 if promoted */
    Collection      UsedBy = STATIC_COLLECTION_INITIALIZER; /* the declaration that gave it */
    unsigned        FrameSize = 0;
    int             InInit = FromInit;  /* begun in an initializer, a name after the '[' */
    int             Bad = 0;            /* R243-7: taken for a designator, said */
    unsigned        Count = 0;
    int             Extra = 0;      /* the arguments after ", " */
    const ObjCDecl* D;
    const Type*     Ret;
    int             Hidden, Variadic, Stk;
    int             RetTmp = -1;
    unsigned        I;
    char            What;
    int             Missed;         /* a class-typed receiver's interface lacks it */

    FromInit = 0;
    NextToken ();
    g_argframe_begin ();

    /* The receiver, first, into the slot nearest S */
    ED_Init (&R);
    R.Flags |= E->Flags & E_MASK_KEEP_SUBEXPR;
    if (CurTok.Tok == TOK_IDENT && strcmp (CurTok.Ident, "super") == 0 && FindSym ("super") == 0) {
        SymEntry* Self = FindSym ("self");
        if (MethodClass == 0 || Self == 0) {
            Error ("'super' is used only in a method");
        } else if (MethodClass->Super == 0) {
            Error ("'super' in a method of '%s', which has no superclass", MethodClass->Name);
        } else {
            SuperOf = MethodClass;
            Cls = MethodClass->Super;
            IsClass = MethodIsClass;
            Typed = 1;
        }
        NextToken ();
        if (Self != 0) {
            LocalExpr (&R, Self);
        } else {
            ED_MakeConstAbsInt (&R, 0);
        }
    } else if (CurTok.Tok == TOK_IDENT && (Cls = ClassNamed (CurTok.Ident)) != 0) {
        /* A class: its record's address, a constant */
        R.Flags = E_LOC_GLOBAL | E_RTYPE_RVAL | E_ADDRESS_OF;
        R.Name  = (uintptr_t) MangledName ("_OBJC_CLASS_", Cls->Name);
        R.Type  = MadeType ("Class");
        IsClass = 1;
        Typed = 1;
        NextToken ();
    } else {
        hie1 (&R);
        if (IsTypePtr (R.Type) && IsClassStruct (R.Type + 1) && GetESUTagSym (R.Type + 1) != 0 &&
            GetESUTagSym (R.Type + 1)->Name[0] == '@') {
            Cls = FindClass (GetESUTagSym (R.Type + 1)->Name + 1);
            Typed = 1;
        } else if (!IsClassPtr (R.Type) && !ED_IsConstAbsInt (&R)) {
            if (InInit && CurTok.Tok == TOK_RBRACK) {
                /* R243-7: { [i] = 4 }, i a variable: the rule, said once */
                Error ("In an Objective-C initializer, '[' and a variable begin a message, not a designator: "
                       "a designator's index is a constant");
                Bad = 1;
            } else {
                Error ("A message's receiver is an object or a class, not '%s'", GetFullTypeName (R.Type));
            }
            ED_MakeConstAbsInt (&R, 0);         /* nil: no more messages from it */
        }
    }
    PutArg (&R, MadeType ("id"), 1, &FrameSize);
    ED_PropagateFrom (E, &R);
    DoDeferred (SQP_KEEP_NONE, &R);

    /* _cmd's slot, filled at the end */
    FrameSize += 2;

    /* The selector, with each argument after its keyword */
    if (CurTok.Tok == TOK_IDENT && NextTok.Tok != TOK_COLON) {
        SB_AppendStr (&Sel, CurTok.Ident);
        NextToken ();
    } else {
        while ((CurTok.Tok == TOK_IDENT && NextTok.Tok == TOK_COLON) || CurTok.Tok == TOK_COLON) {
            ExprDesc    A;
            const Type* T = 0;
            if (CurTok.Tok == TOK_IDENT) {
                SB_AppendStr (&Sel, CurTok.Ident);
                NextToken ();
            }
            SB_AppendChar (&Sel, ':');
            SB_Terminate (&Sel);
            NextToken ();
            if (CurTok.Tok == TOK_RBRACK) {
                Error ("Argument expected after '%s'", SB_GetConstBuf (&Sel));
                break;
            }
            D = LookupSend (Cls, IsClass, SB_GetConstBuf (&Sel), 1);
            if (D != 0 && Count < CollCount (&D->PTypes)) {
                T = CollConstAt (&D->PTypes, Count);
            }
            ED_Init (&A);
            A.Flags |= E->Flags & E_MASK_KEEP_SUBEXPR;
            hie1 (&A);
            CollAppend (&Used, (void*) T);
            CollAppend (&UsedBy, (void*) (T? D : 0));
            PutArg (&A, T? T : StdConversion (A.Type), T != 0, &FrameSize);
            ++Count;
            ED_PropagateFrom (E, &A);
            DoDeferred (SQP_KEEP_NONE, &A);
        }
        /* A variadic method's other arguments, promoted */
        while (Count > 0 && CurTok.Tok == TOK_COMMA) {
            ExprDesc A;
            NextToken ();
            ED_Init (&A);
            A.Flags |= E->Flags & E_MASK_KEEP_SUBEXPR;
            hie1 (&A);
            PutArg (&A, StdConversion (A.Type), 0, &FrameSize);
            ++Extra;
            ED_PropagateFrom (E, &A);
            DoDeferred (SQP_KEEP_NONE, &A);
        }
    }
    SB_Terminate (&Sel);

    if (SB_GetLen (&Sel) == 0) {
        if (!Bad) {
            Error ("Message selector expected");
        }
        SkipMessage ();
        if (Bad && CurTok.Tok == TOK_ASSIGN) {
            /* The designator's "= value", skipped */
            ExprDesc V;
            NextToken ();
            ED_Init (&V);
            hie1 (&V);
        }
        SB_AppendStr (&Sel, "?");
        SB_Terminate (&Sel);
    } else if (CurTok.Tok == TOK_RBRACK) {
        NextToken ();
    } else {
        Error ("']' expected at the end of the message '%s'", SB_GetConstBuf (&Sel));
        SkipMessage ();
    }

    /* The declaration the whole selector names */
    What = IsClass? '+' : '-';
    D = 0;
    Missed = 0;
    if (Typed && Cls != 0) {
        D = LookupInClass (Cls, IsClass, SB_GetConstBuf (&Sel), 0);
        if (D == 0) {
            /* One warning: the file's first declaration, if any, types it */
            Warning ("'%s' may not respond to '%c%s'", Cls->Name, What, SB_GetConstBuf (&Sel));
            Missed = 1;
        }
    }
    if (D == 0) {
        D = LookupAny (SB_GetConstBuf (&Sel), 0);
        if (D == 0 && Missed) {
            /* said */
        } else if (D == 0) {
            if (SB_GetConstBuf (&Sel)[0] != '?') {
                Warning ("No method declares the selector '%s': sent as a call without a prototype",
                         SB_GetConstBuf (&Sel));
            }
        } else if (!Typed) {
            /* An id or a Class receiver: the first declaration, warned of if
            ** another disagrees
            */
            for (I = 0; I < CollCount (&AllDecls); ++I) {
                const ObjCDecl* O = CollConstAt (&AllDecls, I);
                if (O != D && strcmp (O->Sel, D->Sel) == 0) {
                    unsigned K;
                    int Same = SameSendType (O->Ret, D->Ret) && O->Variadic == D->Variadic &&
                               CollCount (&O->PTypes) == CollCount (&D->PTypes);
                    for (K = 0; Same && K < CollCount (&D->PTypes); ++K) {
                        Same = SameSendType (CollConstAt (&O->PTypes, K), CollConstAt (&D->PTypes, K));
                    }
                    if (!Same) {
                        Warning ("Declarations of '%s' disagree: the first, '%c[%s %s]', types the send",
                                 D->Sel, D->IsClass? '+' : '-', D->Owner->Name, D->Sel);
                        break;
                    }
                }
            }
        }
    }

    /* Each argument converted as the declaration says */
    if (D != 0) {
        for (I = 0; I < Count && I < CollCount (&D->PTypes); ++I) {
            const Type* T = CollConstAt (&Used, I);
            const ObjCDecl* By = CollConstAt (&UsedBy, I);
            if (T == 0 || !SameSendType (T, CollConstAt (&D->PTypes, I))) {
                /* R243-4: an argument is converted when it is read, by the
                ** first declaration whose selector begins with the keywords
                ** so far (the guide's limit)
                */
                if (By != 0) {
                    Error ("'%s' and '%s' give argument %u different types: it is converted by the first "
                           "declaration whose selector begins with the keywords before it", By->Sel, D->Sel, I + 1);
                } else {
                    Error ("Argument %u of '%s' was read before a declaration gave its type", I + 1, D->Sel);
                }
                break;
            }
        }
        if (Extra > 0 && !D->Variadic) {
            Error ("Too many arguments for '%s'", SB_GetConstBuf (&Sel));
        }
        Ret = D->Ret;
        Variadic = D->Variadic;
    } else {
        Ret = MadeType ("id");
        Variadic = 0;
    }

    /* _cmd, a constant, into its slot */
    {
        ExprDesc S;
        ED_Init (&S);
        SelExpr (&S, SB_GetConstBuf (&Sel));
        LoadExpr (CF_NONE, &S);
        g_argframe_put (CF_INT, 4);
    }
    g_argframe_end (FrameSize);

    /* The entry: _stk for a result by a hidden address or a variadic method */
    Hidden = (IsClassStruct (Ret) && !IsIncompleteESUType (Ret) && IsPassByRefType (Ret)) ||
             (IsClassInt (Ret) && IsRankLongLong (Ret));
    Stk = Hidden || Variadic;
    if (Hidden) {
        RetTmp = (int) g_tmpspace (SizeOf (Ret));
    }
    if (!Stk) {
        g_pullfirst (4);
        FrameSize -= 4;
    } else if (Hidden) {
        g_tmpspaceaddr ((unsigned) RetTmp);
    } else {
        g_getimmed (CF_LONG | CF_CONST, 0, 0);
    }
    if (SuperOf != 0) {
        char* C = MangledName (IsClass? "__OBJC_META_" : "__OBJC_CLASS_", SuperOf->Super->Name);
        g_callsuper (C);
        xfree (C);
    } else if (Hidden) {
        /* R243-6: the result's size, for the messenger to zero if self is nil */
        g_stksize (SizeOf (Ret));
    }
    g_call (0, EntryName (SuperOf != 0, Stk), FrameSize);

    /* The result, as a C call's (FunctionCall) */
    ED_FinalizeRValLoad (E);
    if (RetTmp >= 0 && IsClassInt (Ret) && IsRankLongLong (Ret)) {
        g_tmpgetllong ((unsigned) RetTmp);
    }
    if (IsClassStruct (Ret) && Ret == GetStructReplacementType (Ret)) {
        ED_IndExpr (E);
        ED_MarkExprAsRVal (E);
    }
    E->Type = Ret;
    E->Flags |= E_SIDE_EFFECTS;
    if (Bad) {
        /* What the initializer's element takes: 0, with no more messages */
        ED_MakeConstAbsInt (E, 0);
    }

    SB_Done (&Sel);
    DoneCollection (&Used);
    DoneCollection (&UsedBy);
}



void ObjCSelector (ExprDesc* E)
/* CurTok is @selector: "@selector (kw1:kw2:)", a constant of type SEL */
{
    StrBuf Sel = AUTO_STRBUF_INITIALIZER;
    NextToken ();
    if (CurTok.Tok != TOK_LPAREN) {
        Error ("'(' expected after '@selector'");
    } else {
        NextToken ();
        while (CurTok.Tok == TOK_IDENT || CurTok.Tok == TOK_COLON) {
            if (CurTok.Tok == TOK_IDENT) {
                SB_AppendStr (&Sel, CurTok.Ident);
            } else {
                SB_AppendChar (&Sel, ':');
            }
            NextToken ();
        }
        SB_Terminate (&Sel);
        if (SB_GetLen (&Sel) == 0) {
            Error ("Selector expected in '@selector'");
        }
        ConsumeRParen ();
    }
    SB_Terminate (&Sel);
    SelExpr (E, SB_GetLen (&Sel) > 0? SB_GetConstBuf (&Sel) : "?");
    SB_Done (&Sel);
}



/*****************************************************************************/
/*                                 Records                                   */
/*****************************************************************************/



static void Line (const char* Format, const char* Arg)
/* A line of the records, in the file's global text */
{
    TS_AddLine (GS->Text, Format, Arg);
}



static void Far (const char* Sym)
/* A 4-byte far pointer to Sym, or 0 */
{
    if (Sym == 0) {
        TS_AddLine (GS->Text, "\t.faraddr\t0");
    } else {
        TS_AddLine (GS->Text, "\t.faraddr\t%s", Sym);
    }
    TS_AddLine (GS->Text, "\t.byte\t0");
}



static void Import (Collection* Done, char* Sym)
/* .import Sym once a file, Sym xmalloc()'s, owned by Done */
{
    if (InList (Done, Sym)) {
        xfree (Sym);
    } else {
        Line ("\t.import\t%s", Sym);
        CollAppend (Done, Sym);
    }
}



static void Record (const char* IsaSym, const char* SuperSym, const char* NameSym, const char* Methods,
                    unsigned Count, unsigned InstSize, const char* StateSym, const char* Protos,
                    unsigned PCount)
/* A class or metaclass record (30 bytes): isa, super_class, name, methods,
** method_count, instance_size, state, protocols, protocol_count
*/
{
    Far (IsaSym);
    Far (SuperSym);
    Far (NameSym);
    Far (Methods);
    TS_AddLine (GS->Text, "\t.word\t%u, %u", Count, InstSize);
    Far (StateSym);
    Far (Protos);
    TS_AddLine (GS->Text, "\t.word\t%u", PCount);
}



static void MethodList (const char* Label, const Collection* Defs)
/* A method list: each entry its selector (2 bytes) and its method (4) */
{
    unsigned I;
    if (CollCount (Defs) == 0) {
        return;
    }
    Line ("%s:", Label);
    for (I = 0; I < CollCount (Defs); ++I) {
        const ObjCMethod* M = CollConstAt (Defs, I);
        char* SelSym = MangledName ("__sel_", M->Sel);
        Line ("\t.word\t%s", SelSym);
        xfree (SelSym);
        TS_AddLine (GS->Text, "\t.faraddr\t_%s", M->CName);
        TS_AddLine (GS->Text, "\t.byte\t0");
    }
}



void ObjCFinish (void)
/* At the end of the file, the records of the classes it implements */
{
    Collection Done = STATIC_COLLECTION_INITIALIZER;
    unsigned   I, J;
    int        Any = 0;

    /* Only the classes the file implements have their records here */
    for (I = 0; I < CollCount (&Classes); ++I) {
        if (((ObjCClass*) CollAt (&Classes, I))->Implemented) {
            Any = 1;
        }
    }
    if (!Any) {
        DoneCollection (&Done);
        return;
    }

    /* The records' layout, and the runtime's constructor (comment 8073) */
    TS_AddLine (GS->Text, "\t.forceimport\t__objc_abi_2, __objc_cattab");

    /* What the records name */
    for (I = 0; I < CollCount (&Classes); ++I) {
        ObjCClass* C = CollAt (&Classes, I);
        ObjCClass* R;
        char*      Sym;
        if (!C->Implemented) {
            continue;
        }
        Sym = MangledName ("__OBJC_CLASS_", C->Name);
        Line ("\t.export\t%s", Sym);
        Line ("\t.condes\t%s, 5", Sym);
        xfree (Sym);
        Sym = MangledName ("__OBJC_META_", C->Name);
        Line ("\t.export\t%s", Sym);
        xfree (Sym);
        if (C->Super != 0 && !C->Super->Implemented) {
            Import (&Done, MangledName ("__OBJC_CLASS_", C->Super->Name));
            Import (&Done, MangledName ("__OBJC_META_", C->Super->Name));
        }
        for (R = C; R->Super != 0; R = R->Super) {
        }
        if (!R->Implemented) {
            Import (&Done, MangledName ("__OBJC_META_", R->Name));
        }
        for (J = 0; J < CollCount (&C->Protos); ++J) {
            Import (&Done, MangledName ("__OBJC_PROTOCOL_", CollConstAt (&C->Protos, J)));
        }
        for (J = 0; J < CollCount (&C->CDefs); ++J) {
            Import (&Done, MangledName ("__sel_", ((const ObjCMethod*) CollConstAt (&C->CDefs, J))->Sel));
        }
        for (J = 0; J < CollCount (&C->IDefs); ++J) {
            Import (&Done, MangledName ("__sel_", ((const ObjCMethod*) CollConstAt (&C->IDefs, J))->Sel));
        }
    }

    /* The class and metaclass records, every one in one bank */
    TS_AddLine (GS->Text, ".segment\t\"OBJC_CLASS\"");
    for (I = 0; I < CollCount (&Classes); ++I) {
        ObjCClass* C = CollAt (&Classes, I);
        ObjCClass* R;
        char*      Cls;
        char*      Meta;
        char*      RootMeta;
        char*      Super = 0;
        char*      SuperMeta = 0;
        char*      Name;
        char*      State;
        char*      CM;
        char*      IM;
        char*      Protos;
        if (!C->Implemented) {
            continue;
        }
        for (R = C; R->Super != 0; R = R->Super) {
        }
        Cls = MangledName ("__OBJC_CLASS_", C->Name);
        Meta = MangledName ("__OBJC_META_", C->Name);
        RootMeta = MangledName ("__OBJC_META_", R->Name);
        if (C->Super != 0) {
            Super = MangledName ("__OBJC_CLASS_", C->Super->Name);
            SuperMeta = MangledName ("__OBJC_META_", C->Super->Name);
        }
        Name = MangledName ("__OBJC_NAME_", C->Name);
        State = MangledName ("__OBJC_STATE_", C->Name);
        CM = MangledName ("__OBJC_CM_", C->Name);
        IM = MangledName ("__OBJC_IM_", C->Name);
        Protos = MangledName ("__OBJC_PROTOS_", C->Name);

        Line ("%s:", Meta);
        Record (RootMeta, SuperMeta, Name, CollCount (&C->CDefs)? CM : 0, CollCount (&C->CDefs), 0, State, 0, 0);
        Line ("%s:", Cls);
        Record (Meta, Super, Name, CollCount (&C->IDefs)? IM : 0, CollCount (&C->IDefs),
                C->Tag->V.S.Size, State, CollCount (&C->Protos)? Protos : 0, CollCount (&C->Protos));

        xfree (Cls);
        xfree (Meta);
        xfree (RootMeta);
        xfree (Super);
        xfree (SuperMeta);
        xfree (Name);
        xfree (State);
        xfree (CM);
        xfree (IM);
        xfree (Protos);
    }

    /* Their method lists, names and protocol lists */
    TS_AddLine (GS->Text, ".segment\t\"OBJC_CONST\"");
    for (I = 0; I < CollCount (&Classes); ++I) {
        ObjCClass* C = CollAt (&Classes, I);
        char*      Sym;
        if (!C->Implemented) {
            continue;
        }
        Sym = MangledName ("__OBJC_CM_", C->Name);
        MethodList (Sym, &C->CDefs);
        xfree (Sym);
        Sym = MangledName ("__OBJC_IM_", C->Name);
        MethodList (Sym, &C->IDefs);
        xfree (Sym);
        Sym = MangledName ("__OBJC_NAME_", C->Name);
        Line ("%s:", Sym);
        xfree (Sym);
        Line ("\t.asciiz\t\"%s\"", C->Name);
        if (CollCount (&C->Protos) > 0) {
            Sym = MangledName ("__OBJC_PROTOS_", C->Name);
            Line ("%s:", Sym);
            xfree (Sym);
            for (J = 0; J < CollCount (&C->Protos); ++J) {
                Sym = MangledName ("__OBJC_PROTOCOL_", CollConstAt (&C->Protos, J));
                Far (Sym);
                xfree (Sym);
            }
        }
    }

    /* Each class's state, shared with its metaclass: its flags, the class,
    ** the head of its categories (linked before main())
    */
    TS_AddLine (GS->Text, ".segment\t\"DATA\"");
    for (I = 0; I < CollCount (&Classes); ++I) {
        ObjCClass* C = CollAt (&Classes, I);
        char*      Sym;
        if (!C->Implemented) {
            continue;
        }
        Sym = MangledName ("__OBJC_STATE_", C->Name);
        Line ("%s:", Sym);
        xfree (Sym);
        TS_AddLine (GS->Text, "\t.word\t0");
        Sym = MangledName ("__OBJC_CLASS_", C->Name);
        Far (Sym);
        xfree (Sym);
        Far (0);
    }

    for (I = 0; I < CollCount (&Done); ++I) {
        xfree (CollAt (&Done, I));
    }
    DoneCollection (&Done);
}
