/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, struct rvalues (plans/struct-rvalue.md, N4 (b)): a member of a struct that is no lvalue (a "?:"'s result, a
** function's, an assignment's value, a comma's result) is no lvalue either (C11 6.5.2.3), so an assignment, a
** compound assignment, ++, -- and & on it are errors. cc65 refused them for a struct carried as a basic type (4
** bytes here) from a "?:", a call and an assignment, but accepted them for a 6-byte struct from a "?:" (its operands
** not loaded, the result unused: it stored through what the primary held) or an assignment (it stored to s6), and
** for any struct from a comma (it stored to the struct). test/oocc/run.sh compiles this and requires one error on
** each line marked ERR, and no other; structrvok.c reads the same members and must compile.
** Seen to fail against the compiler before the fix (main abff4c2a2), both models, plain and -O, each line compiled
** alone: no error on the lines of the 6-byte struct's "?:" (but &) and assignment, and of both structs' comma; and
** & on the 4-byte struct's member from a "?:", a call or an assignment stopped the compiler after its error
** ("Internal compiler error: Unknown address type"), as &f() does. */
struct s4 { int x; int y; };
struct s6 { long x; int y; };
struct s4 a4, b4;
struct s6 a6, b6;
int c, *p;
struct s4 f4(void) { return a4; }

void t4(void)
{
    (c ? a4 : b4).y = 5;            /* ERR */
    (c ? a4 : b4).y += 5;           /* ERR */
    (c ? a4 : b4).y++;              /* ERR */
    --(c ? a4 : b4).y;              /* ERR */
    p = &(c ? a4 : b4).y;           /* ERR */
    f4().y = 5;                     /* ERR */
    f4().y += 5;                    /* ERR */
    f4().y++;                       /* ERR */
    --f4().y;                       /* ERR */
    p = &f4().y;                    /* ERR */
    (a4 = b4).y = 5;                /* ERR */
    (a4 = b4).y += 5;               /* ERR */
    (a4 = b4).y++;                  /* ERR */
    --(a4 = b4).y;                  /* ERR */
    p = &(a4 = b4).y;               /* ERR */
    (++c, a4).y = 5;                  /* ERR */
    (++c, a4).y += 5;                 /* ERR */
    (++c, a4).y++;                    /* ERR */
    --(++c, a4).y;                    /* ERR */
    p = &(++c, a4).y;                 /* ERR */
}

void t6(void)
{
    (c ? a6 : b6).y = 5;            /* ERR */
    (c ? a6 : b6).y += 5;           /* ERR */
    (c ? a6 : b6).y++;              /* ERR */
    --(c ? a6 : b6).y;              /* ERR */
    p = &(c ? a6 : b6).y;           /* ERR */
    (a6 = b6).y = 5;                /* ERR */
    (a6 = b6).y += 5;               /* ERR */
    (a6 = b6).y++;                  /* ERR */
    --(a6 = b6).y;                  /* ERR */
    p = &(a6 = b6).y;               /* ERR */
    (++c, a6).y = 5;                  /* ERR */
    (++c, a6).y += 5;                 /* ERR */
    (++c, a6).y++;                    /* ERR */
    --(++c, a6).y;                    /* ERR */
    p = &(++c, a6).y;                 /* ERR */
}
