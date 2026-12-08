/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(a): a long first argument in A and X, and a long in a 4-byte stack slot. expect: 42 */
int first(long x, int y) { return y; }
int middle(int a, long x, int z) { return z; }
int main(void) { return first(100000L, 20) + middle(1, 70000L, 22); }
