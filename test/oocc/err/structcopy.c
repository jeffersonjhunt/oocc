/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#244: a struct copied from a value that is no struct and has no address (an int a call returned, a sum)
** must be refused, one error on each line marked ERR and no other message. cc65 gave its error and then took the
** value's address for the copy, which stopped the compiler: "Internal compiler error: Unknown address type"
** (CopyStruct for an assignment, LoadStructAddr for an argument). The struct is 6 bytes, so it is copied by its
** address, not carried in the primary. */

struct pt { int x, y, z; };

int g (void);
void h (struct pt q);

int a, b;

void f (void)
{
    struct pt p;

    p = g ();                                   /* ERR */
    p = a + b;                                  /* ERR */
    h (a + 1);                                  /* ERR */
    h (p);
}
