/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(a): char arguments in 2-byte slots, extended by their type: -1 + 200 - 157. expect: 42 */
int f(signed char c, unsigned char u, int k) { return c + u + k; }
int main(void) { return f(-1, 200, -157); }
