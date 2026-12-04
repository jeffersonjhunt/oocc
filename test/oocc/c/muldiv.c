/* oocc C1(b): 16-bit multiply, divide and modulo, signed and unsigned, by the runtime helpers and by constant
** powers of two. C's division rounds toward zero. Each check returns its own number; all pass: 42. expect: 42 */
int a = 1000, b = -7, c = 7, m1 = -1, z = 0;
unsigned ua = 60000u, ub = 7;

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
    /* Review F2: an int divided by a long power of 2 beyond 16 bits must still build (adc #$1FFFE did not
    ** assemble); its value is the open question in plans/c1c-long.md, so it isn't checked here */
    b /= 0x20000L;
    return 42;
}
