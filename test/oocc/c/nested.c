/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(a): calls inside another call's arguments, while its argument frame is on the stack. expect: 42 */
int add(int a, int b) { return a + b; }
int main(void) { return add(add(1, 2), add(19, add(10, 10))); }
