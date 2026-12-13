/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 1.5: a goto across a declaration after statements (C99). C allows it, the object's value then indeterminate
** if its initialisation was skipped; the compiler makes or drops its space on the way (c/c99decl.c runs that), and
** warns of a jump past an initialisation as it did of one into a block that initialises: test/oocc/run.sh compiles
** this and requires "jumps into a block with initialization" on exactly the lines marked WARN, and no error. A jump
** back over an initialisation leaves its scope, and one past a declaration without one skips nothing: no warning. */
int f (int n)
{
    int s = 0;
    if (n) goto fwd;            /* WARN */
    s = 1;
    int a = n + 1;
fwd:
    s += a;
back:
    ++s;
    int b = s;
    if (b < 10) goto back;
    if (n > 3) goto plain;
    s += 2;
    int c;
plain:
    c = 3;
    if (n > 5) goto inner;      /* WARN */
    {
        int d = 4;
inner:
        s += d;
    }
    return s + c;
}
