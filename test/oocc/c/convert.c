/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(b): char/int conversions both ways, ++ and -- inside expressions, struct assignment and initialised
** local arrays. Each check returns its own number; all pass: 42. expect: 42 */
struct pair { int a; char b; int c; };
struct pair g = { 1, 2, 3 };
int big = 0x1281, neg = -1;

int main(void)
{
    unsigned char uc;
    signed char sc;
    int i, j;
    int a[4] = { 1, 2, 3, 4 };
    int b[4];
    struct pair p;
    char s[] = "abc";

    uc = (unsigned char) big;
    if (uc != 0x81) return 1;
    sc = (signed char) big;
    if (sc != -127) return 2;
    if ((int) sc != -127 || (unsigned) uc != 0x81) return 3;
    if ((unsigned char) neg != 255 || (signed char) neg != -1) return 4;
    if (((unsigned char) big + 1) != 0x82) return 5;
    i = 0;
    j = 3;
    while (i < 4) {
        b[i++] = a[j--];
    }
    if (b[0] != 4 || b[3] != 1 || i != 4 || j != -1) return 6;
    i = 5;
    if (i++ != 5 || i != 6 || ++i != 7 || i-- != 7 || --i != 5) return 7;
    p = g;
    if (p.a != 1 || p.b != 2 || p.c != 3) return 8;
    p.c = 30;
    g = p;
    if (g.c != 30) return 9;
    if (s[0] != 'a' || s[2] != 'c' || s[3] != 0) return 10;
    uc = 255;
    ++uc;
    if (uc != 0) return 11;
    sc = 127;
    sc++;
    if (sc != -128) return 12;
    return 42;
}
