/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(a): a call with two arguments, the first in A, the second on the stack. expect: 42 */
int add(int a, int b) { return a + b; }
int main(void) { return add(2, 40); }
