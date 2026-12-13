/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 1.5: the __far qualifier's warnings in MEDIUM (spec/abi-65816.md 9.10). A far pointer cast to a near one keeps
** the low 16 bits and warns that the bank is lost; one converted to an integer narrower than 24 bits warns the same
** way, as a function pointer does (9.5); to a long, none. __far on a function, or on what a function pointer points
** at, means nothing in MEDIUM: silent. The lines marked WARN must warn, of the two messages test/oocc/run.sh looks
** for, and no others; the file compiles. */

char __far *fp;
char *np;
unsigned u;
unsigned char c;
long l;
unsigned long ul;

__far int fn (void) { return 1; }
void (__far *fq) (void);

void g (void)
{
    np = (char *) fp;                   /* WARN */
    np = (char *) (fp + 1);             /* WARN */
    u = (unsigned) fp;                  /* WARN */
    c = (unsigned char) fp;             /* WARN */
    l = (long) fp;
    ul = (unsigned long) fp;
    fp = (char __far *) np;
    fp = (char __far *) l;
    np = (char *) (long) fp;
    u = (unsigned) (long) fp;
}
