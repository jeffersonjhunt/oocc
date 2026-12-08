/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, struct rvalues (plans/struct-rvalue.md, N4 (b)): structrv.c's members read, not stored to, which must
** compile (test/oocc/run.sh), with no warning; and an object reached through a member that is a pointer, which is
** an lvalue, stored to. */
struct s4 { int x; int y; };
struct s6 { long x; int y; int *q; };
struct s4 a4, b4;
struct s6 a6, b6;
int c, v, *p;
struct s4 f4(void) { return a4; }

void t4(void)
{
    v = (c ? a4 : b4).y;
    v += (c ? a4 : b4).y + 5;
    v = f4().y;
    v += f4().y + 5;
    v = (a4 = b4).y;
    v += (a4 = b4).y + 5;
    v = (++c, a4).y;
    v += (++c, a4).y + 5;
}

void t6(void)
{
    v = (c ? a6 : b6).y;
    v += (c ? a6 : b6).y + 5;
    v = (a6 = b6).y;
    v += (a6 = b6).y + 5;
    v = (++c, a6).y;
    v += (++c, a6).y + 5;
    *(c ? a6 : b6).q = 1;
    (a6 = b6).q[1] = 2;
    ++*(++c, a6).q;
    p = &(c ? a6 : b6).q[2];
}
