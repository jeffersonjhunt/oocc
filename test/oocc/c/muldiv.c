/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(b): 16-bit multiply, divide and modulo, signed and unsigned, by the runtime helpers and by constant
** powers of two. C's division rounds toward zero. Each check returns its own number; all pass: 42. expect: 42 */
int a = 1000, b = -7, c = 7, m1 = -1, z = 0;
unsigned ua = 60000u, ub = 7;

/* Review F2 and the owner's answer (a): /= and %= by a constant of a wider type are done in that type, as C's
** usual arithmetic conversions say (i /= 0x20000L once failed to assemble). The 6502 code divides in the target's
** type and gets most of these wrong (UPSTREAM-BUGS.md). */
static int op_eq_wider(void)
{
    int i = 1000, j = -1000, k = 1000;
    unsigned u = 60000u;
    unsigned char c = 200;
    signed char s = -100;
    i /= 0x20000L;          if (i != 0) return 1;
    j /= 65536L;            if (j != 0) return 2;
    k %= 0x20000L;          if (k != 1000) return 3;
    u /= 0x10000L;          if (u != 0) return 4;
    c /= 300;               if (c != 0) return 5;
    s %= 300;               if (s != -100) return 6;
    j = -1000;
    j /= 0x20000UL;         if (j != 0x7FFF) return 7;     /* as unsigned long, j is 0xFFFFFC18 */
    return 0;
}

/* oocc#92: the runtime's 8-bit fast paths, operands just under and over 256, each in both places (the multiply loops
** over the smaller operand; the divide takes 8 passes for a dividend below 256, but not by 0) */
unsigned u255 = 255, u256 = 256, u257 = 257, u3 = 3, u0 = 0;
int s255 = -255, s256 = -256;
static int edges(void)
{
    if (u255 * u255 != 65025u || u255 * u256 != 65280u || u256 * u255 != 65280u) return 1;
    if (u257 * u3 != 771 || u3 * u257 != 771 || u256 * u256 != 0 || u0 * u257 != 0 || u257 * u0 != 0) return 2;
    if (u255 / u3 != 85 || u255 % u3 != 0 || u256 / u3 != 85 || u256 % u3 != 1) return 3;
    if (u255 / u255 != 1 || u255 / u256 != 0 || u255 % u256 != 255 || u256 / u256 != 1 || u256 % u255 != 1) return 4;
    if (u3 / u255 != 0 || u3 % u255 != 3 || u255 / u257 != 0 || u257 / u255 != 1) return 5;
    if (s255 / (int) u3 != -85 || s256 / (int) u3 != -85 || s256 % (int) u3 != -1 || s255 % (int) u257 != -255) return 6;
    if (u255 / u0 != 0xFFFFu || u255 % u0 != 255 || u3 / u0 != 0xFFFFu) return 7;   /* by 0: rt816.s's own answer */
    return 0;
}

int main(void)
{
    if (a * c != 7000) return 1;
    if (a * b != -7000) return 2;
    if (b * b != 49) return 3;
    if (ua * 2 != 54464u) return 4;
    if (a / c != 142 || a % c != 6) return 5;
    if (a / b != -142 || a % b != 6) return 6;
    if (-a / c != -142 || -a % c != -6) return 7;
    if (-a / b != 142 || -a % b != -6) return 8;
    if (ua / ub != 8571 || ua % ub != 3) return 9;
    if (b / 2 != -3 || b / 4 != -1 || b / 8 != 0) return 10;
    if (-a / 16 != -62) return 11;
    if (ua / 16 != 3750) return 12;
    if (b * 4 != -28) return 13;
    if (z * a != 0 || a * m1 != -1000) return 14;
    if (b % 4 != -3) return 15;
    if (ua % 16u != 0) return 16;
    if (op_eq_wider ()) return 17;
    if (edges ()) return 18;
    return 42;
}
