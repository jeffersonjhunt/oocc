/*****************************************************************************/
/*                                                                           */
/*                                objcclass.c                                */
/*                                                                           */
/*    oocc: Objective-C classes, categories and protocols from source        */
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
** records' layout (__objc_abi_3) and the runtime's constructor's member
** (__objc_cattab, oocc#186 comment 8073), so that a program with classes links
** the runtime that links categories and sends +load.
**
** The names (spec/abi-65816.md section 14), each name mangled as a selector
** is ("_" written "__", ":" written "_C"): __OBJC_CLASS_Name, __OBJC_META_Name
** and __OBJC_STATE_Name; a method __i_Name_sel or __c_Name_sel (instance or
** class), whose C name has one "_" fewer; a protocol's record,
** __OBJC_PROTOCOL_Name.
**
** oocc#187 (step F): categories, "@interface Name (Cat)" and its
** @implementation, each an entry of its own (Of its class), whose record,
** __OBJC_CATEGORY_Name_Cat, is exported and marked .CONDES type 6, its
** methods __i_Name_Cat_sel and __c_Name_Cat_sel; and protocols, "@protocol P
** <Q> ... @optional ... @required ... @end", whose records are each module's
** own copies, not exported, written for the protocols it uses (UseProto). A
** send's declaration is looked for in a class's @interface, its categories'
** and the protocols they adopt, then its superclass's (LookupInClass); a
** receiver of type id<P> or Name<P> * (the list on its pointer's attribute,
** Type.A.P) is typed by P's too. oocc#188: a send to a class with no class
** method of the selector takes the root's instance method (LookupForSend),
** as the runtime finds it.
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
#include "litpool.h"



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
    int         Instance;       /* oocc#249: its result is instancetype (Ret, id) */
};

/* A class; oocc#187: or a category of one, or a protocol */
typedef struct ObjCClass ObjCClass;
struct ObjCClass {
    char*       Name;           /* A category's its own, a protocol's its own */
    ObjCClass*  Super;          /* 0 for a root, a category or a protocol */
    SymEntry*   Tag;            /* The struct tag, "@Name" (a category's its class's, a protocol's 0) */
    int         Declared;       /* Its @interface (a protocol's definition) has been read */
    int         Implemented;    /* Its @implementation is in this file */
    Collection  Protos;         /* ObjCClass*: the protocols it adopts */
    Collection  IDecls;         /* ObjCDecl*: its instance methods (a protocol's required) */
    Collection  CDecls;         /* ObjCDecl*: its class methods (a protocol's required) */
    Collection  IDefs;          /* ObjCMethod*: its instance methods here */
    Collection  CDefs;          /* ObjCMethod*: its class methods here */
    ObjCClass*  Of;             /* oocc#187: a category's class, else 0 */
    int         IsProto;        /* oocc#187: a protocol */
    int         Used;           /* oocc#187: a protocol whose record this file writes */
    int         Optional;       /* oocc#187: a protocol's @optional methods are being read */
    Collection  OIDecls;        /* oocc#187: ObjCDecl*: a protocol's optional instance methods */
    Collection  OCDecls;        /* oocc#187: ObjCDecl*: a protocol's optional class methods */
};

/* Every class the file names; oocc#187: every category, every protocol */
static Collection Classes = STATIC_COLLECTION_INITIALIZER;
static Collection Categories = STATIC_COLLECTION_INITIALIZER;
static Collection Protocols = STATIC_COLLECTION_INITIALIZER;

/* oocc#187: the type of @protocol (P), a far pointer to a const struct objc_protocol */
static Type* ProtoType = 0;

/* oocc#189: the file's @"..." literals, each once (StrBuf*: its bytes, its
** '\0' not among them), the record __OBJC_STR_n the nth's
*/
static Collection Strings = STATIC_COLLECTION_INITIALIZER;

/* oocc#117: every method declaration, in the order the file gives them */
static Collection AllDecls = STATIC_COLLECTION_INITIALIZER;

/* oocc#249: the typedef instancetype, the compiler's in Objective-C, which
** only a method's result names
*/
static SymEntry* Instancetype = 0;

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
        T[0].A.P = 0;
        T[1].C = T_STRUCT | T_QUAL_FARDATA | (K? T_QUAL_CONST : 0);
        SetESUTagSym (T + 1, AddStructSym (K? "objc_class" : "objc_object", SC_STRUCT, 0, 0, 0));
        T[2].C = T_END;
        Made[K] = T;
    }
    return Made[K];
}



static ObjCClass* NewEntry (const char* Name)
/* A class's, a category's or a protocol's entry, named Name, empty */
{
    ObjCClass* C = xmalloc (sizeof (ObjCClass));

    C->Name        = xstrdup (Name);
    C->Super       = 0;
    C->Tag         = 0;
    C->Declared    = 0;
    C->Implemented = 0;
    InitCollection (&C->Protos);
    InitCollection (&C->IDecls);
    InitCollection (&C->CDecls);
    InitCollection (&C->IDefs);
    InitCollection (&C->CDefs);
    C->Of          = 0;
    C->IsProto     = 0;
    C->Used        = 0;
    C->Optional    = 0;
    InitCollection (&C->OIDecls);
    InitCollection (&C->OCDecls);
    return C;
}



static ObjCClass* FindCategory (const ObjCClass* Of, const char* Name)
/* oocc#187: the category Name of the class Of, or 0 */
{
    unsigned I;
    for (I = 0; I < CollCount (&Categories); ++I) {
        ObjCClass* K = CollAt (&Categories, I);
        if (K->Of == Of && strcmp (K->Name, Name) == 0) {
            return K;
        }
    }
    return 0;
}



static ObjCClass* FindProto (const char* Name)
/* oocc#187: the protocol Name, or 0 */
{
    unsigned I;
    for (I = 0; I < CollCount (&Protocols); ++I) {
        ObjCClass* P = CollAt (&Protocols, I);
        if (strcmp (P->Name, Name) == 0) {
            return P;
        }
    }
    return 0;
}



static ObjCClass* NewProto (const char* Name)
/* oocc#187: a protocol named Name, declared (at file scope); the first one
** makes @protocol (P)'s type, as <objc/objc.h> declares it
*/
{
    ObjCClass* P = NewEntry (Name);
    P->IsProto = 1;
    CollAppend (&Protocols, P);
    if (ProtoType == 0) {
        SymEntry* Tag = FindTagSym ("objc_protocol");
        if (Tag == 0) {
            Tag = AddStructSym ("objc_protocol", SC_STRUCT, 0, 0, 0);
        }
        ProtoType = TypeAlloc (3);
        ProtoType[0].C = T_PTR;
        ProtoType[0].A.P = 0;
        ProtoType[1].C = T_STRUCT | T_QUAL_FARDATA | T_QUAL_CONST;
        SetESUTagSym (ProtoType + 1, Tag);
        ProtoType[2].C = T_END;
    }
    return P;
}



static int Conforms (const ObjCClass* P, const ObjCClass* Q)
/* oocc#187: true if the protocol P is Q or adopts it, itself or through a
** protocol it adopts (a protocol adopts only one declared before it, and
** never itself, so the walk ends)
*/
{
    unsigned I;
    if (P == Q) {
        return 1;
    }
    for (I = 0; I < CollCount (&P->Protos); ++I) {
        if (Conforms (CollConstAt (&P->Protos, I), Q)) {
            return 1;
        }
    }
    return 0;
}



static ObjCClass* NewClass (const char* Name)
/* A class named Name, its struct tag forward and its typedef declared */
{
    ObjCClass* C = NewEntry (Name);
    StrBuf     Tag = AUTO_STRBUF_INITIALIZER;
    Type       T[2];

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



static const ObjCDecl* LookupIn (const Collection* L, const char* Sel, int Prefix)
/* The first declaration in the list L of Sel, or if Prefix of a selector
** beginning with it; or 0
*/
{
    unsigned I;
    for (I = 0; I < CollCount (L); ++I) {
        const ObjCDecl* D = CollConstAt (L, I);
        if (Prefix? strncmp (D->Sel, Sel, strlen (Sel)) == 0 : strcmp (D->Sel, Sel) == 0) {
            return D;
        }
    }
    return 0;
}



static const ObjCDecl* LookupInProtos (const Collection* Protos, int IsClass, const char* Sel, int Prefix)
/* oocc#187: the declaration of Sel (as LookupIn) in the protocols of the
** list Protos, a class method's if IsClass: in each, its required methods,
** its optional ones, then the protocols it adopts; or 0
*/
{
    unsigned        I;
    const ObjCDecl* D;
    for (I = 0; I < CollCount (Protos); ++I) {
        const ObjCClass* P = CollConstAt (Protos, I);
        if ((D = LookupIn (IsClass? &P->CDecls : &P->IDecls, Sel, Prefix)) != 0 ||
            (D = LookupIn (IsClass? &P->OCDecls : &P->OIDecls, Sel, Prefix)) != 0 ||
            (D = LookupInProtos (&P->Protos, IsClass, Sel, Prefix)) != 0) {
            return D;
        }
    }
    return 0;
}



static const ObjCDecl* LookupInClass (const ObjCClass* C, int IsClass, const char* Sel, int Prefix)
/* The nearest declaration of Sel (as LookupIn), a class method's if IsClass:
** in the @interface of C, then (oocc#187) its categories' and the protocols
** they and C adopt, then a superclass's alike; for a category C, its own and
** its protocols' first, then its class's; or 0
*/
{
    const ObjCDecl* D;
    unsigned        I;
    if (C != 0 && C->Of != 0) {
        if ((D = LookupIn (IsClass? &C->CDecls : &C->IDecls, Sel, Prefix)) != 0 ||
            (D = LookupInProtos (&C->Protos, IsClass, Sel, Prefix)) != 0) {
            return D;
        }
        C = C->Of;
    }
    for (; C != 0; C = C->Super) {
        if ((D = LookupIn (IsClass? &C->CDecls : &C->IDecls, Sel, Prefix)) != 0) {
            return D;
        }
        for (I = 0; I < CollCount (&Categories); ++I) {
            const ObjCClass* K = CollConstAt (&Categories, I);
            if (K->Of == C && ((D = LookupIn (IsClass? &K->CDecls : &K->IDecls, Sel, Prefix)) != 0 ||
                               (D = LookupInProtos (&K->Protos, IsClass, Sel, Prefix)) != 0)) {
                return D;
            }
        }
        if ((D = LookupInProtos (&C->Protos, IsClass, Sel, Prefix)) != 0) {
            return D;
        }
    }
    return 0;
}



static void OwnerName (StrBuf* B, const ObjCClass* C)
/* oocc#187: C's name as a method's is written: "Name", "Name(Cat)" or "<P>" */
{
    if (C->IsProto) {
        SB_AppendChar (B, '<');
        SB_AppendStr (B, C->Name);
        SB_AppendChar (B, '>');
    } else if (C->Of != 0) {
        SB_AppendStr (B, C->Of->Name);
        SB_AppendChar (B, '(');
        SB_AppendStr (B, C->Name);
        SB_AppendChar (B, ')');
    } else {
        SB_AppendStr (B, C->Name);
    }
    SB_Terminate (B);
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



static int SameSendType (const Type* A, const Type* B);



static int SameDeclTypes (const ObjCDecl* D, const Type* Ret, const Collection* PTypes, int Variadic)
/* R246-3: true if a declaration of D's selector, its result Ret, parameters
** PTypes and Variadic, is sent as D is: the same types, two objects'
** pointers alike (SameSendType)
*/
{
    unsigned I;
    if (!SameSendType (D->Ret, Ret) || CollCount (&D->PTypes) != CollCount (PTypes) || D->Variadic != Variadic) {
        return 0;
    }
    for (I = 0; I < CollCount (PTypes); ++I) {
        if (!SameSendType (CollConstAt (&D->PTypes, I), CollConstAt (PTypes, I))) {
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
    int        Instance = 0;    /* oocc#249: (instancetype) */

    NextToken ();

    /* The result's type, id if none is given; oocc#249: instancetype, id
    ** with the receiver's class at a send, written alone
    */
    if (CurTok.Tok == TOK_LPAREN && NextTok.Tok == TOK_IDENT && Instancetype != 0 &&
        FindSym (NextTok.Ident) == Instancetype) {
        NextToken ();
        NextToken ();
        TypeCopy (Ret, ObjCType ("id"));
        Instance = 1;
        if (CurTok.Tok != TOK_RPAREN) {
            Error ("A method's result 'instancetype' is written alone, as '(instancetype)'");
            while (CurTok.Tok != TOK_RPAREN && CurTok.Tok != TOK_SEMI && CurTok.Tok != TOK_LCURLY &&
                   CurTok.Tok != TOK_CEOF) {
                NextToken ();
            }
        }
        ConsumeRParen ();
    } else if (CurTok.Tok == TOK_LPAREN) {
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

        /* A declaration, with its types; declared again, the same types
        ** (oocc#187: a protocol's @optional ones in their own lists)
        */
        Collection* L = IsClass? (C->Optional? &C->OCDecls : &C->CDecls) : (C->Optional? &C->OIDecls : &C->IDecls);
        ObjCDecl*   D = FindDecl (L, SB_GetConstBuf (&Sel));
        if (D != 0) {
            if (!SameTypes (D, Ret, &PTypes, Variadic)) {
                Error ("Conflicting types for the method '%c%s'", What, SB_GetConstBuf (&Sel));
            }
        } else {
            /* R246-3: a class's or a category's declaration and the one a
            ** protocol it adopts gives, or (a category's) its class's, must
            ** agree: a send may take either's prototype
            */
            const ObjCDecl* O = 0;
            if (!C->IsProto) {
                O = LookupInProtos (&C->Protos, IsClass, SB_GetConstBuf (&Sel), 0);
                if (O == 0 && C->Of != 0) {
                    O = LookupInClass (C->Of, IsClass, SB_GetConstBuf (&Sel), 0);
                }
            }
            if (O != 0 && !SameDeclTypes (O, Ret, &PTypes, Variadic)) {
                StrBuf A = AUTO_STRBUF_INITIALIZER;
                StrBuf B = AUTO_STRBUF_INITIALIZER;
                OwnerName (&A, O->Owner);
                OwnerName (&B, C);
                Error ("Declarations of '%c%s' disagree: '%s' and '%s' give it other types", What,
                       SB_GetConstBuf (&Sel), SB_GetConstBuf (&A), SB_GetConstBuf (&B));
                SB_Done (&A);
                SB_Done (&B);
            }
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
            D->Instance = Instance;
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
        StrBuf      Owner = AUTO_STRBUF_INITIALIZER;
        const Type* CmdT;
        const ObjCDecl* D;
        ObjCClass*  K = C->Of? C->Of : C;   /* oocc#187: a category's class */

        if (CurTok.Tok == TOK_SEMI) {
            NextToken ();
        }
        if (CurTok.Tok != TOK_LCURLY) {
            Error ("'{' expected for the method '%c%s'", What, SB_GetConstBuf (&Sel));
            SkipMethod ();
            goto Done;
        }

        /* Declared by its class's @interface or a superclass's (an override
        ** needs no declaration of its own), with the same types; oocc#187:
        ** or by a category's, or a protocol one of them adopts; a category's
        ** method by its own @interface, its class's or a superclass's
        */
        D = LookupInClass (C, IsClass, SB_GetConstBuf (&Sel), 0);
        OwnerName (&Owner, C);
        if (D == 0 && C->Of != 0) {
            Error ("Method '%c%s' is not declared in the @interface of '%s', of '%s' or of a superclass", What,
                   SB_GetConstBuf (&Sel), SB_GetConstBuf (&Owner), K->Name);
        } else if (D == 0) {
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
            SelfT[0].A.P = 0;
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
        ** fewer): _i_Name_sel or _c_Name_sel; oocc#187: a category's
        ** _i_Name_Cat_sel or _c_Name_Cat_sel
        */
        FT[0].C = T_FUNC;
        FT[0].A.F = F;
        TypeCopy (FT + 1, Ret);
        SB_AppendStr (&CName, IsClass? "_c_" : "_i_");
        Mangle (&CName, K->Name);
        SB_AppendChar (&CName, '_');
        if (C->Of != 0) {
            Mangle (&CName, C->Name);
            SB_AppendChar (&CName, '_');
        }
        Mangle (&CName, SB_GetConstBuf (&Sel));
        SB_Terminate (&CName);
        Sym = AddGlobalSym (SB_GetConstBuf (&CName), FT, SC_FUNC | SC_DEF);

        M = xmalloc (sizeof (ObjCMethod));
        M->Sel = xstrdup (SB_GetConstBuf (&Sel));
        M->CName = xstrdup (SB_GetConstBuf (&CName));
        CollAppend (Defs, M);
        SB_Done (&CName);
        SB_Done (&Owner);

        /* Its body (a category's method is its class's) */
        MethodClass = K;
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
        } else if ((CurTok.Tok == TOK_AT_OPTIONAL || CurTok.Tok == TOK_AT_REQUIRED) && C->IsProto) {
            /* oocc#187: a protocol's methods after it are optional, or required */
            C->Optional = (CurTok.Tok == TOK_AT_OPTIONAL);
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



static void ParseProtoList (Collection* L, const ObjCClass* Self)
/* oocc#187: CurTok is '<': "<P, Q, ...>", each a protocol declared before,
** added to L (ObjCClass*) once; Self, if not 0, the protocol being defined,
** which can't adopt one that adopts it
*/
{
    NextToken ();
    while (CurTok.Tok == TOK_IDENT) {
        ObjCClass* P = FindProto (CurTok.Ident);
        if (P == 0) {
            Error ("Cannot find the protocol '%s'", CurTok.Ident);
        } else if (Self != 0 && Conforms (P, Self)) {
            Error ("Protocol '%s' can't adopt itself, nor a protocol that adopts it", Self->Name);
        } else if (CollIndex (L, P) < 0) {
            CollAppend (L, P);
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



static void AllProtos (Collection* All, const Collection* Protos)
/* oocc#187: the protocols of the list Protos, and those they adopt, each
** added to All once
*/
{
    unsigned I;
    for (I = 0; I < CollCount (Protos); ++I) {
        ObjCClass* P = CollAt ((Collection*) Protos, I);
        if (CollIndex (All, P) < 0) {
            CollAppend (All, P);
            AllProtos (All, &P->Protos);
        }
    }
}



static void UseProto (ObjCClass* P, LineInfo* LI)
/* oocc#187: the file writes P's record, a copy of its own, and those of the
** protocols it adopts; one only declared ("@protocol P;") has none to write,
** an error said at LI (R246-5: the @implementation's line, or the use's)
*/
{
    unsigned I;
    if (P->Used) {
        return;
    }
    if (!P->Declared) {
        LIError (EC_PARSER, LI, "Cannot find the definition of the protocol '%s', whose record is needed here",
                 P->Name);
        return;
    }
    P->Used = 1;
    for (I = 0; I < CollCount (&P->Protos); ++I) {
        UseProto (CollAt (&P->Protos, I), LI);
    }
}



static void UseProtos (ObjCClass* C, LineInfo* LI)
/* oocc#187: the records of the protocols the class or category C adopts */
{
    unsigned I;
    for (I = 0; I < CollCount (&C->Protos); ++I) {
        UseProto (CollAt (&C->Protos, I), LI);
    }
}



static void Unimplemented (const ObjCClass* C, LineInfo* LI);



static void ParseCategory (int Define)
/* oocc#187: CurTok is a class's name and NextTok '(': "@interface Name (Cat)
** [<P, ...>] methods @end", or if Define "@implementation Name (Cat) methods
** @end"
*/
{
    ObjCClass* C = FindClass (CurTok.Ident);
    ObjCClass* K;
    LineInfo*  LI = UseLineInfo (GetDiagnosticLI ());
    ident      Cat;

    if (C == 0 || !C->Declared) {
        Error ("Cannot find the @interface of the class '%s', for its category", CurTok.Ident);
        ObjCSkipPast (TOK_AT_END);
        return;
    }
    NextToken ();
    NextToken ();
    if (CurTok.Tok != TOK_IDENT || NextTok.Tok != TOK_RPAREN) {
        Error ("A category's name expected (class extensions, '()', are not supported yet)");
        ObjCSkipPast (TOK_AT_END);
        return;
    }
    strcpy (Cat, CurTok.Ident);
    NextToken ();
    NextToken ();
    K = FindCategory (C, Cat);

    if (!Define) {
        if (K != 0 && K->Declared) {
            LIError (EC_PARSER, LI, "Category '%s(%s)' is already declared", C->Name, Cat);
            ObjCSkipPast (TOK_AT_END);
            return;
        }
        if (K == 0) {
            K = NewEntry (Cat);
            K->Of = C;
            K->Tag = C->Tag;
            CollAppend (&Categories, K);
        }
        if (CurTok.Tok == TOK_LT) {
            ParseProtoList (&K->Protos, 0);
        }
        if (CurTok.Tok == TOK_LCURLY) {
            Error ("A category can't add instance variables to '%s'", C->Name);
            ObjCSkipBalanced ();         /* the braces, whole */
        }
        K->Declared = 1;
        ParseBody (K, 0);
    } else {
        if (K == 0 || !K->Declared) {
            LIError (EC_PARSER, LI, "Cannot find the @interface of the category '%s(%s)'", C->Name, Cat);
            ObjCSkipPast (TOK_AT_END);
            return;
        }
        if (K->Implemented) {
            LIError (EC_PARSER, LI, "Category '%s(%s)' is already implemented", C->Name, Cat);
            ObjCSkipPast (TOK_AT_END);
            return;
        }
        K->Implemented = 1;
        UseProtos (K, LI);
        ParseBody (K, 1);
        Unimplemented (K, LI);
    }
}



static void ParseProtocol (void)
/* oocc#187: "@protocol P;" or "@protocol P, Q;", a protocol declared; or
** "@protocol P [<Q, ...>] methods [@optional methods] [@required methods]
** @end", defined
*/
{
    ObjCClass* P;

    NextToken ();
    if (CurTok.Tok != TOK_IDENT) {
        Error ("Protocol name expected after '@protocol'");
        ObjCSkipPast (TOK_AT_END);
        return;
    }
    if (NextTok.Tok == TOK_SEMI || NextTok.Tok == TOK_COMMA) {
        while (CurTok.Tok == TOK_IDENT) {
            if (FindProto (CurTok.Ident) == 0) {
                NewProto (CurTok.Ident);
            }
            NextToken ();
            if (CurTok.Tok != TOK_COMMA) {
                break;
            }
            NextToken ();
        }
        ConsumeSemi ();
        return;
    }
    P = FindProto (CurTok.Ident);
    if (P == 0) {
        P = NewProto (CurTok.Ident);
    } else if (P->Declared) {
        Error ("Protocol '%s' is already defined", P->Name);
        ObjCSkipPast (TOK_AT_END);
        return;
    }
    NextToken ();
    if (CurTok.Tok == TOK_LT) {
        ParseProtoList (&P->Protos, P);
    }
    if (CurTok.Tok == TOK_LCURLY) {
        Error ("A protocol has no instance variables");
        ObjCSkipBalanced ();         /* the braces, whole */
    }
    P->Declared = 1;
    ParseBody (P, 0);
    P->Optional = 0;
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
        ParseCategory (0);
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
        ParseProtoList (&C->Protos, 0);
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
    LineInfo*  LI = UseLineInfo (GetDiagnosticLI ());

    NextToken ();
    if (CurTok.Tok != TOK_IDENT) {
        Error ("Class name expected after '@implementation'");
        ObjCSkipPast (TOK_AT_END);
        return;
    }
    if (NextTok.Tok == TOK_LPAREN) {
        ParseCategory (1);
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
        ObjCSkipBalanced ();         /* the braces, whole (oocc#188) */
    }
    C->Implemented = 1;
    UseProtos (C, LI);
    ParseBody (C, 1);
    Unimplemented (C, LI);
}



static int InCategory (const ObjCClass* K, int IsClass, const char* Sel)
/* R246-2: true if a category of the class K declares Sel (a class method's
** if IsClass), which that category implements, here or in another module
*/
{
    unsigned I;
    for (I = 0; I < CollCount (&Categories); ++I) {
        const ObjCClass* G = CollConstAt (&Categories, I);
        if (G->Of == K && LookupIn (IsClass? &G->CDecls : &G->IDecls, Sel, 0) != 0) {
            return 1;
        }
    }
    return 0;
}



static void Unimplemented (const ObjCClass* C, LineInfo* LI)
/* After the @implementation of C (at LI), a class or a category: a method its
** @interface declares and it doesn't define; oocc#187: a required method of
** a protocol it adopts that it doesn't define, and that its @interface
** doesn't declare (said above) nor a superclass's (a category's: its class's
** nor a superclass's)
*/
{
    unsigned          I, J;
    const ObjCClass*  K = C->Of? C->Of : C;
    Collection        All = STATIC_COLLECTION_INITIALIZER;
    StrBuf            Owner = AUTO_STRBUF_INITIALIZER;

    OwnerName (&Owner, C);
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
                           I? '+' : '-', D->Sel, SB_GetConstBuf (&Owner));
            }
        }
    }

    /* Every protocol it adopts, and those they adopt */
    AllProtos (&All, &C->Protos);
    for (I = 0; I < CollCount (&All); ++I) {
        const ObjCClass* P = CollConstAt (&All, I);
        unsigned M;
        for (M = 0; M < 2; ++M) {
            const Collection* Decls = M? &P->CDecls : &P->IDecls;
            const Collection* Defs = M? &C->CDefs : &C->IDefs;
            for (J = 0; J < CollCount (Decls); ++J) {
                const ObjCDecl* D = CollConstAt (Decls, J);
                unsigned N;
                for (N = 0; N < CollCount (Defs); ++N) {
                    if (strcmp (((const ObjCMethod*) CollConstAt (Defs, N))->Sel, D->Sel) == 0) {
                        break;
                    }
                }
                if (N < CollCount (Defs) || LookupIn (M? &C->CDecls : &C->IDecls, D->Sel, 0) != 0 ||
                    (C->Of != 0 && LookupIn (M? &K->CDecls : &K->IDecls, D->Sel, 0) != 0) ||
                    InCategory (K, M, D->Sel) || LookupInClass (K->Super, M, D->Sel, 0) != 0) {
                    continue;
                }
                LIWarning (EC_PARSER, LI, "Method '%c%s' of the protocol '%s' is not defined in the @implementation "
                           "of '%s'", M? '+' : '-', D->Sel, P->Name, SB_GetConstBuf (&Owner));
            }
        }
    }
    DoneCollection (&All);
    SB_Done (&Owner);
}



void ObjCBegin (void)
/* oocc#249: before an Objective-C file is read, the compiler's typedef
** instancetype, which only a method's result may name
*/
{
    Instancetype = AddGlobalSym ("instancetype", ObjCType ("id"), SC_TYPEDEF);
}



int ObjCIsInstancetype (const SymEntry* Sym)
/* oocc#249: true if Sym is the typedef instancetype, the compiler's */
{
    return Sym != 0 && Sym == Instancetype;
}



void ObjCInstancetypeRefused (Type* T)
/* oocc#249: instancetype named where a type is parsed (not a method's
** result): refused, and T made id
*/
{
    Error ("'instancetype' is only a method's result type, as '- (instancetype) init'");
    TypeCopy (T, ObjCType ("id"));
}



void ObjCDeclaration (void)
/* At file scope, CurTok is @interface, @implementation or @class: parse it */
{
    switch (CurTok.Tok) {
        case TOK_AT_INTERFACE:          ParseInterface ();          break;
        case TOK_AT_IMPLEMENTATION:     ParseImplementation ();     break;
        case TOK_AT_CLASS:              ParseClassList ();          break;
        case TOK_AT_PROTOCOL:           ParseProtocol ();           break;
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



const Type* ObjCCondType (const Type* A, const Type* B)
/* R253-1: the type of a ?: whose two operands are A and B, if both are
** object pointers and of different types, by Objective-C's rule (clang's):
** id if either is id or Class; of a class and its subclass, the
** superclass's; of two classes neither of which is the other's, id, with a
** warning (clang's "incompatible operand types"). 0 if C's rule applies:
** not both object pointers, or the same class
*/
{
    const SymEntry* TA;
    const SymEntry* TB;

    if (!ObjC || !IsTypePtr (A) || !IsTypePtr (B) || !IsClassStruct (A + 1) || !IsClassStruct (B + 1)) {
        return 0;
    }
    TA = GetESUTagSym (A + 1);
    TB = GetESUTagSym (B + 1);
    if (!IsObjCTag (TA) || !IsObjCTag (TB) || TA == TB) {
        return 0;
    }
    if (TA->Name[0] != '@' || TB->Name[0] != '@') {
        return ObjCType ("id");
    }
    if (ObjCPtrConvertible (A, B)) {
        return A;                       /* B's class is A's or a subclass */
    }
    if (ObjCPtrConvertible (B, A)) {
        return B;
    }
    Warning ("Incompatible operand types in ternary: '%s' and '%s': the result is 'id'",
             GetFullTypeName (A), GetFullTypeName (B));
    return ObjCType ("id");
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



static const ObjCDecl* LookupForSend (const ObjCClass* C, int IsClass, const char* Sel, int Prefix)
/* The declaration of Sel (as LookupInClass) a send to C's object, or if
** IsClass to the class C, finds; oocc#188: for a class, the root's instance
** method if no class method is declared, as the runtime finds it (a root's
** metaclass's superclass is the root)
*/
{
    const ObjCDecl* D = LookupInClass (C, IsClass, Sel, Prefix);
    if (D == 0 && IsClass && C != 0) {
        while (C->Super != 0) {
            C = C->Super;
        }
        D = LookupInClass (C, 0, Sel, Prefix);
    }
    return D;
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



static const ObjCDecl* LookupSend (const ObjCClass* C, const Collection* Protos, int IsClass, const char* Sel,
                                   int Prefix)
/* The declaration a send of Sel takes its types from: for a receiver of a
** class's type, or a class, the class's (or a superclass's); oocc#187: for
** one qualified by protocols (id<P>, Foo<P> *), then theirs; else, or if
** they have none, the file's first
*/
{
    const ObjCDecl* D = C? LookupForSend (C, IsClass, Sel, Prefix) : 0;
    if (D == 0 && Protos != 0) {
        D = LookupInProtos (Protos, IsClass, Sel, Prefix);
    }
    return D? D : LookupAny (Sel, Prefix);
}



static void QualName (StrBuf* B, const ObjCClass* C, const Collection* Protos)
/* oocc#187: a receiver's type as a warning names it: "Name", or with its
** protocols "id<P, Q>" or "Name<P>"
*/
{
    unsigned I;
    SB_AppendStr (B, C? C->Name : "id");
    if (Protos != 0) {
        SB_AppendChar (B, '<');
        for (I = 0; I < CollCount (Protos); ++I) {
            if (I > 0) {
                SB_AppendStr (B, ", ");
            }
            SB_AppendStr (B, ((const ObjCClass*) CollConstAt (Protos, I))->Name);
        }
        SB_AppendChar (B, '>');
    }
    SB_Terminate (B);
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



static const Type* InstanceType (const ObjCClass* K)
/* oocc#249: a send's result for an instancetype method: a pointer to K's
** object (a far pointer, as id), or id if K is 0 or has no @interface
*/
{
    Type* T;
    if (K == 0 || K->Tag == 0) {
        return MadeType ("id");
    }
    T = TypeAlloc (3);
    T[0].C = T_PTR;
    T[0].A.P = 0;
    T[1].C = T_STRUCT | T_QUAL_FARDATA;
    SetESUTagSym (T + 1, K->Tag);
    T[2].C = T_END;
    return T;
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
    const Collection* Protos = 0;   /* oocc#187: the receiver's protocols, id<P> or Foo<P> * */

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
        /* oocc#187: id<P> or Foo<P> *, typed by its protocols too */
        if (ObjectPtr (R.Type) && R.Type[0].A.P != 0) {
            Protos = R.Type[0].A.P;
            Typed = 1;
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
            D = LookupSend (Cls, Protos, IsClass, SB_GetConstBuf (&Sel), 1);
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
    if (Typed && (Cls != 0 || Protos != 0)) {
        D = Cls? LookupForSend (Cls, IsClass, SB_GetConstBuf (&Sel), 0) : 0;
        if (D == 0 && Protos != 0) {
            D = LookupInProtos (Protos, IsClass, SB_GetConstBuf (&Sel), 0);
        }
        if (D == 0) {
            /* One warning: the file's first declaration, if any, types it */
            StrBuf Name = AUTO_STRBUF_INITIALIZER;
            QualName (&Name, Cls, Protos);
            Warning ("'%s' may not respond to '%c%s'", SB_GetConstBuf (&Name), What, SB_GetConstBuf (&Sel));
            SB_Done (&Name);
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
                        StrBuf Owner = AUTO_STRBUF_INITIALIZER;
                        OwnerName (&Owner, D->Owner);
                        Warning ("Declarations of '%s' disagree: the first, '%c[%s %s]', types the send",
                                 D->Sel, D->IsClass? '+' : '-', SB_GetConstBuf (&Owner), D->Sel);
                        SB_Done (&Owner);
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
        if (D->Instance) {
            /* oocc#249: instancetype, the receiver's class: a class named,
            ** a class's object, or super's self; else id (sent the same)
            */
            Ret = InstanceType (SuperOf != 0? SuperOf : Cls);
        }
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



void ObjCProtocolExpr (ExprDesc* E)
/* oocc#187: CurTok is @protocol and NextTok '(': "@protocol (P)", the address
** of this file's copy of P's record, a constant of type "const struct
** objc_protocol __far *" (two copies are the same protocol by their names)
*/
{
    ObjCClass* P = 0;
    /* oocc#247: in a constant expression without code (a static or
    ** file-scope initializer), the address is left a constant
    */
    int        Const = (E->Flags & E_EVAL_NO_CODE) == E_EVAL_NO_CODE;
    NextToken ();
    NextToken ();
    if (CurTok.Tok != TOK_IDENT) {
        Error ("Protocol name expected in '@protocol'");
    } else {
        P = FindProto (CurTok.Ident);
        if (P == 0) {
            Error ("Cannot find the protocol '%s'", CurTok.Ident);
        } else {
            UseProto (P, UseLineInfo (GetDiagnosticLI ()));
            if (!P->Used) {
                P = 0;
            }
        }
        NextToken ();
    }
    ConsumeRParen ();
    if (P != 0) {
        /* In code, loaded at once, all 24 bits: a far address isn't a
        ** constant C can fold into a field's (that would be reached in the
        ** data bank). oocc#247: in an initializer, the constant, which
        ** initdata.c writes as a far pointer's, .faraddr and a zero byte
        */
        E->Flags = E_LOC_GLOBAL | E_RTYPE_RVAL | E_ADDRESS_OF;
        E->Name  = (uintptr_t) MangledName ("_OBJC_PROTOCOL_", P->Name);
        E->IVal  = 0;
        E->Sym   = 0;
        E->Type  = ProtoType;
        if (!Const) {
            LoadExpr (CF_NONE, E);
            ED_FinalizeRValLoad (E);
        }
    } else {
        ED_MakeConstAbsInt (E, 0);
        if (ProtoType != 0) {
            E->Type = ProtoType;
        }
    }
}



void ObjCStringExpr (ExprDesc* E)
/* oocc#189: CurTok is '@' and NextTok a string: @"...", with @"..." or "..."
** after it one literal (the scanner joins "a" "b"), the address of this
** file's NSConstantString record of its bytes, a constant of type
** "NSString *"; equal literals in a file are one record
*/
{
    int         Const = (E->Flags & E_EVAL_NO_CODE) == E_EVAL_NO_CODE;
    StrBuf      B = AUTO_STRBUF_INITIALIZER;
    int         Wide = 0;
    ObjCClass*  K = ClassNamed ("NSString");
    unsigned    I;
    char        Label[32];

    do {
        const StrBuf* D;
        NextToken ();
        if (CurTok.Tok == TOK_WCSCONST) {
            Wide = 1;
        }
        D = GetLiteralStrBuf (CurTok.SVal);
        /* Its bytes, the '\0' the scanner ends a literal with dropped */
        SB_AppendBuf (&B, SB_GetConstBuf (D), SB_GetLen (D) > 0? SB_GetLen (D) - 1 : 0);
        NextToken ();
    } while (CurTok.Tok == TOK_AT && (NextTok.Tok == TOK_SCONST || NextTok.Tok == TOK_WCSCONST));

    if (Wide) {
        Error ("Objective-C string literals can't be wide (@L\"...\")");
    } else if (K == 0 || K->Tag == 0) {
        Error ("Objective-C string literals (@\"...\") need NSString's @interface (<Foundation/NSString.h>)");
        K = 0;
    }
    if (Wide || K == 0) {
        SB_Done (&B);
        ED_MakeConstAbsInt (E, 0);
        E->Type = MadeType ("id");
        return;
    }

    /* This file's record of these bytes, the one before if there is one */
    for (I = 0; I < CollCount (&Strings); ++I) {
        if (SB_Compare (CollConstAt (&Strings, I), &B) == 0) {
            break;
        }
    }
    if (I == CollCount (&Strings)) {
        StrBuf* S = NewStrBuf ();
        SB_Copy (S, &B);
        CollAppend (&Strings, S);
    }
    SB_Done (&B);

    /* As @protocol (P)'s: loaded in code, all 24 bits; in an initializer,
    ** the constant, which initdata.c writes as a far pointer's
    */
    sprintf (Label, "_OBJC_STR_%u", I);
    E->Flags = E_LOC_GLOBAL | E_RTYPE_RVAL | E_ADDRESS_OF;
    E->Name  = (uintptr_t) xstrdup (Label);
    E->IVal  = 0;
    E->Sym   = 0;
    E->Type  = InstanceType (K);
    if (!Const) {
        LoadExpr (CF_NONE, E);
        ED_FinalizeRValLoad (E);
    }
}



void ObjCProtoQual (struct DeclSpec* Spec)
/* oocc#187: CurTok is '<' after a type specifier, id or a class's name: its
** protocols, "<P, ...>", on id's pointer, or for Foo<P> on the pointer its
** declarator makes (ParseDecl)
*/
{
    Collection* L = NewCollection ();
    int         Id = ObjectPtr (Spec->Type) && strcmp (GetESUTagSym (Spec->Type + 1)->Name, "objc_object") == 0;
    int         Cls = IsClassStruct (Spec->Type) && IsObjCTag (GetESUTagSym (Spec->Type)) &&
                      GetESUTagSym (Spec->Type)->Name[0] == '@';

    ParseProtoList (L, 0);
    if (!Id && !Cls) {
        Error ("Only 'id' and a class's name take protocols, not '%s'", GetFullTypeName (Spec->Type));
    } else if (CollCount (L) == 0) {
        /* none: an error said */
    } else if (Id) {
        Spec->Type[0].A.P = L;
    } else {
        Spec->ObjCProtos = L;
    }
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



static char* CatName (const char* Prefix, const ObjCClass* K)
/* oocc#187: a category's symbol, Prefix then its class's name and its own,
** each mangled, between them '_' (which a mangled name never has alone)
*/
{
    StrBuf B = AUTO_STRBUF_INITIALIZER;
    char*  R;
    SB_AppendStr (&B, Prefix);
    Mangle (&B, K->Of->Name);
    SB_AppendChar (&B, '_');
    Mangle (&B, K->Name);
    SB_Terminate (&B);
    R = xstrdup (SB_GetConstBuf (&B));
    SB_Done (&B);
    return R;
}



static void ImportSels (Collection* Done, const Collection* L, int Defs)
/* .import the selectors of the list L: methods (ObjCMethod*) if Defs, else
** declarations (ObjCDecl*)
*/
{
    unsigned I;
    for (I = 0; I < CollCount (L); ++I) {
        const char* Sel = Defs? ((const ObjCMethod*) CollConstAt (L, I))->Sel :
                                ((const ObjCDecl*) CollConstAt (L, I))->Sel;
        Import (Done, MangledName ("__sel_", Sel));
    }
}



static void ProtoList (const char* Label, const Collection* Protos)
/* A list of protocols, each its record's far address (this file's copy) */
{
    unsigned I;
    if (CollCount (Protos) == 0) {
        return;
    }
    Line ("%s:", Label);
    for (I = 0; I < CollCount (Protos); ++I) {
        char* Sym = MangledName ("__OBJC_PROTOCOL_", ((const ObjCClass*) CollConstAt (Protos, I))->Name);
        Far (Sym);
        xfree (Sym);
    }
}



static void SelList (const char* Prefix, const ObjCClass* P, const Collection* L)
/* oocc#187: a protocol's list of selectors (2 bytes each), labelled Prefix
** and its name
*/
{
    unsigned I;
    char*    Sym;
    if (CollCount (L) == 0) {
        return;
    }
    Sym = MangledName (Prefix, P->Name);
    Line ("%s:", Sym);
    xfree (Sym);
    for (I = 0; I < CollCount (L); ++I) {
        Sym = MangledName ("__sel_", ((const ObjCDecl*) CollConstAt (L, I))->Sel);
        Line ("\t.word\t%s", Sym);
        xfree (Sym);
    }
}



static void FarList (const char* Prefix, const ObjCClass* P, const Collection* L)
/* oocc#187: a protocol record's far pointer to its list L (labelled Prefix
** and its name), 0 if it is empty, and the list's count
*/
{
    char* Sym = CollCount (L)? MangledName (Prefix, P->Name) : 0;
    Far (Sym);
    TS_AddLine (GS->Text, "\t.word\t%u", CollCount (L));
    xfree (Sym);
}



void ObjCFinish (void)
/* At the end of the file, the records of the classes and (oocc#187) the
** categories it implements, and of the protocols it uses
*/
{
    Collection Done = STATIC_COLLECTION_INITIALIZER;
    unsigned   I;
    int        Any = 0;

    /* Only the classes and categories the file implements have their records
    ** here, and the protocols it uses
    */
    for (I = 0; I < CollCount (&Classes); ++I) {
        if (((ObjCClass*) CollAt (&Classes, I))->Implemented) {
            Any = 1;
        }
    }
    for (I = 0; I < CollCount (&Categories); ++I) {
        if (((ObjCClass*) CollAt (&Categories, I))->Implemented) {
            Any = 1;
        }
    }
    for (I = 0; I < CollCount (&Protocols); ++I) {
        if (((ObjCClass*) CollAt (&Protocols, I))->Used) {
            Any = 1;
        }
    }
    if (CollCount (&Strings) > 0) {
        Any = 1;                        /* oocc#189 */
        Import (&Done, xstrdup ("__OBJC_CLASS_NSConstantString"));
    }
    if (!Any) {
        DoneCollection (&Done);
        return;
    }

    /* The records' layout, and the runtime's constructor (comment 8073) */
    TS_AddLine (GS->Text, "\t.forceimport\t__objc_abi_3, __objc_cattab");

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
        ImportSels (&Done, &C->CDefs, 1);
        ImportSels (&Done, &C->IDefs, 1);
    }
    for (I = 0; I < CollCount (&Categories); ++I) {
        /* oocc#187: a category, exported (one implemented twice fails to
        ** link) and listed in ld65's table of categories (.CONDES type 6)
        */
        ObjCClass* K = CollAt (&Categories, I);
        char*      Sym;
        if (!K->Implemented) {
            continue;
        }
        Sym = CatName ("__OBJC_CATEGORY_", K);
        Line ("\t.export\t%s", Sym);
        Line ("\t.condes\t%s, 6", Sym);
        xfree (Sym);
        if (!K->Of->Implemented) {
            Import (&Done, MangledName ("__OBJC_CLASS_", K->Of->Name));
        }
        ImportSels (&Done, &K->CDefs, 1);
        ImportSels (&Done, &K->IDefs, 1);
    }
    for (I = 0; I < CollCount (&Protocols); ++I) {
        ObjCClass* P = CollAt (&Protocols, I);
        if (!P->Used) {
            continue;
        }
        ImportSels (&Done, &P->IDecls, 0);
        ImportSels (&Done, &P->CDecls, 0);
        ImportSels (&Done, &P->OIDecls, 0);
        ImportSels (&Done, &P->OCDecls, 0);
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

        /* A root's metaclass's superclass is the root (oocc#188): a class
        ** answers the root's instance methods
        */
        Line ("%s:", Meta);
        Record (RootMeta, SuperMeta != 0? SuperMeta : Cls, Name, CollCount (&C->CDefs)? CM : 0, CollCount (&C->CDefs), 0, State, 0, 0);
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
        Sym = MangledName ("__OBJC_PROTOS_", C->Name);
        ProtoList (Sym, &C->Protos);
        xfree (Sym);
    }

    /* oocc#187: each category's record (30 bytes): its class, its name, its
    ** instance methods and their count, its class methods and theirs, its
    ** state, the protocols it adds and their count; then its lists and name
    */
    for (I = 0; I < CollCount (&Categories); ++I) {
        ObjCClass* K = CollAt (&Categories, I);
        char*      Sym;
        char*      IM;
        char*      CM;
        char*      Protos;
        if (!K->Implemented) {
            continue;
        }
        IM = CatName ("__OBJC_CATIM_", K);
        CM = CatName ("__OBJC_CATCM_", K);
        Protos = CatName ("__OBJC_CATPROTOS_", K);
        Sym = CatName ("__OBJC_CATEGORY_", K);
        Line ("%s:", Sym);
        xfree (Sym);
        Sym = MangledName ("__OBJC_CLASS_", K->Of->Name);
        Far (Sym);
        xfree (Sym);
        Sym = CatName ("__OBJC_CATNAME_", K);
        Far (Sym);
        xfree (Sym);
        Far (CollCount (&K->IDefs)? IM : 0);
        TS_AddLine (GS->Text, "\t.word\t%u", CollCount (&K->IDefs));
        Far (CollCount (&K->CDefs)? CM : 0);
        TS_AddLine (GS->Text, "\t.word\t%u", CollCount (&K->CDefs));
        Sym = CatName ("__OBJC_CATSTATE_", K);
        Far (Sym);
        xfree (Sym);
        Far (CollCount (&K->Protos)? Protos : 0);
        TS_AddLine (GS->Text, "\t.word\t%u", CollCount (&K->Protos));
        MethodList (IM, &K->IDefs);
        MethodList (CM, &K->CDefs);
        ProtoList (Protos, &K->Protos);
        Sym = CatName ("__OBJC_CATNAME_", K);
        Line ("%s:", Sym);
        xfree (Sym);
        Line ("\t.asciiz\t\"%s\"", K->Name);
        xfree (IM);
        xfree (CM);
        xfree (Protos);
    }

    /* oocc#187: each protocol's record (42 bytes), this file's own copy, not
    ** exported: isa (0), its name, the protocols it adopts and their count,
    ** its selectors and their count (required instance methods, required
    ** class methods, optional instance methods, optional class methods), the
    ** record's size and its flags (none); then its lists and name
    */
    for (I = 0; I < CollCount (&Protocols); ++I) {
        ObjCClass* P = CollAt (&Protocols, I);
        char*      Sym;
        if (!P->Used) {
            continue;
        }
        Sym = MangledName ("__OBJC_PROTOCOL_", P->Name);
        Line ("%s:", Sym);
        xfree (Sym);
        Far (0);
        Sym = MangledName ("__OBJC_PNAME_", P->Name);
        Far (Sym);
        xfree (Sym);
        Sym = CollCount (&P->Protos)? MangledName ("__OBJC_PPROTOS_", P->Name) : 0;
        Far (Sym);
        xfree (Sym);
        TS_AddLine (GS->Text, "\t.word\t%u", CollCount (&P->Protos));
        FarList ("__OBJC_PIM_", P, &P->IDecls);
        FarList ("__OBJC_PCM_", P, &P->CDecls);
        FarList ("__OBJC_POIM_", P, &P->OIDecls);
        FarList ("__OBJC_POCM_", P, &P->OCDecls);
        TS_AddLine (GS->Text, "\t.word\t42, 0");
        Sym = MangledName ("__OBJC_PPROTOS_", P->Name);
        ProtoList (Sym, &P->Protos);
        xfree (Sym);
        SelList ("__OBJC_PIM_", P, &P->IDecls);
        SelList ("__OBJC_PCM_", P, &P->CDecls);
        SelList ("__OBJC_POIM_", P, &P->OIDecls);
        SelList ("__OBJC_POCM_", P, &P->OCDecls);
        Sym = MangledName ("__OBJC_PNAME_", P->Name);
        Line ("%s:", Sym);
        xfree (Sym);
        Line ("\t.asciiz\t\"%s\"", P->Name);
    }

    /* oocc#189: each @"..." literal's record, an NSString's instance (10
    ** bytes in MEDIUM, 12 in LARGE): isa (NSConstantString's class),
    ** __retainCount (2, 0), __length (2), __bytes (a data pointer, 2 bytes
    ** in MEDIUM, 4 in LARGE); then, in RODATA, its bytes and a '\0'
    */
    for (I = 0; I < CollCount (&Strings); ++I) {
        const StrBuf* S = CollConstAt (&Strings, I);
        char          Sym[40];
        sprintf (Sym, "__OBJC_STR_%u:", I);
        Line ("%s", Sym);
        Far ("__OBJC_CLASS_NSConstantString");
        TS_AddLine (GS->Text, "\t.word\t0, %u", SB_GetLen (S));
        if (DataModelLarge) {
            TS_AddLine (GS->Text, "\t.faraddr\t__OBJC_STRB_%u", I);
            TS_AddLine (GS->Text, "\t.byte\t0");
        } else {
            TS_AddLine (GS->Text, "\t.addr\t__OBJC_STRB_%u", I);
        }
    }
    if (CollCount (&Strings) > 0) {
        TS_AddLine (GS->Text, ".segment\t\"RODATA\"");
        for (I = 0; I < CollCount (&Strings); ++I) {
            const StrBuf* S = CollConstAt (&Strings, I);
            const unsigned char* P = (const unsigned char*) SB_GetConstBuf (S);
            unsigned      J;
            char          L[16 * 5 + 16];
            TS_AddLine (GS->Text, "__OBJC_STRB_%u:", I);
            for (J = 0; J < SB_GetLen (S); ++J) {
                sprintf (L + (J % 16 == 0? 0 : strlen (L)), J % 16 == 0? "\t.byte\t$%02X" : ", $%02X", P[J]);
                if (J % 16 == 15 || J + 1 == SB_GetLen (S)) {
                    Line ("%s", L);
                }
            }
            TS_AddLine (GS->Text, "\t.byte\t0");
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

    /* oocc#187: each category's state, the next category of its class
    ** (linked before main())
    */
    TS_AddLine (GS->Text, ".segment\t\"BSS\"");
    for (I = 0; I < CollCount (&Categories); ++I) {
        ObjCClass* K = CollAt (&Categories, I);
        char*      Sym;
        if (!K->Implemented) {
            continue;
        }
        Sym = CatName ("__OBJC_CATSTATE_", K);
        Line ("%s:", Sym);
        xfree (Sym);
        TS_AddLine (GS->Text, "\t.res\t4");
    }

    for (I = 0; I < CollCount (&Done); ++I) {
        xfree (CollAt (&Done, I));
    }
    DoneCollection (&Done);
}
