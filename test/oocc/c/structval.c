/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: structs used as values by the native back end. Structs of 1, 2, 3, 4, 5 and 7 bytes assigned (s = t),
** copied through pointers (*p = *q) and into an array element indexed by a variable, every field checked and the
** neighbouring element checked untouched (a copy one byte too long shows only there); structs of 1, 2 and 4 bytes
** passed by value as the first argument (in registers) and as a later one (on the stack), returned and used
** directly (f().a); a callee changing its by-value copy leaves the caller's alone; a struct inside a struct.
** cc65 refuses passing and returning the other sizes by value ("Passing 'struct s3' of this size (3) by value is
** not supported", "Function return type 'struct s3' of size 3 is unsupported"), so those are assigned and copied
** only. Each check returns its own number; all pass: 42. expect: 42 */
struct s1 { char a; };
struct s2 { int a; };
struct s3 { char a; int b; };
struct s4 { long a; };
struct s5 { long a; char b; };
struct s7 { int a, b, c; char d; };
struct in4 { char x; struct s2 y; char z; };            /* 4 bytes, a struct inside */

static struct s1 id1f(struct s1 s, int i) { s.a += i; return s; }
static struct s1 id1l(int i, struct s1 s) { s.a += i; return s; }
static struct s2 id2f(struct s2 s, int i) { s.a += i; return s; }
static struct s2 id2l(int i, struct s2 s) { s.a += i; return s; }
static struct s4 id4f(struct s4 s, int i) { s.a += i; return s; }
static struct s4 id4l(int i, struct s4 s) { s.a += i; return s; }
static struct in4 idin(int i, struct in4 s) { s.y.a += i; return s; }

static struct s1 mk1(void) { struct s1 s; s.a = 0x5A; return s; }
static struct s2 mk2(void) { struct s2 s; s.a = 0x3456; return s; }
static struct s4 mk4(void) { struct s4 s; s.a = 0x789ABCDEL; return s; }

/* the callee writes its copy; the caller's must not change */
static int clob1f(struct s1 s, int i) { s.a = 0x66; return s.a + i; }
static int clob1l(int i, struct s1 s) { s.a = 0x66; return s.a + i; }
static int clob2f(struct s2 s, int i) { s.a = 0x5678; return s.a + i; }
static int clob2l(int i, struct s2 s) { s.a = 0x5678; return s.a + i; }
static long clob4f(struct s4 s, int i) { s.a = 0x0BCDEF01L; return s.a + i; }
static long clob4l(int i, struct s4 s) { s.a = 0x0BCDEF01L; return s.a + i; }

struct s3 g3a, g3b;
struct s5 g5[2];
struct s7 g7[2];

int main(void)
{
    struct s1 a1, b1, r1[2];
    struct s2 a2, b2;
    struct s3 a3, b3, r3[2], *p3, *q3;
    struct s4 a4, b4;
    struct s5 a5, b5, *p5, *q5;
    struct s7 a7, b7, *p7, *q7;
    struct in4 w, v;
    int i;

    /* assignment, each size */
    a1.a = 0x12; b1.a = 0;
    b1 = a1;
    if (b1.a != 0x12) return 1;
    a2.a = 0x3456; b2.a = 0;
    b2 = a2;
    if (b2.a != 0x3456) return 2;
    a3.a = 0x12; a3.b = 0x3456; b3.a = 0; b3.b = 0;
    b3 = a3;
    if (b3.a != 0x12 || b3.b != 0x3456) return 3;
    a4.a = 0x789ABCDEL; b4.a = 0;
    b4 = a4;
    if (b4.a != 0x789ABCDEL) return 4;
    a5.a = 0x12345678L; a5.b = 0x9A; b5.a = 0; b5.b = 0;
    b5 = a5;
    if (b5.a != 0x12345678L || b5.b != 0x9A) return 5;
    a7.a = 0x1122; a7.b = 0x3344; a7.c = 0x5566; a7.d = 0x77; b7.a = b7.b = b7.c = 0; b7.d = 0;
    b7 = a7;
    if (b7.a != 0x1122 || b7.b != 0x3344 || b7.c != 0x5566 || b7.d != 0x77) return 6;

    /* through pointers, odd sizes (locals and globals) */
    p3 = &a3; q3 = &g3b;
    *q3 = *p3;
    if (g3b.a != 0x12 || g3b.b != 0x3456) return 7;
    g3a.a = 0x21; g3a.b = 0x6543;
    p3 = &g3a; q3 = &b3;
    *q3 = *p3;
    if (b3.a != 0x21 || b3.b != 0x6543) return 8;
    p5 = &a5; q5 = &b5; b5.a = 0; b5.b = 0;
    *q5 = *p5;
    if (b5.a != 0x12345678L || b5.b != 0x9A) return 9;
    p7 = &a7; q7 = &b7; b7.a = b7.b = b7.c = 0; b7.d = 0;
    *q7 = *p7;
    if (b7.a != 0x1122 || b7.b != 0x3344 || b7.c != 0x5566 || b7.d != 0x77) return 10;

    /* into an array element indexed by a variable: the copy, then the neighbour untouched */
    r1[1].a = 0x7E;
    i = 0;
    r1[i] = a1;
    if (r1[0].a != 0x12 || r1[1].a != 0x7E) return 11;
    r3[1].a = 0x7E; r3[1].b = 0x7EEF;
    i = 0;
    r3[i] = a3;
    if (r3[0].a != 0x12 || r3[0].b != 0x3456 || r3[1].a != 0x7E || r3[1].b != 0x7EEF) return 12;
    g5[1].a = 0x7EEEEEEFL; g5[1].b = 0x7E;
    i = 0;
    g5[i] = a5;
    if (g5[0].a != 0x12345678L || g5[0].b != 0x9A) return 13;
    if (g5[1].a != 0x7EEEEEEFL || g5[1].b != 0x7E) return 14;
    g7[1].a = 0x7EEF; g7[1].b = 0x7EEF; g7[1].c = 0x7EEF; g7[1].d = 0x7E;
    i = 0;
    g7[i] = a7;
    if (g7[0].a != 0x1122 || g7[0].b != 0x3344 || g7[0].c != 0x5566 || g7[0].d != 0x77) return 15;
    if (g7[1].a != 0x7EEF || g7[1].b != 0x7EEF || g7[1].c != 0x7EEF || g7[1].d != 0x7E) return 16;
    i = 1;
    b7 = g7[i];
    if (b7.a != 0x7EEF || b7.d != 0x7E) return 17;

    /* passed by value, first and later, and returned */
    b1 = id1f(a1, 1);
    if (b1.a != 0x13) return 18;
    b1 = id1l(2, a1);
    if (b1.a != 0x14) return 19;
    b2 = id2f(a2, 1);
    if (b2.a != 0x3457) return 20;
    b2 = id2l(2, a2);
    if (b2.a != 0x3458) return 21;
    b4 = id4f(a4, 0x22);
    if (b4.a != 0x789ABD00L) return 22;
    b4 = id4l(1, a4);
    if (b4.a != 0x789ABCDFL) return 23;
    w.x = 0x11; w.y.a = 0x2233; w.z = 0x44;
    v = idin(1, w);
    if (v.x != 0x11 || v.y.a != 0x2234 || v.z != 0x44) return 24;

    /* returned and used directly, and stored */
    if (mk1().a != 0x5A) return 25;
    if (mk2().a != 0x3456) return 26;
    if (mk4().a != 0x789ABCDEL) return 27;
    b4 = mk4();
    if (b4.a != 0x789ABCDEL) return 28;

    /* the callee changes its copy: the caller's is unchanged */
    if (clob1f(a1, 1) != 0x67) return 29;
    if (a1.a != 0x12) return 30;
    if (clob1l(1, a1) != 0x67) return 31;
    if (a1.a != 0x12) return 32;
    if (clob2f(a2, 1) != 0x5679) return 33;
    if (a2.a != 0x3456) return 34;
    if (clob2l(1, a2) != 0x5679) return 35;
    if (a2.a != 0x3456) return 36;
    if (clob4f(a4, 1) != 0x0BCDEF02L) return 37;
    if (a4.a != 0x789ABCDEL) return 38;
    if (clob4l(1, a4) != 0x0BCDEF02L) return 39;
    if (a4.a != 0x789ABCDEL) return 40;

    return 42;
}
