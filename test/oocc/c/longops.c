/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(c): long += and -= on locals, statics and through pointers; ++ and -- on longs; conversions between int
** and long both ways and on both sides of an operator; long arguments and results. Also C1(a)'s leftover: a char
** argument in a stacked slot is extended by the caller (the callee reads the whole slot: checks 17 and 18 test
** the native convention, not C, and the 6502 differs there). Each check returns its own number; all pass: 42.
** expect: 42 */
long gl = 0x0000FFFFL;
unsigned long gu = 0xFFFFFFFFUL;
int gi = -2;
signed char gsc = -1;
unsigned char guc = 1;
unsigned gui = 0xFFFE;

long twice(long a, long b) { return a + b; }
int arr[3];
int* getarr(void) { return arr; }
int slot_u(int a, unsigned char b) { (void) a; return *(int*) &b; }
int slot_s(int a, signed char b) { (void) a; return *(int*) &b; }

int main(void)
{
    long l = 0x00010000L;
    long* p = &l;
    static long sl = -1L;
    unsigned char uc = 200;
    signed char sc = -1;
    long big = 0x00010000L, k = 2;

    l -= 1;
    if (l != 0xFFFFL) return 1;
    l += 0x00010001L;
    if (l != 0x00020000L) return 2;
    *p += 0x0000FFFFL;
    if (l != 0x0002FFFFL) return 3;
    *p -= 0x00030000L;
    if (l != -1L) return 4;
    gl += 1;
    if (gl != 0x00010000L) return 5;
    gl -= gi;                               /* int converted to long */
    if (gl != 0x00010002L) return 6;
    sl += gl;
    if (sl != 0x00010001L) return 7;
    gu++;
    if (gu != 0) return 8;
    --gu;
    if (gu != 0xFFFFFFFFUL) return 9;
    l = gi;                                 /* sign-extended */
    if (l != -2L) return 10;
    l = gui;                                /* zero-extended */
    if (l != 0xFFFEL) return 11;
    if (gi + 0x00010000L != 0x0000FFFEL) return 12;     /* the int on the left, on the stack */
    if (gui + 0x00010000L != 0x0001FFFEL) return 13;
    if ((int) (gl + 1) != 3) return 14;
    if (twice(0x7FFFFFFFL, 1L) != (long) 0x80000000UL) return 15;
    if (twice(gi, -gi) != 0) return 16;
    if (slot_u(0, uc) != 200) return 17;
    if (slot_s(0, sc) != -1) return 18;
    l = 5;
    if (l++ != 5 || l != 6 || --l != 5) return 19;
    if (gi + big != 0x0000FFFEL) return 20;                /* the int on the stack, made long */
    if (gui + big != 0x0001FFFEL) return 21;
    arr[0] = 10; arr[1] = 20; arr[2] = 30;
    if (*(k + getarr ()) != 30) return 22;                  /* the long on the stack, made int */
    /* Review F1: a long constant plus a char variable: the carry and the sign reach the high word */
    if (-1L + uc != 199L) return 23;
    if (0x1FFFFL + guc != 0x20000L) return 24;
    if (0x10000L + sc != 0xFFFFL) return 25;
    if (0x10000L + gsc != 0xFFFFL) return 26;
    return 42;
}
