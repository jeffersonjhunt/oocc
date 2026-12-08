/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(b) review F1-F3: ++ and -- on a global or static char change that byte alone; the value of a compound
** assignment to a char is the char as stored (cut to 8 bits), wherever it is stored; a fixed address below $100
** is absolute, not direct page (which is D-relative). Each check returns its own number; all pass: 42.
** expect: 42 */
unsigned char gc = 255;
unsigned char after_gc = 7;
signed char gs = -128;
unsigned char after_gs = 9;
unsigned char g2 = 200;
int r;

int main(void)
{
    static unsigned char sc = 0;
    static unsigned char after_sc = 5;
    unsigned char c = 200;
    signed char s = 100;
    unsigned char buf[2];
    unsigned char* pc = buf;
    int* low = (int*) 0x0080;

    gc++;
    if (gc != 0 || after_gc != 7) return 1;
    gc--;
    if (gc != 255 || after_gc != 7) return 2;
    gs--;
    if (gs != 127 || after_gs != 9) return 3;
    sc--;
    if (sc != 255 || after_sc != 5) return 4;
    sc++;
    if (sc != 0 || after_sc != 5) return 5;

    buf[0] = 254;
    buf[1] = 0;
    r = (*pc += 3);
    if (r != 1 || buf[0] != 1 || buf[1] != 0) return 6;
    r = (*pc -= 3);
    if (r != 254) return 7;
    r = (c *= 2);
    if (r != 144) return 8;
    r = (s *= 2);
    if (r != -56) return 9;
    r = (c <<= 1);
    if (r != 32) return 10;
    r = (g2 += 100);
    if (r != 44 || g2 != 44) return 11;

    *low = 0x1234;
    if (*(int*) 0x0080 != 0x1234 || low[0] != 0x1234) return 12;
    return 42;
}
