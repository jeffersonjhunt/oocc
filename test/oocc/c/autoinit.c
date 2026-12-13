/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 1.5: initialisers of automatic aggregates that aren't constant. A struct or union from an expression of its
** type (a variable, "*p", an array element, a call's result of 2 and of 7 bytes, a "?:", an assignment); and braced
** lists whose elements aren't constant: a struct's members (a pointer, an int, a char between two others, a long),
** nested braces, an array of ints, longs, chars and pointers, constant and computed elements mixed, the rest zero,
** a union's first member, a struct of 64 bytes with one computed element. Each is made again on each pass of a loop
** with other values, and stays right; the bytes around each object are untouched. Each check returns its own
** number; all pass: 42. expect: 42 */

struct cap { const char* name; int v; };
struct s2 { int a; };
struct s7 { int a, b, c; char d; };
struct mix { char lo; char mid; char hi; long l; };
struct nest { struct cap c; int arr[3]; };
union u { int i; char c[2]; };
struct big { char c[60]; int last; };

static struct s2 mk2 (int i) { struct s2 s; s.a = i * 3; return s; }
static struct s7 mk7 (int i) { struct s7 s; s.a = i; s.b = i + 1; s.c = i + 2; s.d = (char) (i + 3); return s; }
static int twice (int i) { return i * 2; }

static int check (int k)
{
    const char* name = "abc";
    char guard1 = 0x11;
    struct cap K = { name, k };
    char guard2 = 0x22;
    struct s7 g7 = mk7 (k), *p = &g7;
    struct s7 arr7[2];
    struct s7 a = g7;
    struct s7 b = *p;
    struct s7 c;
    struct s7 d = k & 1 ? a : mk7 (k + 10);
    struct s7 e = (c = a);
    struct s2 f = mk2 (k);
    struct s2 h = f;
    struct mix m = { 1, (char) k, 3, k * 100000L };
    struct nest n = { { name + 1, twice (k) }, { k, 5, k + 1 } };
    int ia[5] = { k, 2, twice (k) };
    long la[3] = { k, 70000L, -k };
    char ca[4] = { (char) k, 'x', (char) (k + 1) };
    const char* pa[2] = { name, name + 2 };
    union u un = { k + 7 };
    struct big bg = { { 1, 2, (char) k }, twice (k) };
    int i;

    arr7[0] = mk7 (1);
    arr7[1] = mk7 (k);
    i = 1;
    {
        struct s7 fromarr = arr7[i];
        if (fromarr.a != k || fromarr.d != (char) (k + 3)) return 1;
    }
    if (K.name != name || K.v != k || guard1 != 0x11 || guard2 != 0x22) return 2;
    if (a.a != k || a.b != k + 1 || a.c != k + 2 || a.d != (char) (k + 3)) return 3;
    if (b.a != k || b.d != (char) (k + 3)) return 4;
    if (d.a != ((k & 1) ? k : k + 10)) return 5;
    if (e.c != k + 2 || c.c != k + 2) return 6;
    if (f.a != k * 3 || h.a != k * 3) return 7;
    if (m.lo != 1 || m.mid != (char) k || m.hi != 3 || m.l != k * 100000L) return 8;
    if (n.c.name != name + 1 || n.c.v != 2 * k || n.arr[0] != k || n.arr[1] != 5 || n.arr[2] != k + 1) return 9;
    if (ia[0] != k || ia[1] != 2 || ia[2] != 2 * k || ia[3] != 0 || ia[4] != 0) return 10;
    if (la[0] != k || la[1] != 70000L || la[2] != -k) return 11;
    if (ca[0] != (char) k || ca[1] != 'x' || ca[2] != (char) (k + 1) || ca[3] != 0) return 12;
    if (pa[0] != name || pa[1] != name + 2) return 13;
    if (un.i != k + 7) return 14;
    if (bg.c[0] != 1 || bg.c[1] != 2 || bg.c[2] != (char) k || bg.c[3] != 0 || bg.c[59] != 0) return 15;
    if (bg.last != 2 * k) return 16;
    return 0;
}

int main (void)
{
    int k, r;
    for (k = 1; k < 40; k += 3) {
        r = check (k);
        if (r != 0) {
            return r;
        }
    }
    return 42;
}
