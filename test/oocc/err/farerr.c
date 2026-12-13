/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 1.5: the __far qualifier's errors in MEDIUM (spec/abi-65816.md 9.10). A far pointer made a near one without a
** cast (assigned, initialised, passed or returned), and __far on an object or a pointer object itself rather than on
** what a pointer points at: an error on each line marked ERR, of the two messages test/oocc/run.sh looks for, and no
** other message. Near to far, the lines not marked, is silent. */

char __far *fp;
const char __far *cfp;
char *np;
const char *cnp;
__far int obj;                          /* ERR */
char * __far pobj;                      /* ERR */
int __far arr[3];                       /* ERR */
struct s { int __far m; char __far *ok; } sv;   /* ERR */

void take (char *p);
void anon (__far int);                  /* ERR */
void takef (const char __far *p);

char *ret (void)
{
    return fp;                          /* ERR */
}

char __far *retf (void)
{
    return np;
}

void g (char __far *ok, __far int x)    /* ERR */
{
    char *a = fp;                       /* ERR */
    __far char loc;                     /* ERR */
    char __far *b = np;
    np = fp;                            /* ERR */
    cnp = cfp;                          /* ERR */
    cnp = fp;                           /* ERR */
    take (fp);                          /* ERR */
    take (ok);                          /* ERR */
    takef (np);
    takef (cnp);
    fp = np;
    cfp = np;
    sv.ok = np;
    (void) a; (void) b; (void) loc; (void) x;
}
