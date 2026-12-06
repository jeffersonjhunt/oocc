/* oocc C1(c): structs used as values by the native back end (--native816): assignment,
** passing and returning by value (sizes 1, 2, 4 bytes supported), struct copies through
** pointers, struct inside struct, array of structs indexed by variable. Each check
** returns its own number; all pass: 42. expect: 42
** Note: cc65 refuses sizes 3, 5, 7 for passing/returning (Error: Function return type
** 'struct X' of size N is unsupported, Error: Passing 'struct X' of this size (N) by
** value is not supported). */
struct s1 { char a; };
struct s2 { int a; };
struct s4 { long a; };
struct with_inner { char x; struct s2 y; char z; };
struct s4b { int a, b; };

static struct s1 pass_s1_first(struct s1 s, int i) { return s; }
static struct s1 pass_s1_later(int i, struct s1 s) { return s; }
static struct s2 pass_s2_first(struct s2 s, int i) { return s; }
static struct s2 pass_s2_later(int i, struct s2 s) { return s; }
static struct s4 pass_s4_first(struct s4 s, int i) { return s; }
static struct s4 pass_s4_later(int i, struct s4 s) { return s; }

static struct s1 ret_s1(void) { struct s1 s = {0x12}; return s; }
static struct s2 ret_s2(void) { struct s2 s = {0x3456}; return s; }
static struct s4 ret_s4(void) { struct s4 s = {0x789ABCDEUL}; return s; }

static struct s4b ret_s4b(void) { struct s4b s = {0x12, 0x3456}; return s; }

int main(void)
{
    struct s1 a1, b1;
    struct s2 a2, b2;
    struct s4 a4, b4;
    struct with_inner aw, bw;
    struct s4b a4b, b4b;
    int idx;
    struct s1 arr1[2];
    struct s2 arr2[2];
    struct s4 arr4[2];
    struct s1 *p, *q;
    struct s2 *p2, *q2;
    struct s4 *p4, *q4;
    struct s1 callee, caller;
    struct s2 callee2, caller2;
    struct s4 callee4, caller4;

    a1.a = 0x12;
    b1 = a1;
    if (b1.a != 0x12) return 1;

    a2.a = 0x3456;
    b2 = a2;
    if (b2.a != 0x3456) return 2;

    a4.a = 0x789ABCDEUL;
    b4 = a4;
    if (b4.a != 0x789ABCDEUL) return 3;

    b1 = pass_s1_first(a1, 99);
    if (b1.a != 0x12) return 4;

    b1 = pass_s1_later(99, a1);
    if (b1.a != 0x12) return 5;

    b2 = pass_s2_first(a2, 99);
    if (b2.a != 0x3456) return 6;

    b2 = pass_s2_later(99, a2);
    if (b2.a != 0x3456) return 7;

    b4 = pass_s4_first(a4, 99);
    if (b4.a != 0x789ABCDEUL) return 8;

    b4 = pass_s4_later(99, a4);
    if (b4.a != 0x789ABCDEUL) return 9;

    b1 = ret_s1();
    if (b1.a != 0x12) return 10;

    b2 = ret_s2();
    if (b2.a != 0x3456) return 11;

    b4 = ret_s4();
    if (b4.a != 0x789ABCDEUL) return 12;

    b4b = ret_s4b();
    if (b4b.a != 0x12 || b4b.b != 0x3456) return 13;

    aw.x = 0x12;
    aw.y.a = 0x3456;
    aw.z = 0x78;
    bw = aw;
    if (bw.x != 0x12 || bw.y.a != 0x3456 || bw.z != 0x78) return 14;

    a1.a = 0x12;
    b1.a = 0x34;
    arr1[0] = a1;
    arr1[1] = b1;
    idx = 1;
    b1 = arr1[idx];
    if (b1.a != 0x34) return 15;

    a2.a = 0x1234;
    b2.a = 0x5678;
    arr2[0] = a2;
    arr2[1] = b2;
    idx = 0;
    b2 = arr2[idx];
    if (b2.a != 0x1234) return 16;

    a4.a = 0x12345678UL;
    b4.a = 0x9ABCDEF0UL;
    arr4[0] = a4;
    arr4[1] = b4;
    idx = 1;
    b4 = arr4[idx];
    if (b4.a != 0x9ABCDEF0UL) return 17;

    a1.a = 0x12;
    p = &a1;
    q = &b1;
    *q = *p;
    if (b1.a != 0x12) return 18;

    a2.a = 0x1234;
    b2.a = 0x5678;
    p2 = &a2;
    q2 = &b2;
    *q2 = *p2;
    if (b2.a != 0x1234) return 19;

    a4.a = 0x12345678UL;
    b4.a = 0x9ABCDEF0UL;
    p4 = &a4;
    q4 = &b4;
    *q4 = *p4;
    if (b4.a != 0x12345678UL) return 20;

    callee.a = 0x12;
    caller = callee;
    callee.a = 0x34;
    if (caller.a != 0x12) return 21;

    callee2.a = 0x1234;
    caller2 = callee2;
    callee2.a = 0x5678;
    if (caller2.a != 0x1234) return 22;

    callee4.a = 0x12345678UL;
    caller4 = callee4;
    callee4.a = 0x9ABCDEF0UL;
    if (caller4.a != 0x12345678UL) return 23;

    if (ret_s1().a != 0x12) return 24;

    if (ret_s2().a != 0x3456) return 25;

    if (ret_s4().a != 0x789ABCDEUL) return 26;

    return 42;
}
