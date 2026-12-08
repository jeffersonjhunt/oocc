/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, unit 3's review U3R-3 (plans/clean-fork.md): the address of an object declared register, or of a part of
** one, is refused (C11 6.5.3.2), and so is an array of one becoming a pointer (6.3.2.1), as gcc refuses them: "Cannot
** take the address of a register variable". test/oocc/run.sh compiles this and requires that error on each line
** marked ERR and no other message. Natively a register object is an auto, and cc65's error went with the 6502
** register variables: main and this unit's first build compiled every line silently. Subscripting a register array
** and sizeof of one are allowed (gcc's extension), on the unmarked lines. */
struct s { int a; int b[2]; };
int g(int *p);
int f1(void) { register int x = 1; int *p = &x; return *p; } /* ERR */
int f2(register int y) { int *p = &y; return *p; } /* ERR */
int f3(void) { register struct s t; int *p = &t.a; return *p; } /* ERR */
int f4(void) { register struct s t; struct s *q = &t; return q->a; } /* ERR */
int f5(void) { register int a[3]; return g(a); } /* ERR */
int f6(void) { register struct s t; int *p = t.b; return *p; } /* ERR */
int f7(void) { register int a[3]; int (*q)[3] = &a; return (*q)[0]; } /* ERR */
int f8(void) { register int a[3]; register struct s t; a[1] = 2; t.b[0] = 1; return a[1] + t.b[0] + sizeof a; }
int f9(void) { register int *p = 0; int *q = &p[1]; return q != 0; }
