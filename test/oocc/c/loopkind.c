/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#101 (PromoteSlots by the kind of loop): one function a kind, each with words PromoteSlots weighs.
** counted(): a loop counted down to zero and one by an index against a bound (16 a use: run.sh checks it keeps a
** word in r4-r7); scan(): a walk until a character says stop (4 a use); skip(): a walk with two continues, three
** branches back to one loop, weighed as one loop, not three within each other (it was 256 a use). Their results
** against the host's arithmetic (the same sums in Python). Each check returns its own number; all pass: 42.
** expect: 42 */

static unsigned char data[40];

unsigned counted (unsigned n, unsigned step)
{
    unsigned sum = 0;
    unsigned i;
    unsigned k = n;
    while (k--) {
        sum += data[k] ^ step;
    }
    for (i = 0; i < n; ++i) {
        sum += (unsigned) data[i] * i;
    }
    return sum;
}

unsigned scan (const char* s, char stop)
{
    unsigned hash = 7;
    while (*s && *s != stop) {
        hash = hash * 31 + (unsigned char) *s;
        ++s;
    }
    return hash;
}

unsigned skip (const char* s)
{
    unsigned n = 0;
    unsigned hash = 0;
    while (*s) {
        if (*s == ' ') {
            ++s;
            continue;
        }
        if (*s == '#' && s[1]) {
            s += 2;
            continue;
        }
        hash = hash * 7 + (unsigned char) *s;
        ++s;
        ++n;
    }
    return hash + n;
}

int main (void)
{
    unsigned i;
    for (i = 0; i < sizeof (data); ++i) {
        data[i] = (unsigned char) (i * 37 + 11);
    }
    if (counted (40, 0x55) != 41380u) return 1;
    if (counted (1, 0) != 11u || counted (0, 9) != 0u) return 2;
    if (scan ("hello, world", ',') != 1323u || scan ("abc", 'x') != 42747u || scan ("", 'x') != 7u) return 3;
    if (skip ("a b#xc  d") != 38870u || skip ("##  #") != 36u || skip ("") != 0u) return 4;
    return 42;
}
