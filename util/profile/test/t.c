/* util/profile's test program: a loop calling a function, the runtime's 16- and 32-bit multiply and its 32-bit
   divide, and a recursion. It prints one line. */
#include <stdio.h>

static unsigned triple (unsigned a) { return a * 3; }

static unsigned sum (unsigned n)
{
    unsigned s = 0, i;
    for (i = 0; i < n; ++i)
        s += triple (i);
    return s;
}

static unsigned fact (unsigned n) { return n < 2 ? 1 : n * fact (n - 1); }

int main (void)
{
    unsigned long x = (unsigned long) sum (50) * 7 / 3 + fact (6);
    putchar ('0' + (int) (x % 10));
    putchar ('\n');
    return 0;
}
