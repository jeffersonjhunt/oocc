/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(a): a long's two words, read through a union (review F3): in A and X as the first argument, in a
** 4-byte stack slot, and as a result in A and X through the caller's pops, passed on as a first argument.
** Swapping A and X, or losing X, gives another answer. 20 + 21 + 1. expect: 42 */
union u { long l; struct { int lo; int hi; } w; };
int hi(long x) { union u v; v.l = x; return v.w.hi; }
int lo(int a, long x) { union u v; v.l = x; return v.w.lo + a; }
long same(int a, long x) { return x; }
int main(void) { return hi(0x00140000L) + lo(1, 0x7FFF0014L) + hi(same(9, 0x00010000L)); }
