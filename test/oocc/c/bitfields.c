/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(c): bit-fields, signed and unsigned, within a byte and across byte boundaries, in int and long units:
** read, written, tested and used in compound assignments. Each check returns its own number; all pass: 42.
** expect: 42 */
struct bits {
    unsigned a : 3;
    signed   b : 5;
    unsigned c : 6;                 /* crosses into the second byte */
    signed   d : 2;
};
struct lbits {
    unsigned long e : 20;           /* crosses the words */
    signed long   f : 12;
};

struct bits gb;
struct lbits gl;

int main(void)
{
    struct bits b;
    int r;
    b.a = 5; b.b = -9; b.c = 45; b.d = -2;
    if (b.a != 5 || b.b != -9 || b.c != 45 || b.d != -2) return 1;
    b.a = 9;                        /* truncated to 3 bits */
    if (b.a != 1) return 2;
    b.b = 15;
    if (b.b != 15 || b.c != 45) return 3;
    b.c += 20;                      /* 65 wraps to 1 in 6 bits */
    if (b.c != 1 || b.b != 15 || b.d != -2) return 4;
    if (!b.a) return 5;
    b.a = 0;
    if (b.a) return 6;
    gb = b;
    if (gb.b != 15 || gb.d != -2) return 7;
    gl.e = 0xABCDEUL;
    gl.f = -1000;
    if (gl.e != 0xABCDEUL || gl.f != -1000) return 8;
    gl.e += 0x00022UL;
    if (gl.e != 0xABD00UL || gl.f != -1000) return 9;
    gl.f = 2047;
    if (gl.f != 2047 || gl.e != 0xABD00UL) return 10;
    if (!gl.f || !gl.e) return 11;
    r = b.b + gb.d;
    if (r != 13) return 12;
    return 42;
}
