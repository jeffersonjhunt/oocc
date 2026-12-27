/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#213 (R234-2): a block-scope compound literal's computed elements stored where the code generator rewrites the
** store. (a) far(): the literal is more than 255 bytes from the stack pointer, past a 300-byte local, so each
** computed element's n,s store is made long once its place is put in (FarExpand): a char's (its SEP before the
** store), an int's, a long's (its high word from X), a long long's (rq's four words) and a pointer's, in a struct and
** in an array of unknown size; the bytes beside each must stay as the constant elements gave them. (b) varargs(): a
** literal made inside a variadic call's open argument frame, after longs pushed for it, its stores past that frame's
** size, and longs after it; the callee reads each back. Each check returns its own number; all pass: 0. The host's
** gcc -std=c99 builds it too and must exit 0. expect: 0 */

#include <stdarg.h>
#include <string.h>

struct m { char c1; char c; char c2; int i; long l; long long q; int* p; char end; };

static int g = 5;
static int id (int v) { return v; }
static long lid (long v) { return v; }
static long long qid (long long v) { return v; }
static int* pid (int* v) { return v; }

static int far (int k)
{
    char pad[300];
    struct m* m;
    long* row;
    unsigned i;
    memset (pad, 0x5A, sizeof pad);
    m = &(struct m){ 'a', (char) id ('A' + k), 'z', id (1000 * k), lid (100000L * k),
                     qid (0x123456789ALL * k), pid (&g), 'e' };
    row = (long[]){ 1L, lid (-70000L * k), 3L };
    if (m->c1 != 'a' || m->c != (char) ('A' + k) || m->c2 != 'z') return 1;
    if (m->i != 1000 * k) return 2;
    if (m->l != 100000L * k) return 3;
    if (m->q != 0x123456789ALL * k) return 4;
    if (m->p != &g || *m->p != 5 || m->end != 'e') return 5;
    if (row[0] != 1L || row[1] != -70000L * k || row[2] != 3L) return 6;
    for (i = 0; i < sizeof pad; ++i) {
        if (pad[i] != 0x5A) return 7;
    }
    return 0;
}

struct v { long a; char c; long long q; };

static int check (int n, ...)
{
    va_list ap;
    long first, second, after;
    struct v* v;
    va_start (ap, n);
    first  = va_arg (ap, long);
    second = va_arg (ap, long);
    v      = va_arg (ap, struct v*);
    after  = va_arg (ap, long);
    va_end (ap);
    if (first != 0x11112222L * n || second != -3L * n || after != 0x7FFF0000L) return 8;
    if (v->a != 40000L * n || v->c != (char) n || v->q != -0x10000000000LL * n) return 9;
    return 0;
}

static int varargs (int k)
{
    return check (k, 0x11112222L * k, -3L * k,
                  &(struct v){ lid (40000L * k), (char) id (k), qid (-0x10000000000LL * k) }, 0x7FFF0000L);
}

int main (void)
{
    int k, r;
    for (k = 1; k < 4; ++k) {
        if ((r = far (k)) != 0) return r;
        if ((r = varargs (k)) != 0) return r;
    }
    return 0;
}
