/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C3(d): a "?:" whose true branch widens an int to a long, its false branch longer than a short branch
** reaches (plans/c3d-branch-range.md). cc65 makes the true branch's conversion after the false branch and moves it
** back; the sign extension's short branch then reaches over the whole false branch. Unoptimised, it failed to
** assemble ("Range error"); now FitBranches816 makes it long. Both signs, both branches.
** expect: 42 */
static long pick(int c, int i, long a, long b)
{
    return c ? i : ((a ^ b) + (a & 255) * 3 - (b | a) / 5 + (a << 3) - (b >> 2) + (a % 9) * (b - 7)
                    + ((a + b) & 0x7FFF) - (a | 0x100) + (b ^ 0x55AA) - (a - b) / 3);
}

int main(void)
{
    long a = 1000, b = 77;
    long other = (a ^ b) + (a & 255) * 3 - (b | a) / 5 + (a << 3) - (b >> 2) + (a % 9) * (b - 7)
                 + ((a + b) & 0x7FFF) - (a | 0x100) + (b ^ 0x55AA) - (a - b) / 3;
    if (pick(1, -5, a, b) != -5L) return 1;
    if (pick(1, 30000, a, b) != 30000L) return 2;
    if (pick(1, -32767 - 1, a, b) != -32768L) return 3;
    if (pick(0, -5, a, b) != other) return 4;
    return 42;
}
