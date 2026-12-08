/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C4(b): a frame past 255 bytes in the large data model (spec/abi-65816.md 9.4, plans/c4-large-data.md point
** 9). An array of 300 bytes on the stack is out of stack-relative reach, so it is reached through its address,
** which is in bank 0 while DBR is the data bank (bank 2): indexed, passed to functions that write and read it, and
** reached through pointers to its far end. Its elements are indexed by variables: a constant index past 255 bytes
** from S is an operand out of reach, which the code generator refuses in either model (n816_todo). Each check
** returns its own number; all pass: 42.
** Seen to fail (plans/c4-large-data.md): a local's address given the data bank, as if DBR's. expect: 42 */

static unsigned long seen;

static void fill(char *p, int n, char base)
{
    int i;
    for (i = 0; i < n; ++i) {
        p[i] = (char) (base + i);
    }
}

static int sum(const char *p, int n)
{
    int s = 0;
    while (n-- > 0) {
        s += *p++;
    }
    return s;
}

static void note(char *p) { seen = (unsigned long) p; }

static int frame(void)
{
    char big[300];
    char *end;
    int i, j, k;

    fill (big, 300, 0);
    i = 0; j = 255; k = 299;
    if (big[i] != 0 || big[j] != (char) 255 || big[k] != (char) 299) return 1;
    end = &big[k];
    if (*end != (char) 43 || end[-280] != 19 || end - big != 299) return 2;
    for (i = 280; i < 300; ++i) {
        big[i] = 1;
    }
    if (sum (big + 280, 20) != 20 || sum (big, 3) != 3) return 3;
    note (big + 290);
    if ((seen >> 16) != 0 || (char *) seen != end - 9) return 4;
    return 0;
}

int main(void)
{
    int r = frame ();
    return r ? r : 42;
}
