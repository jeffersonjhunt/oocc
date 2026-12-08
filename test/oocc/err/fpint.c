/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(e2): natively a function pointer converted to an integer narrower than 24 bits draws a warning, as its
** bank is lost (plans/c1e2-hostio.md, answer 2); to a long, which holds it, none. The lines marked WARN must warn
** and no other; the file compiles. test/oocc/run.sh checks it. */
#include <stddef.h>

long f (void);
long (*fp) (void) = f;

size_t s;
unsigned u;
unsigned char c;
long l;
unsigned long ul;

void g (void)
{
    s = (size_t) &f;                    /* WARN */
    u = (unsigned) fp;                  /* WARN */
    c = (unsigned char) f;              /* WARN */
    l = (long) fp;
    ul = (unsigned long) &f;
    s = (size_t) (long) fp;
    l = (long) f;
}
