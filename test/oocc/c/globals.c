/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(b): globals and statics, initialised and not (crt0 copies DATA and RODATA to bank 0 and clears BSS),
** a string literal and a const table read by index. Each check returns its own number; all pass: 42.
** expect: 42 */
int gi = 1234;
unsigned char gc = 0xC8;
signed char gs = -3;
int zero[4];
long gl = 0x12345678L;
const int table[] = { 10, 20, 30, 40 };
static int file_static = 7;

int counter(void)
{
    static int n = 100;
    return ++n;
}

int main(void)
{
    const char* s = "hello";
    if (gi != 1234) return 1;
    if (gc != 200) return 2;
    if (gs != -3) return 3;
    if (zero[0] != 0 || zero[3] != 0) return 4;
    if (table[2] != 30) return 5;
    if (s[1] != 'e' || s[5] != 0) return 6;
    if (file_static != 7) return 7;
    gi = -5;
    if (gi != -5) return 8;
    gc = 0xFF;
    if (gc != 255) return 9;
    if (gs + 1 != -2) return 10;
    zero[2] = 99;
    if (zero[2] != 99 || zero[1] != 0 || zero[3] != 0) return 11;
    if (counter() != 101 || counter() != 102) return 12;
    if ((int) gl != 0x5678) return 13;
    file_static += 3;
    if (file_static != 10) return 14;
    return 42;
}
