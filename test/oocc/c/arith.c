/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(b): 16-bit arithmetic, signed and unsigned, at the edges (0, 1, -1, 0x7FFF, 0x8000, 0xFFFF); operands
** come through globals so that the compiler can't fold them. Each check returns its own number; all pass: 42.
** expect: 42 */
int i0 = 0, i1 = 1, im1 = -1, imax = 0x7FFF, imin = (int) 0x8000;
unsigned u0 = 0, umax = 0xFFFF, u8000 = 0x8000;
unsigned char uc = 0xF0;
signed char sc = -16;
int three = 3, four = 4;

int main(void)
{
    if (imax + i1 != imin) return 1;
    if (imin - i1 != imax) return 2;
    if (u0 - 1 != umax) return 3;
    if (umax + 1 != 0) return 4;
    if ((imax & 0x0F0F) != 0x0F0F) return 5;
    if ((u8000 | 1) != 0x8001) return 6;
    if ((umax ^ 0x00FF) != 0xFF00) return 7;
    if (-im1 != 1 || -imin != imin) return 8;
    if (~i0 != -1) return 9;
    if (!i0 != 1 || !imin != 0) return 10;
    if ((i1 << 15) != imin) return 11;
    if ((imin >> 15) != -1) return 12;
    if ((u8000 >> 15) != 1) return 13;
    if ((imin >> four) != (int) 0xF800) return 14;
    if ((u8000 >> four) != 0x0800) return 15;
    if ((three << four) != 48) return 16;
    if ((i1 << 0) != 1) return 17;
    if (uc + 1 != 0xF1) return 18;
    if (sc + 1 != -15) return 19;
    if ((uc ^ sc) != (0xF0 ^ -16)) return 20;
    if ((sc >> 2) != -4) return 21;
    if ((uc >> 4) != 0x0F) return 22;
    if (three - four != -1) return 23;
    return 42;
}
