/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the review of H2 (plans/rvalue-addr.md), J1-J3.
** J1: the address one past the end of a function's first-declared local is cc65's offset 0, which is also the first
** argument's. In a function with a frame of temporaries (H2's: here a union's array member of a call's value,
** mk(...).b) those lie between the locals and the arguments, and the end address was taken for an argument's: it
** landed past the temporaries. Each function below is made twice, with a temporary (TMP is mk(...)'s) and, as a
** control, without (TMP is 0). Checked: loops to an end pointer ("<" and "!="; int and long elements) over the first
** and the last declared local, "&local + 1" and a struct member's end on 0, an end address passed to a function, and
** the address of an argument.
** J2: an asm statement's %o of an argument followed by "-1+1" or in "<(%o)", with and without a temporary. K1, K2
** (the narrow review): "%o+2-2", "%o+1*2-2", "<(%o+1)" and "%o-%o", the same.
** J3: sizeof (x, a) of an array, a string literal and a function: a pointer's size (2 or 4 bytes for a data pointer,
** as the model is; 4 for a function pointer), as "?:"'s; and the comma's array and function used as pointers.
** A wrong one prints its line; all right: 42.
** Seen to fail against the compiler before the fix (793d87ac3), both models, plain and -O: J1's checks of the first
** declared local's end in the functions with a temporary (tint's loops ran once more, over the temporary; tlong's
** "!=" loop ran on and the program trapped; tobj's "&v + 1" and member end missed), while the last declared local,
** the argument and every control were right; J2's tasm, which ca65 refused (a range error: __vaN unresolved), while
** tasm0 was right; J3's sizeofs, the array's (8, 10, 12 bytes; 8 for the string), and sizeof (x, f1) refused.
** expect: 42 */

#include <stdio.h>

union u2 { unsigned short v; unsigned char b[2]; };

static int bad;

static void chk(long got, long want, int line)
{
    if (got != want) {
        printf("line %d: %ld, expected %ld\n", line, got, want);
        bad = 1;
    }
}

static union u2 mk(unsigned short v) { union u2 u; u.v = v; return u; }

/* The number of ints from b up to e, walked backwards from e */
static int back(const int* b, const int* e)
{
    int n = 0;
    while (e != b && n < 10) {
        --e;
        ++n;
    }
    return n;
}

/* An int buf[3] declared first: its end is offset 0 */
#define TINT(NAME, TMP)                                                             \
static int NAME(void)                                                               \
{                                                                                   \
    int buf[3];                                                                     \
    int *p, n = 0, m = 0, k = 0;                                                    \
    for (p = buf; p < buf + 3 && n < 10; ++p) { *p = 5; ++n; }                      \
    for (p = buf; p != &buf[3] && m < 10; ++p) { *p += 1; ++m; }                    \
    p = buf;                                                                        \
    p += 3;                                                                         \
    k = (p == buf + 3) + (p == &buf[3]) * 2 + back(buf, buf + 3) * 4 + (TMP);       \
    return n * 10000 + m * 100 + k + (buf[0] + buf[1] + buf[2] == 18? 0 : 20000);   \
}
TINT(tint, mk(0x0102).b[0] * 0 + 1000)
TINT(tint0, 0)

/* A long buf[2] declared first */
#define TLONG(NAME, TMP)                                                            \
static int NAME(void)                                                               \
{                                                                                   \
    long buf[2];                                                                    \
    long *p;                                                                        \
    int n = 0, m = 0;                                                               \
    for (p = buf; p != buf + 2 && n < 10; ++p) { *p = 7; ++n; }                     \
    for (p = buf; p < &buf[2] && m < 10; ++p) { *p += 1; ++m; }                     \
    n += (TMP);                                                                     \
    return n * 10 + m + (buf[0] + buf[1] == 16? 0 : 5000);                          \
}
TLONG(tlong, mk(0x0304).b[0] * 0 + 100)
TLONG(tlong0, 0)

/* An int buf[3] declared last: its end is the local before it */
#define TLAST(NAME, TMP)                                                            \
static int NAME(void)                                                               \
{                                                                                   \
    int n = 0, m = 0;                                                               \
    int *p;                                                                         \
    int buf[3];                                                                     \
    for (p = buf; p < buf + 3 && n < 10; ++p) { *p = 1; ++n; }                      \
    for (p = buf; p != &buf[3] && m < 10; ++p) { ++m; }                             \
    n += (TMP);                                                                     \
    return n * 10 + m;                                                              \
}
TLAST(tlast, mk(0x0506).b[1] * 0 + 100)
TLAST(tlast0, 0)

/* &v + 1 on 0, and a struct member's end on 0 */
struct sm { int a; int b[2]; };
#define TOBJ(NAME, TMP)                                                             \
static int NAME(void)                                                               \
{                                                                                   \
    struct sm s;                                                                    \
    int v;                                                                          \
    int *q, *r, n;                                                                  \
    q = &v;                                                                         \
    ++q;                                                                            \
    r = s.b;                                                                        \
    r += 2;                                                                         \
    n = (q == &v + 1) + ((char*) (&v + 1) - (char*) &v == sizeof v) * 2;            \
    n += (r == s.b + 2) * 4 + (r == &s.b[2]) * 8;                                   \
    n += ((char*) (s.b + 2) == (char*) &s + sizeof s) * 16;                         \
    return n + (TMP);                                                               \
}
TOBJ(tobj, mk(0x0708).b[0] * 0 + 100)
TOBJ(tobj0, 0)

/* The address of an argument, past the temporaries */
#define TARG(NAME, TMP)                                                             \
static int NAME(int a, int b)                                                       \
{                                                                                   \
    int* pa = &a;                                                                   \
    int* pb = &b;                                                                   \
    return *pa * 10 + *pb + (pa + 1 == &a + 1) + (TMP);                             \
}
TARG(targ, mk(0x090A).b[0] * 0 + 1000)
TARG(targ0, 0)

/* J3: the comma's array and function are pointers */
int ga[4] = { 1, 2, 3, 4 };
long gl[3];
static int x;
static int f1(int v) { return v + 1; }
static int tsizes(void)
{
    int loc[5];
    int (*fp)(int) = (x, f1);
    const char* s = (x, "hello");
    loc[2] = 9;
    return (sizeof (x, ga) == sizeof (int*)) + (sizeof (x, loc) == sizeof (int*)) * 2 +
           (sizeof (x, gl) == sizeof (long*)) * 4 + (sizeof (x, "abcdefg") == sizeof (char*)) * 8 +
           (sizeof (x, f1) == sizeof (int (*)(int))) * 16 + (sizeof (x, ga) == sizeof (0? ga : ga)) * 32 +
           ((x, ga)[1] == 2) * 64 + ((x, loc)[2] == 9) * 128 + (*((x, ga) + 3) == 4) * 256 +
           ((x, f1)(5) == 6) * 512 + (fp(6) == 7) * 1024 + (s[1] == 'e') * 2048 + ((x, loc) == loc) * 4096;
}

#ifdef __OOCC_NATIVE816__
/* J2: an asm statement's offset of an argument (%o) as a term of an expression, past the temporaries: b read from
** "%o-1+1", and its address made from S and "<(%o)"
*/
static int asmv1;
static unsigned asmv2;
#define TASM(NAME, TMP)                                                             \
static int NAME(int a, int b)                                                       \
{                                                                                   \
    int n = (TMP);                                                                  \
    asm("lda %o-1+1,s", b);                                                         \
    asm("sta %v", asmv1);                                                           \
    asm("tsc");                                                                     \
    asm("clc");                                                                     \
    asm("adc #<(%o)", b);                                                           \
    asm("sta %v", asmv2);                                                           \
    return n + a + (asmv2 == (unsigned) &b) * 10 + (asmv1 == b) * 20;               \
}
TASM(tasm, mk(0x0B0C).b[0] * 0 + 1000)
TASM(tasm0, 0)

/* K1, K2 (the narrow review of J1-J3): b read from "%o+2-2" and "%o+1*2-2", b's address plus 1 from S and
** "<(%o+1)", and the distance from b to a from "%o-%o", with and without a temporary
*/
static int asmk1, asmk2, asmk4;
static unsigned asmk3;
#define TASMK(NAME, TMP)                                                            \
static int NAME(int a, int b)                                                       \
{                                                                                   \
    int n = (TMP);                                                                  \
    asm("lda %o+2-2,s", b);                                                         \
    asm("sta %v", asmk1);                                                           \
    asm("lda %o+1*2-2,s", b);                                                       \
    asm("sta %v", asmk2);                                                           \
    asm("tsc");                                                                     \
    asm("clc");                                                                     \
    asm("adc #<(%o+1)", b);                                                         \
    asm("sta %v", asmk3);                                                           \
    asm("lda #%o-%o", b, a);                                                        \
    asm("sta %v", asmk4);                                                           \
    return n + (asmk1 == b) + (asmk2 == b) * 2 + (asmk3 == (unsigned) &b + 1) * 4 +   \
           (asmk4 == (char*) &b - (char*) &a) * 8 + (a == 5) * 16;                  \
}
TASMK(tasmk, mk(0x0D0E).b[0] * 0 + 1000)
TASMK(tasmk0, 0)
#endif

int main(void)
{
    chk(tint(), 30315 + 1000, __LINE__);
    chk(tint0(), 30315, __LINE__);
    chk(tlong(), 1022, __LINE__);
    chk(tlong0(), 22, __LINE__);
    chk(tlast(), 1033, __LINE__);
    chk(tlast0(), 33, __LINE__);
    chk(tobj(), 131, __LINE__);
    chk(tobj0(), 31, __LINE__);
    chk(targ(3, 4), 1035, __LINE__);
    chk(targ0(3, 4), 35, __LINE__);
    chk(tsizes(), 8191, __LINE__);
#ifdef __OOCC_NATIVE816__
#ifdef __OOCC_LARGE__
    chk(sizeof (x, ga) + sizeof (x, f1), 4 + 4, __LINE__);
#else
    chk(sizeof (x, ga) + sizeof (x, f1), 2 + 4, __LINE__);
#endif
    chk(tasm(5, 0x1234), 1035, __LINE__);
    chk(tasm0(5, 0x1234), 35, __LINE__);
    chk(tasmk(5, 0x1234), 1031, __LINE__);
    chk(tasmk0(5, 0x1234), 31, __LINE__);
#endif
    return bad? 1 : 42;
}
