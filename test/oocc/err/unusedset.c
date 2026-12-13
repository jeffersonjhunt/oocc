/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc (plans/unused-warn.md): natively a variable that is set but never read draws "Variable 'NAME' is set but never
** read", as gcc's -Wall, at the end of its scope. Each line marked WARN must give exactly that warning for each name
** it lists, and no other line any; WARN-EOF names a file-scope static, warned at the end of the file. The file
** compiles. test/oocc/run.sh checks it; unusedsetok.c holds what must not warn. A file-scope static initialised and
** never named again keeps cc65's "is defined but never used" warning, and isn't here. From paren on (oocc#8, 1.0's
** review M1): a plain store whose value is unused in parentheses, on a comma's left, or last in a comma expression
** whose value is unused, as gcc 14's -Wunused-but-set-variable warns them. */
struct pt { int x; int y; };
static int fsset;                                       /* WARN-EOF fsset */
static struct pt fspt;                                  /* WARN-EOF fspt */
int g;
int use (int v);

void fsstore (void) { fsset = 1; fspt.y = g; }
void init (void) { int y = 2; }                         /* WARN y */
void assign (void) { int z; z = 3; }                    /* WARN z */
void ptr (void) { int a; int *p; p = &a; }              /* WARN p */
void bstatic (void) { static int s = 4; }               /* WARN s */
void bstatic2 (void) { static int s2; s2 = g; }         /* WARN s2 */
void member (void) { struct pt st; st.x = 1; }          /* WARN st */
void whole (void) { struct pt a = { 1, 2 }, b; b = a; } /* WARN b */
void elem (void) { int arr[4]; arr[0] = 1; arr[g] = 2; } /* WARN arr */
void elem2 (void) { int m[2][3]; m[1][2] = g; }         /* WARN m */
void inner (void) { struct { int k[3]; } s; s.k[1] = 4; }   /* WARN s */
void chain (void) { int c1, c2; c1 = c2 = g; }          /* WARN c1 */
void twice (void) { long l = 1; l = 2; l = g; }         /* WARN l */
void reg (void) { register int r; r = g; }              /* WARN r */
void block (void) { use (g); { char c = 'c'; } }        /* WARN c */
void both (void) { int u1 = 1, u2; u2 = u1; }           /* WARN u2 */
void paren (void) { int a; (a = g); }                   /* WARN a */
void paren2 (void) { int a; ((a = g)); }                /* WARN a */
void commal (void) { int a; (a = g), use (g); }         /* WARN a */
void commav (void) { int a, b; b = (a = g, 3); use (b); }   /* WARN a */
void commain (void) { int a; (a = g, use (g)); }        /* WARN a */
void commar (void) { int a; (use (g), (a = g)); }       /* WARN a */
void forinit (void) { int a, i; for ((a = g), i = 0; i < 3; ++i) { } }  /* WARN a */
void forinc (void) { int a, i; for (i = 0; i < 3; (a = g), ++i) { } }   /* WARN a */
void whilec (void) { int a; while ((a = g), g) { } }    /* WARN a */
void member2 (void) { struct pt st; (st.x = g), use (g); }  /* WARN st */
