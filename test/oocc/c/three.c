/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(a): three arguments, the second and third on the stack in order. expect: 42 */
int three(int a, int b, int c) { return a + b + c; }
int pick3(int a, int b, int c) { return c; }
int main(void) { return three(10, 20, 9) + pick3(1, 2, 3); }
