/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(a): inline asm's %o is the n of "n,s" in native code (review F1): x is loaded from its own slot, not
** the byte below it. expect: 42 */
#pragma warn (return-type, off)
int f(int a)
{
    int x = 42;
    int y = 7;
    asm ("lda %o,s", x);
}
int main(void) { return f(1); }
