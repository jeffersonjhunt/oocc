/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 1.5: <far.h>'s functions (spec/abi-65816.md 9.10), each against its near one in string.h: the same strings in
** bank 0 and in bank $0A (RAM in run816, no image's bank in either model), the far ones made by the far functions,
** and each result, a pointer's offset or a value, the same; a far result is in bank $0A. far is <far.h>'s macro for
** __far. test/oocc/run.sh links it with libsrc/far/'s objects. Each check returns its own number; all pass: 42.
** expect: 42 */
#include <string.h>
#include <far.h>

#define F ((char far *) 0x0A2000L)
#define G ((char far *) 0x0A2100L)

static char n[64];
static char m[64];

static unsigned bank (const void far *p) { return (unsigned) ((unsigned long) p >> 16); }
static int sign (int i) { return i < 0 ? -1 : i > 0; }
/* a far result's offset from where it searched, or -1 for null */
static int foff (const char far *r, const char far *base) { return r ? (int) (r - base) : -1; }
static int noff (const char *r, const char *base) { return r ? (int) (r - base) : -1; }

int main (void)
{
    static const char *words[] = { "", "a", "abcabcabcdabcde", "hello, far world", "zzz" };
    static const char *keys[] = { "", "a", "abcd", "abcde", "x", "world", "lo", "zzzz" };
    unsigned i;
    unsigned j;
    char far *r;

    /* _fmemset, _fmemcpy, _fmemcmp, _fmemchr, _fmemmove */
    if (_fmemset (F, 'q', 40) != F || F[0] != 'q' || F[39] != 'q') return 1;
    memset (n, 'q', 40);
    if (_fmemcmp (F, n, 40) != 0 || bank (F) != 0x0A) return 2;
    memset (m, 'q', 40);
    n[17] = 'r';
    if (sign (_fmemcmp (F, n, 40)) != sign (memcmp (m, n, 40)) || sign (_fmemcmp (n, F, 40)) != 1) return 3;
    if (_fmemcmp (n, F, 17) != 0) return 3;
    if (_fmemcpy (F, n, 40) != F || _fmemcmp (F, n, 40) != 0 || F[17] != 'r') return 4;
    if (foff (_fmemchr (F, 'r', 40), F) != noff (memchr (n, 'r', 40), n) || _fmemchr (F, 'x', 40) != 0) return 5;
    if (_fmemchr (F, 'r', 17) != 0 || foff (_fmemchr (F, 'q', 40), F) != 0) return 5;
    for (i = 0; i < 40; ++i) {
        F[i] = n[i] = (char) ('0' + i);
    }
    if (_fmemmove (F + 3, F, 20) != F + 3 || memmove (n + 3, n, 20) != n + 3 || _fmemcmp (F, n, 40)) return 6;
    if (_fmemmove (F, F + 5, 20) != F || memmove (n, n + 5, 20) != n || _fmemcmp (F, n, 40)) return 7;
    _fmemcpy (G, F, 40);
    if (_fmemcmp (G, F, 40) != 0 || _fmemcpy (m, G, 40) != m || memcmp (m, n, 40) != 0) return 8;

    /* the str functions, word by word and key by key */
    for (i = 0; i < sizeof words / sizeof words[0]; ++i) {
        strcpy (n, words[i]);
        if (_fstrcpy (F, words[i]) != F || _fstrlen (F) != strlen (n) || _fstrcmp (F, n) != 0) return 10;
        if (foff (_fstrchr (F, 'c'), F) != noff (strchr (n, 'c'), n)) return 11;
        if (foff (_fstrchr (F, 0), F) != noff (strchr (n, 0), n)) return 11;
        if (foff (_fstrrchr (F, 'a'), F) != noff (strrchr (n, 'a'), n)) return 12;
        for (j = 0; j < sizeof keys / sizeof keys[0]; ++j) {
            _fstrcpy (G, keys[j]);
            if (sign (_fstrcmp (F, G)) != sign (strcmp (n, keys[j]))) return 13;
            if (sign (_fstrncmp (F, G, 3)) != sign (strncmp (n, keys[j], 3))) return 14;
            if (foff (_fstrstr (F, G), F) != noff (strstr (n, keys[j]), n)) return 15;
        }
    }
    _fstrcpy (F, "far");
    strcpy (n, "far");
    if (_fstrcat (F, G) != F || _fstrcat (F, "-near") != F || strcat (strcat (n, "zzzz"), "-near") != n) return 16;
    if (_fstrcmp (F, n) != 0 || _fstrlen (F) != 12) return 16;
    if (_fstrncat (F, "12345", 2) != F || strncat (n, "12345", 2) != n || _fstrcmp (F, n) != 0) return 17;
    _fmemset (G, 'x', 10);
    memset (m, 'x', 10);
    if (_fstrncpy (G, "ab", 6) != G || strncpy (m, "ab", 6) != m || _fmemcmp (G, m, 10) != 0) return 18;
    if (_fstrncpy (G, F, 4) != G || _fmemcmp (G, "farz", 4) != 0 || G[4] != 0 || G[6] != 'x') return 19;
    r = _fstrstr (F, "near");
    if (r != F + 8 || bank (r) != 0x0A || *r != 'n') return 20;
    return 42;
}
