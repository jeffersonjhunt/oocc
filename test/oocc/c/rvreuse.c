/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#8, J4 (plans/rvalue-addr.md's review): a struct carried in A (and X) whose array member is read, "f().a[i]",
** is copied into a temporary on the stack (H2). Each such temporary kept its slot until the function returned, so a
** function with many of them, one a statement, had a frame of temporaries as large as all of them. Now each lives
** until the end of its full expression (C11 6.2.4p8), and the next statement's use the same bytes: many(), 64 of
** them in 64 statements, must have the frame one(), with one, has. probe() takes its own local's address, which
** shows how deep the stack is under its caller. Each must still read its own value: two in one expression (which
** must not share), in a loop, and in an initialiser beside a statement's. A wrong one returns its number; all: 42.
** expect: 42 */

struct c4 { unsigned char a[4]; };
struct i2 { int a[2]; };

static unsigned depth;

static void probe(void)
{
    char c;
    depth = (unsigned) (unsigned long) &c;
}

static struct c4 mk(unsigned n)
{
    struct c4 r;
    r.a[0] = (unsigned char) n;
    r.a[1] = (unsigned char) (n + 1);
    r.a[2] = (unsigned char) (n + 2);
    r.a[3] = (unsigned char) (n + 3);
    return r;
}

static struct i2 mki(int n)
{
    struct i2 r;
    r.a[0] = n;
    r.a[1] = -n;
    return r;
}

static unsigned one(unsigned n)
{
    unsigned s = 0;
    s += mk(n).a[1];
    probe();
    return s;
}

#define T4(k) s += mk(n + (k)).a[1]; s += mk(n + (k) + 1).a[2]; s += mk(n + (k) + 2).a[3]; s += mk(n + (k) + 3).a[0];
#define T16(k) T4(k) T4((k) + 4) T4((k) + 8) T4((k) + 12)

static unsigned many(unsigned n)
{
    unsigned s = 0;
    T16(0) T16(16) T16(32) T16(48)
    probe();
    return s;
}

static int pair(int n)
{
    /* two in one expression: each its own bytes */
    return mki(n).a[0] * 100 + mki(n + 1).a[1];
}

int main(void)
{
    unsigned d1, d2, s, i, want;
    if (one(1) != 2) return 1;
    d1 = depth;
    want = 0;
    for (i = 0; i < 64; i += 4) {
        /* T4(i): mk(n+i).a[1], mk(n+i+1).a[2], mk(n+i+2).a[3], mk(n+i+3).a[0] */
        want += (10 + i + 1) + (10 + i + 1 + 2) + (10 + i + 2 + 3) + (10 + i + 3);
    }
    if (many(10) != want) return 2;
    d2 = depth;
    if (d1 != d2) return 3;             /* many()'s frame larger than one()'s */
    if (pair(7) != 700 - 8) return 4;
    s = 0;
    for (i = 0; i < 5; ++i) {
        s += mk(i).a[2];
    }
    if (s != 2 + 3 + 4 + 5 + 6) return 5;
    {
        unsigned a = mk(20).a[3];
        unsigned b = mk(30).a[0];
        if (a != 23 || b != 30) return 6;
    }
    return 42;
}
