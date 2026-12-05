/* oocc C1(d): function pointers, 24 bits in 4 bytes: their size; a function's address (code is in bank 1);
** initialised tables of them; calls through locals, globals, struct members, array elements and a pointer a call
** returns; first arguments of 0, 2 and 4 bytes with stacked ones; nested calls through pointers in the arguments;
** == and != and against 0; a long holds one whole. Each check returns its own number; all pass: 42. expect: 42 */
typedef int (*binop)(int, int);

int add(int a, int b) { return a + b; }
int sub(int a, int b) { return a - b; }
long addl(long a, int b) { return a + b; }
int none(void) { return 7; }
int one(int a) { return a * 2; }
binop pick(int w) { return w ? add : sub; }

binop gadd = add;
binop table[3] = { add, sub, 0 };
struct ops { int (*f)(int); long (*g)(long, int); } ops = { one, addl };

/* The sizes, checked at compile time: an array of negative size doesn't compile */
typedef char size_check[(sizeof (binop) == 4 && sizeof table == 12 && sizeof ops == 8)? 1 : -1];

int main(void)
{
    binop p = add;
    int (*q)(void) = none;
    long l;
    if (p(2, 40) != 42) return 2;
    if (gadd(40, 2) != 42) return 3;
    if (q() != 7) return 4;
    if (ops.f(21) != 42) return 5;
    if (ops.g(0x10000L, 1) != 0x10001L) return 6;
    if (table[1](50, 8) != 42) return 7;
    if (pick(1)(1, 2) != 3 || pick(0)(5, 2) != 3) return 8;
    if ((*p)(3, 4) != 7) return 9;
    if (p(p(1, 2), table[0](3, 4)) != 10) return 10;
    if (p != gadd || p == table[1] || table[2] != 0 || !p || table[2]) return 11;
    l = (long) p;
    if ((l >> 16) != 1) return 12;                      /* code is in bank 1 */
    if ((binop) l != p) return 13;
    p = 0;
    if (p) return 14;
    return 42;
}
