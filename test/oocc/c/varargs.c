/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(e1): variadic functions and calls, and calls without a prototype (spec/abi-65816.md section 3: a
** variadic call stacks every argument, the first nearest S, each in a 2-byte or 4-byte slot; a call without a
** prototype passes its promoted arguments as a prototyped call would). The calls are built in an argument frame
** reserved before the arguments are evaluated, so a value pushed while an argument is evaluated (a nested call,
** the left operand of a binary operator) lies below the frame and moves its offsets. expect: 42 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static int dummy(void) { return 7; }
typedef int (*fn_t)(void);

/* n ints */
static long sum(int n, ...)
{
    va_list ap;
    long t = 0;
    int i;
    va_start(ap, n);
    for (i = 0; i < n; ++i) {
        t += va_arg(ap, int);
    }
    va_end(ap);
    return t;
}

/* by a format: i int, l long, c char (promoted), p int*, f function pointer */
static long mix(const char* f, ...)
{
    va_list ap;
    long t = 0;
    va_start(ap, f);
    for (; *f; ++f) {
        switch (*f) {
        case 'i': t += va_arg(ap, int); break;
        case 'l': t += va_arg(ap, long); break;
        case 'c': t += (signed char) va_arg(ap, int); break;
        case 'p': t += *va_arg(ap, int*); break;
        case 'f': t += va_arg(ap, fn_t)(); break;
        }
    }
    va_end(ap);
    return t;
}

/* va_start after a char parameter (a 2-byte slot) and after a long one (4 bytes) */
static int after_char(char n, ...)
{
    va_list ap;
    int r;
    va_start(ap, n);
    r = n * va_arg(ap, int);
    va_end(ap);
    return r;
}

static long after_long(long first, ...)
{
    va_list ap;
    long r;
    va_start(ap, first);
    r = first - va_arg(ap, long);
    va_end(ap);
    return r;
}

/* a va_list passed on, and copied */
static long vsum(int n, va_list ap)
{
    long t = 0;
    while (n-- > 0) {
        t += va_arg(ap, int);
    }
    return t;
}

static long twice(int n, ...)
{
    va_list ap, cp;
    long t;
    va_start(ap, n);
    va_copy(cp, ap);
    t = vsum(n, ap) + vsum(n, cp);
    va_end(cp);
    va_end(ap);
    return t;
}

/* no prototype in scope at the calls: a K&R definition after them */
int knr();

int main(void)
{
    int x = 5;
    signed char c = -3;
    long (*pf)(int, ...) = sum;
    char buf[48];

    if (sum(3, 1, 2, 3) != 6) return 1;
    if (sum(0) != 0) return 2;
    if (mix("ilcpf", 10, 0x20000L, c, &x, dummy) != 10 + 0x20000L - 3 + 5 + 7) return 3;
    /* nested variadic calls among the arguments */
    if (sum(2, (int) sum(2, x, 1), (int) mix("i", 7)) != 13) return 4;
    /* x pushed as the left operand, below the call's frame */
    if (x + (int) sum(1, x) != 10) return 5;
    if (after_char(6, 7) != 42) return 6;
    if (after_long(0x12345678L, 0x02345678L) != 0x10000000L) return 7;
    if (twice(3, 1, 2, 3) != 12) return 8;
    /* through a pointer */
    if (pf(2, 40, 2) != 42) return 9;
    /* no prototype: c is promoted to int (-3, sign-extended), then 0x30000L passed whole */
    if (knr(c, 0x30000L) != 0) return 10;
    /* the library's */
    sprintf(buf, "%d %ld %s %c %x", -1, 100000L, "s", 'z', 0xBEEF);
    if (strcmp(buf, "-1 100000 s z beef") != 0) return 11;
    return 42;
}

int knr(a, b)
    int a;
    long b;
{
    return a + (int) (b >> 16);
}
