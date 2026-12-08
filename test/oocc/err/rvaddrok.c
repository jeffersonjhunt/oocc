/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, H4-H6 (plans/rvalue-addr.md): rvaddr.c's expressions read, not assigned to or taken the address of, which
** must compile (test/oocc/run.sh) with no message: a struct "?:", call and assignment as an assignment's source;
** sizeof of a member that isn't a bit-field, and a bit-field read; an array member's element and its address, and
** the array as a pointer; a comma's result read. */
struct s1 { char x; };
struct s3 { char x[3]; };
struct s4 { int x; int y; };
struct s6 { long x; int y; };
struct b1 { unsigned char a : 3; unsigned char k; };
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
long l;
unsigned n;
unsigned char *pc;
unsigned char (*pa)[4];
struct s4 f4(void) { return a4; }
struct b2 fb2(void) { return B2; }
struct a4 fa4(void) { return A; }

void h4(void)
{
    t6 = (c ? a6 : b6);
    t6 = c ? a6 : b6;
    t3 = (c ? a3 : b3);
    t1 = (c ? a1 : b1);
    t4 = c ? a4 : b4;
    t4 = f4();
    t6 = (a6 = b6);
    for (; c; t6 = c ? a6 : b6) {
    }
}

void h5(void)
{
    n = sizeof((c ? B1 : C1).k);
    n = sizeof((c ? B2 : C2));
    n = (c ? B2 : C2).a;
    n = fb2().b;
    l = (c ? U : V).f;
    n = sizeof((c ? U : V).f + 1);
}

void h6(void)
{
    n = (c ? A : B).arr[1];
    n = *(++c, A).arr;
    n = fa4().arr[x];
    n = (A = B).arr[3];
    n = (c ? A6 : B6).arr[5];
    pc = &(c ? A : B).arr[2];
    pc = (++c, A6).arr;
    pa = &A.arr;
    x = (++c, x) + 5;
    n = (++c, x);
    p = (++c, &x);
}
