/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0, step B (oocc#184): sel_registerName and sel_getUid
** (doc/design/objc-message-send.md section 2). A name in ld65's table (sorted,
** as ld65 sorts them: by strcmp) is found by a binary search; one that isn't is
** looked for among those made here, and else made: numbered on from ld65's
** last, its name copied to the heap, in a table there that grows by realloc.
*/

#include <stdlib.h>
#include <far.h>
#include <objc/objc.h>

const char __far * const __far *_objc_seltab (void);
extern const char _OBJC_SELCOUNT__[];
extern const char __far *(*_objc_selextra) (SEL sel);

static const char __far **names;        /* the names made here, the first numbered 8 * (count + 1) */
static unsigned made, room;



static const char __far *extra (SEL sel)
/* The name of a selector made here; 0 for a number that is none (sel_getName's hook) */
{
    unsigned base = (unsigned) (unsigned long) _OBJC_SELCOUNT__ + 1;

    if ((sel & 7) != 0 || sel / 8 < base || sel / 8 - base >= made) {
        return 0;
    }
    return names[sel / 8 - base];
}



SEL sel_registerName (const char __far *name)
/* The selector named name; 0 if one can't be made */
{
    const char __far * const __far *t = _objc_seltab ();
    unsigned count = (unsigned) (unsigned long) _OBJC_SELCOUNT__;
    unsigned lo = 1, hi = count, mid, i;
    const char __far **grown;
    char *copy;
    size_t len;
    int c;

    /* ld65's: at offset 8 * n, entries of 8 bytes (two far pointers' room) */
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        c = _fstrcmp (name, t[mid * 2]);
        if (c == 0) {
            return (SEL) (mid * 8);
        }
        if (c < 0) {
            hi = mid - 1;
        } else {
            lo = mid + 1;
        }
    }
    /* made here before */
    for (i = 0; i < made; ++i) {
        if (_fstrcmp (name, names[i]) == 0) {
            return (SEL) ((count + 1 + i) * 8);
        }
    }
    /* a new one: up to 8,191 selectors in all (the number stays below 65,536) */
    if (count + 1 + made > 8191) {
        return 0;
    }
    if (made == room) {
        grown = realloc (names, (room + 8) * sizeof (names[0]));
        if (grown == 0) {
            return 0;
        }
        names = grown;
        room += 8;
    }
    len = _fstrlen (name) + 1;
    if ((copy = malloc (len)) == 0) {
        return 0;
    }
    _fmemcpy (copy, name, len);
    names[made] = copy;
    _objc_selextra = extra;
    return (SEL) ((count + 1 + made++) * 8);
}



SEL sel_getUid (const char __far *name)
/* The same as sel_registerName */
{
    return sel_registerName (name);
}
