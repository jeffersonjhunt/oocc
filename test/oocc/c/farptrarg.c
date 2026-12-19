/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#101 (FarPointer after RetReads): a function given a pointer and returning a word, as cc65's own accessors
** (SB_GetIndex, CollCount) are. In LARGE the pointer comes in A and X; -O must use it from there, not push it and
** read it back (run.sh checks getindex()'s code). The fields read, a byte and a long beside them, an index into the
** buffer, and the pointer moved by a call between, each against the values the host's arithmetic gives (the same
** sums in Python). Each check returns its own number; all pass: 42. expect: 42 */

typedef struct {
    char*         buf;
    unsigned      len;
    unsigned      index;
    unsigned char flag;
    long          total;
} Buf;

static char text[] = "The quick brown fox";
static Buf bufs[3] = {
    { text, 19, 4, 0x81, 0x12345678L },
    { text + 4, 15, 6, 0x7F, -2L },
    { text + 10, 9, 0, 0x00, 0x7FFFFFFFL },
};

unsigned getindex (const Buf* b)
{
    return b->index;
}

unsigned getlen (const Buf* b)
{
    return b->len;
}

unsigned char getflag (const Buf* b)
{
    return b->flag;
}

long gettotal (const Buf* b)
{
    return b->total;
}

char at (const Buf* b)
{
    return b->buf[b->index];
}

unsigned left (const Buf* b)
{
    return b->len - getindex (b);
}

const Buf* next (const Buf* b)
{
    return b + 1;
}

unsigned nextindex (const Buf* b)
{
    return getindex (next (b));
}

int main (void)
{
    unsigned i, sum = 0;
    if (getindex (&bufs[0]) != 4 || getindex (&bufs[1]) != 6 || getindex (&bufs[2]) != 0) return 1;
    if (getlen (&bufs[0]) != 19 || getlen (&bufs[1]) != 15 || getlen (&bufs[2]) != 9) return 2;
    if (getflag (&bufs[0]) != 0x81 || getflag (&bufs[1]) != 0x7F || getflag (&bufs[2]) != 0) return 3;
    if (gettotal (&bufs[0]) != 0x12345678L || gettotal (&bufs[1]) != -2L || gettotal (&bufs[2]) != 0x7FFFFFFFL) return 4;
    if (at (&bufs[0]) != 'q' || at (&bufs[1]) != 'b' || at (&bufs[2]) != 'b') return 5;
    if (left (&bufs[0]) != 15 || left (&bufs[1]) != 9 || left (&bufs[2]) != 9) return 6;
    if (nextindex (&bufs[0]) != 6 || nextindex (&bufs[1]) != 0) return 7;
    for (i = 0; i < 3; ++i) {
        sum += getindex (&bufs[i]) * 100 + getlen (&bufs[i]);
    }
    if (sum != 1043) return 8;
    return 42;
}
