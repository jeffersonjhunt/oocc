/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C3(b): a call to a function of one parameter, by name, passes its argument in A with no frame
** (src/cc65/expr.c's FunctionArgList816): the argument's value, not what a deferred increment or decrement
** leaves after it (f(i++), f(*p++), f(l--), f(c++) for a char), X kept as well as A for a 4-byte argument (a long
** whose increment carries into its high word, a function pointer picked by l++); an argument that is itself such
** a call; and the stack the same after each (a call through a pointer keeps its frame, and is checked beside them).
** expect: 42 */
static int id(int v) { return v; }
static long idl(long v) { return v; }
static int idc(char c) { return c; }
static int twice(int v) { return 2 * v; }
static int ret7(void) { return 7; }
static int ret9(void) { return 9; }
static int callf(int (*f)(void)) { return f(); }
static int (*const fpa[2])(void) = { ret7, ret9 };

int main(void)
{
    int i = 5, a[3] = { 7, 8, 9 }, *p = a;
    long l = 100000L;
    char c = 'x';
    int (*fp)(int) = id;

    if (id(i++) != 5 || i != 6) return 1;
    if (id(i--) != 6 || i != 5) return 2;
    if (id(++i) != 6 || i != 6) return 3;
    if (id(*p++) != 7 || p != a + 1) return 4;
    if (idl(l--) != 100000L || l != 99999L) return 5;
    if (idl(l++ + 1) != 100000L || l != 100000L) return 6;
    if (idc(c++) != 'x' || c != 'y') return 7;
    if (id(twice(i++)) != 12 || i != 7) return 8;
    if (twice(id(*p++) + id(*p)) != 34) return 9;
    if (fp(i++) != 7 || i != 8) return 10;
    l = 0xFFFFL;
    if (idl(l++) != 0xFFFFL || l != 0x10000L) return 11;
    if (idl(l--) != 0x10000L || l != 0xFFFFL) return 12;
    l = 0;
    if (callf(fpa[l++]) != 7 || l != 1) return 13;
    if (callf(fpa[l--]) != 9 || l != 0) return 14;
    return 42;
}
