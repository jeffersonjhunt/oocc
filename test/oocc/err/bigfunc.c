/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc's code split (plans/code-split.md): a function must lie in one bank, so one larger than the code bank limit
** (cc65 --code-bank-limit, 60 KB by default) is refused at compile time, the error naming it, on the line its code
** starts on; the function before it, which fits, is not. test/oocc/run.sh checks the error and its line, and that
** --code-bank-limit 0 (no split) compiles it. The body is 4,096 statements, by macros, more than the limit in both
** data models, with -O or without, and less than twice it; in lines of 256, as CC65.816's lines are 32 KB at most.
*/
#define X4(s) s s s s
#define X256(s) X4 (X4 (X4 (X4 (s))))

unsigned small (unsigned x)
{
    return x + 1;
}

unsigned big (unsigned x)
{                                                   /* ERR */
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    X256 (x = (x ^ 0x1234u) * 5u + 0x0bcdu;)
    return x;
}
