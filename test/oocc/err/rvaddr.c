/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, H4-H6 (plans/rvalue-addr.md): what isn't an lvalue, refused. test/oocc/run.sh compiles this and requires one
** error on each line marked ERR, and no other message; rvaddrok.c reads the same expressions and must compile.
** - H4: a struct "?:" (or call, or assignment) assigned to. cc65 gave "Assignment to rvalue", then copied to it,
**   and a struct carried by its address (3 or 6 bytes here) stopped the compiler: "Internal compiler error: Unknown
**   address type" (UPSTREAM-BUGS.md).
** - H5: sizeof of a bit-field of a struct of 1, 2 or 4 bytes that is no lvalue. The struct rvalues unit (N4) made
**   such a member a value of its promoted type, which sizeof took (this project's own regression).
** - H6: & of an array member of a struct that is no lvalue, and a comma's result used as an lvalue (C11 6.5.17): =,
**   op=, ++, -- and &. cc65 accepted them (UPSTREAM-BUGS.md).
** Seen to fail against the compiler before the fix (main 884e97770), both models, plain and -O, each line alone: H4's
** lines of the 3- and 6-byte structs stopped the compiler after their error; H5's and H6's gave no error (the u21
** one stopped it, H3). The other H4 lines (1- and 4-byte structs, a call, an assignment) passed, one error each,
** and are there beside them. */
struct s1 { char x; };
struct s3 { char x[3]; };
struct s4 { int x; int y; };
struct s6 { long x; int y; };
struct b1 { unsigned char a : 3; };
struct b2 { unsigned a : 3; signed b : 5; };
struct u21 { unsigned char c; unsigned long f : 21; };
struct a4 { unsigned char arr[4]; };
struct a6 { unsigned char arr[6]; };
struct s1 a1, b1, t1;
struct s3 a3, b3, t3;
struct s4 a4, b4, t4;
struct s6 a6, b6, t6;
struct b1 B1, C1;
struct b2 B2, C2;
struct u21 U, V;
struct a4 A, B;
struct a6 A6, B6;
int c, x, *p;
unsigned n;
unsigned char (*pa)[4];
unsigned char (*pa6)[6];
struct s4 f4(void) { return a4; }
struct b2 fb2(void) { return B2; }
struct a4 fa4(void) { return A; }

void h4(void)
{
    (c ? a6 : b6) = t6;             /* ERR */
    c ? a6 : b6 = t6;               /* ERR */
    (c ? a3 : b3) = t3;             /* ERR */
    c ? a3 : b3 = t3;               /* ERR */
    (c ? a4 : b4) = t4;             /* ERR */
    c ? a4 : b4 = t4;               /* ERR */
    (c ? a1 : b1) = t1;             /* ERR */
    f4() = t4;                      /* ERR */
    (a6 = b6) = t6;                 /* ERR */
    for (; c; c ? a6 : b6 = t6) { } /* ERR */
}

void h5(void)
{
    n = sizeof((c ? B2 : C2).a);    /* ERR */
    n = sizeof((c ? B2 : C2).b);    /* ERR */
    n = sizeof(fb2().b);            /* ERR */
    n = sizeof((c ? B1 : C1).a);    /* ERR */
    n = sizeof((c ? U : V).f);      /* ERR */
    n = sizeof(((c ? B2 : C2).a));  /* ERR */
}

void h6(void)
{
    pa = &(c ? A : B).arr;          /* ERR */
    pa = &(++c, A).arr;             /* ERR */
    pa = &fa4().arr;                /* ERR */
    pa = &(A = B).arr;              /* ERR */
    pa6 = &(c ? A6 : B6).arr;       /* ERR */
    pa6 = &(++c, A6).arr;           /* ERR */
    pa6 = &(A6 = B6).arr;           /* ERR */
    (++c, x) = 5;                   /* ERR */
    (++c, x) += 2;                  /* ERR */
    (++c, x)++;                     /* ERR */
    (++c, x)--;                     /* ERR */
    ++(++c, x);                     /* ERR */
    --(++c, x);                     /* ERR */
    p = &(++c, x);                  /* ERR */
}
