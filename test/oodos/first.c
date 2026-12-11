/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc C6(a): the first program run under OODOS 2.x (plans/c6-oodos-programs.md,
** part 6), FIRST.816, built by cl65 -t oodos; and the same source built by the
** host's gcc, whose output it must match line for line (test/oodos/run.sh).
**
**     FIRST args WORDS...     argv, as crt0 split the command line
**     FIRST files             files: each fopen mode, write, read, seek,
**                             rename and remove, and each error with errno
**     FIRST heap              malloc and its family, in arenas and in blocks
**                             of their own across banks, and everything back
**     FIRST time              time() and clock()
**     FIRST echo              stdin from the console, to its end
**     FIRST keys              stdin, typed with Backspace (one at a line's
**                             start), ^Z at a line's start and mid-line, and
**                             Ctrl-D: three ends of the file, clearerr between
**     FIRST tmpfile           tmpfile(): written, rewound, read, and gone
**                             once closed
**     FIRST buffer            a file is fully buffered: 200 lines written in
**                             a few pieces, not a line at a time, and read
**                             back; read and write mixed by fseek, fflush and
**                             ungetc; appended to; and the console still a
**                             line at a time
**     FIRST exit N            exit(N), after atexit's functions, with output
**                             not yet flushed
**     FIRST ret N             main's return N, after an atexit function
**
** What only OODOS has (EXDEV across volumes, EBUSY for an open file, EEXIST
** for a rename onto a name there, the banks and MEM_INFO) is checked under
** OODOS and printed as a fixed line on the host. errno is printed by its name
** (errname()): strerror's words are the library's own, not the host's.
*/

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>

#ifdef __OODOS__
#include <oodos.h>
#endif

static const char* errname (int e)
{
    switch (e) {
        case 0:         return "0";
        case ENOENT:    return "ENOENT";
        case EEXIST:    return "EEXIST";
        case ENOTDIR:   return "ENOTDIR";
        case EISDIR:    return "EISDIR";
        case ENOTEMPTY: return "ENOTEMPTY";
        case ENOSPC:    return "ENOSPC";
        case EROFS:     return "EROFS";
        case ENOMEM:    return "ENOMEM";
        case EINVAL:    return "EINVAL";
        case EBUSY:     return "EBUSY";
        case EMFILE:    return "EMFILE";
        case EXDEV:     return "EXDEV";
        case EIO:       return "EIO";
        case EBADF:     return "EBADF";
        default:        return "another";
    }
}

static int Fails;

static void check (int ok, const char* what)
{
    printf ("%s: %s\n", what, ok? "ok" : "FAILED");
    Fails += !ok;
}



/* ---- argv ---------------------------------------------------------------- */

static void args (int argc, char** argv)
{
    int i;
    printf ("argc %d\n", argc);
    for (i = 0; i < argc; ++i) {
        printf ("argv[%d] [%s]\n", i, argv[i]);
    }
    check (argv[argc] == 0, "argv[argc] null");
}



/* ---- files --------------------------------------------------------------- */

static void show (const char* name)
/* The file's bytes, as text with \n and other controls shown */
{
    FILE* f = fopen (name, "rb");
    int c;
    long n = 0;
    if (f == 0) {
        printf ("show %s: %s\n", name, errname (errno));
        return;
    }
    printf ("%s [", name);
    while ((c = getc (f)) != EOF) {
        if (c >= ' ' && c < 127) {
            putchar (c);
        } else {
            printf ("\\%02x", c);
        }
        ++n;
    }
    printf ("] %ld bytes\n", n);
    fclose (f);
}

static void tryopen (const char* name, const char* mode)
/* An fopen that must fail: its errno */
{
    FILE* f;
    errno = 0;
    f = fopen (name, mode);
    printf ("fopen %s %s: %s%s\n", name, mode, f? "opened " : "", errname (errno));
    if (f) {
        fclose (f);
    }
}

static void files (void)
{
    FILE* f;
    char  buf[64];
    int   i;
    long  p;

    /* w: made, written; r: read back */
    f = fopen ("F1.TXT", "w");
    check (f != 0, "w");
    fputs ("hello\nworld\n", f);
    fprintf (f, "%d %d\n", 12345, -6);
    check (fclose (f) == 0, "fclose");
    f = fopen ("F1.TXT", "r");
    while (fgets (buf, sizeof (buf), f)) {
        printf ("line [%.*s]\n", (int) strcspn (buf, "\n"), buf);
    }
    check (feof (f) && !ferror (f), "r to the end");
    fclose (f);

    /* w again: emptied */
    f = fopen ("F1.TXT", "w");
    fputs ("first\n", f);
    fclose (f);
    show ("F1.TXT");

    /* a: each write at the end, wherever the position is */
    f = fopen ("F1.TXT", "a");
    fputs ("second\n", f);
    fseek (f, 0, SEEK_SET);
    fputs ("third\n", f);
    fclose (f);
    show ("F1.TXT");

    /* r+: read and write, not emptied */
    f = fopen ("F1.TXT", "r+");
    check (f != 0, "r+");
    fseek (f, 6, SEEK_SET);
    fputs ("SECOND", f);
    rewind (f);
    fgets (buf, sizeof (buf), f);
    printf ("r+ first line [%.*s]\n", (int) strcspn (buf, "\n"), buf);
    fclose (f);
    show ("F1.TXT");

    /* w+: emptied, then read back */
    f = fopen ("F1.TXT", "w+");
    fputs ("w+ text\n", f);
    rewind (f);
    fgets (buf, sizeof (buf), f);
    printf ("w+ read [%.*s]\n", (int) strcspn (buf, "\n"), buf);
    fclose (f);

    /* a+: read from anywhere, write at the end */
    f = fopen ("F1.TXT", "a+");
    fputs ("a+ end\n", f);
    rewind (f);
    fgets (buf, sizeof (buf), f);
    printf ("a+ read [%.*s]\n", (int) strcspn (buf, "\n"), buf);
    fseek (f, 0, SEEK_END);
    printf ("a+ length %ld\n", ftell (f));
    fclose (f);
    show ("F1.TXT");

    /* r on a name not there; r+ too, which doesn't make it */
    tryopen ("NONE.TXT", "r");
    tryopen ("NONE.TXT", "r+");
    show ("NONE.TXT");

    /* x: refused if it is there; made if it isn't */
    tryopen ("F1.TXT", "wx");
    f = fopen ("F2.TXT", "wbx");
    check (f != 0, "wbx made F2.TXT");
    if (f) {
        fclose (f);
    }
    tryopen ("F2.TXT", "w+x");

    /* binary: every byte, \n and 0 among them, back as written */
    f = fopen ("F2.TXT", "wb");
    for (i = 0; i < 256; ++i) {
        putc (i, f);
    }
    fclose (f);
    f = fopen ("F2.TXT", "rb");
    for (i = 0; i < 256 && getc (f) == i; ++i) {
    }
    check (i == 256 && getc (f) == EOF, "256 bytes back");
    fclose (f);

    /* seek: past the end, a gap that reads as zeros; from the end; ftell */
    f = fopen ("F3.TXT", "w+b");
    fputs ("abc", f);
    check (fseek (f, 1000, SEEK_SET) == 0, "seek past the end");
    putc ('z', f);
    printf ("ftell %ld\n", ftell (f));
    fseek (f, -1, SEEK_END);
    i = getc (f);
    printf ("last byte %c at %ld\n", i, ftell (f) - 1);
    fseek (f, 500, SEEK_SET);
    printf ("gap byte %d\n", getc (f));
    fseek (f, -2, SEEK_CUR);
    p = ftell (f);
    printf ("seek back to %ld\n", p);
    errno = 0;
    i = fseek (f, -5000, SEEK_CUR) == 0;
    printf ("seek before 0: %d %s\n", i, errname (errno));
    fclose (f);

    /* a folder on the way that isn't one, or isn't there; a folder written */
    tryopen ("F1.TXT/X.TXT", "r");
    tryopen ("NODIR/X.TXT", "w");
    tryopen ("DIR", "w");

    /* rename and remove */
    check (rename ("F1.TXT", "F4.TXT") == 0, "rename");
    show ("F1.TXT");
    show ("F4.TXT");
    errno = 0;
    i = rename ("NONE.TXT", "X.TXT");
    printf ("rename none: %d %s\n", i, errname (errno));
#ifdef __OODOS__
    errno = 0;
    i = rename ("F4.TXT", "F2.TXT");
    printf ("rename onto a name there: %d %s\n", i, errname (errno));
    errno = 0;
    i = rename ("F4.TXT", "SYSTEM:/F4.TXT");
    printf ("rename to another volume: %d %s\n", i, errname (errno));
    /* By another name for it: OOCLib's remove() refuses a name its own
    ** streams have open itself, without errno
    */
    f = fopen ("F4.TXT", "r");
    errno = 0;
    i = remove ("T:/F4.TXT");
    printf ("remove an open file: %d %s\n", i, errname (errno));
    fclose (f);
#else
    printf ("rename onto a name there: -1 EEXIST\n");
    printf ("rename to another volume: -1 EXDEV\n");
    printf ("remove an open file: -1 EBUSY\n");
#endif
    check (remove ("F4.TXT") == 0, "remove");
    errno = 0;
    i = remove ("F4.TXT");
    printf ("remove again: %d %s\n", i, errname (errno));
    errno = 0;
    i = remove ("DIR");
    printf ("remove a folder with a file in it: %d %s\n", i, errname (errno));
    remove ("F2.TXT");
    remove ("F3.TXT");
}



/* ---- the heap ------------------------------------------------------------ */

#define SMALL 120
static char* Small[SMALL];
static unsigned SmallN[SMALL];

static unsigned long addr (const void* p)
{
    return (unsigned long) p;
}

static int within_bank (const void* p, unsigned long n)
/* p's n bytes in one bank, not its last byte (spec/abi-65816.md 9.3) */
{
#ifdef __OODOS__
    return (addr (p) & 0xFFFF) + n - 1 <= 0xFFFE;
#else
    (void) p;
    (void) n;
    return 1;
#endif
}

static int filled (const char* p, unsigned n, unsigned char v)
{
    unsigned i;
    for (i = 0; i < n; ++i) {
        if ((unsigned char) p[i] != v) {
            return 0;
        }
    }
    return 1;
}

#ifdef __OODOS__
static void info (struct oodos_mem_info* m)
{
    m->len = sizeof (*m);
    oodos_callp (MEM_INFO, m);
}
#endif

static int pattern (void)
/* Small blocks of many sizes, every other freed, some grown and shrunk, and
** a few too big for an arena; all filled and checked; all freed. 1 if every
** block was had and kept its bytes.
*/
{
    unsigned i;
    int ok = 1;
    char* big[3];
    static const unsigned bigN[3] = { 5000, 20000, 40000u };

    for (i = 0; i < SMALL; ++i) {
        SmallN[i] = 1 + (i * 37u) % 300;
        Small[i] = malloc (SmallN[i]);
        if (Small[i] == 0 || !within_bank (Small[i], SmallN[i])) {
            return 0;
        }
        memset (Small[i], (int) i, SmallN[i]);
    }
    for (i = 0; i < SMALL; i += 2) {
        free (Small[i]);
        Small[i] = 0;
    }
    for (i = 0; i < 3; ++i) {
        big[i] = malloc (bigN[i]);
        if (big[i] == 0 || !within_bank (big[i], bigN[i])) {
            return 0;
        }
        memset (big[i], 0xB0 + i, bigN[i]);
    }
    for (i = 1; i < SMALL; i += 4) {
        unsigned n = SmallN[i] * 2 + 10;
        char* p = realloc (Small[i], n);
        if (p == 0 || !filled (p, SmallN[i], (unsigned char) i) || !within_bank (p, n)) {
            return 0;
        }
        memset (p + SmallN[i], (int) i, n - SmallN[i]);
        Small[i] = p;
        SmallN[i] = n;
    }
    for (i = 3; i < SMALL; i += 4) {
        Small[i] = realloc (Small[i], 1);
        SmallN[i] = 1;
    }
    for (i = 0; i < SMALL; ++i) {
        if (Small[i] != 0 && !filled (Small[i], SmallN[i], (unsigned char) i)) {
            ok = 0;
        }
    }
    for (i = 0; i < 3; ++i) {
        if (!filled (big[i], bigN[i], (unsigned char) (0xB0 + i))) {
            ok = 0;
        }
        free (big[i]);
    }
    for (i = 0; i < SMALL; ++i) {
        free (Small[i]);
        Small[i] = 0;
    }
    return ok;
}

static void heap (void)
{
    char* a;
    char* b;
    char* c;
    void* m;
    unsigned* z;
    unsigned i;
#ifdef __OODOS__
    struct oodos_mem_info before, after;
#endif

#ifdef __OODOS__
    {
        /* The program's first block: an arena in the data bank */
        static int in_data;
        char* s = malloc (10);
        check ((addr (s) >> 16) == (addr (&in_data) >> 16), "the first arena in the data bank");
        free (s);
    }
#else
    check (1, "the first arena in the data bank");
#endif

    /* The first pattern makes the arenas it needs, which are kept */
    check (pattern (), "the pattern, first");
#ifdef __OODOS__
    info (&before);
#endif
    check (pattern (), "the pattern, again");
#ifdef __OODOS__
    info (&after);
    check (after.blocks == before.blocks && after.bpages == before.bpages && after.free == before.free,
           "MEM_INFO the same after it");
#else
    check (1, "MEM_INFO the same after it");
#endif

    /* calloc's zeros; posix_memalign's alignment, in an arena and alone */
    z = calloc (100, sizeof (unsigned));
    for (i = 0; i < 100 && z[i] == 0; ++i) {
    }
    check (i == 100, "calloc zeroed");
    free (z);
    check (posix_memalign (&m, 256, 1000) == 0 && (addr (m) & 255) == 0, "posix_memalign 256 in an arena");
    free (m);
    check (posix_memalign (&m, 4096, 10000) == 0 && (addr (m) & 4095) == 0, "posix_memalign 4096 alone");
    free (m);

    /* Whole banks: the most one block holds, two of them, in two banks */
    a = malloc (65529u);
    b = malloc (65529u);
    check (a != 0 && b != 0, "malloc 65529 twice");
    if (a && b) {
        memset (a, 0xAA, 65529u);
        memset (b, 0xBB, 65529u);
        check (filled (a, 65529u, 0xAA) && filled (b, 65529u, 0xBB), "each kept its bytes");
        check (within_bank (a, 65529u) && within_bank (b, 65529u), "neither has a bank's last byte");
#ifdef __OODOS__
        check ((addr (a) >> 16) != (addr (b) >> 16), "in two banks");
#else
        check (1, "in two banks");
#endif
    }
    free (a);
    free (b);
#ifdef __OODOS__
    /* A byte more than a bank holds once its last byte is left out */
    errno = 0;
    c = malloc (65530u);
    printf ("malloc 65530: %s %s\n", c? "had" : "none", errname (errno));
    free (c);
#else
    (void) c;
    printf ("malloc 65530: none ENOMEM\n");
#endif
#ifdef __OODOS__
    info (&after);
    check (after.blocks == before.blocks && after.bpages == before.bpages, "MEM_INFO back where it was");
#else
    check (1, "MEM_INFO back where it was");
#endif
}



/* ---- time ---------------------------------------------------------------- */

static void times (void)
{
    time_t t = time (0);
    struct tm* tm = gmtime (&t);
    clock_t c0 = clock ();
    clock_t c1;
    unsigned long spins = 0;

    check (t != (time_t) -1, "time");
    check (tm != 0 && tm->tm_year + 1900 >= 2026 && tm->tm_year + 1900 < 2200, "the year");
    do {
        c1 = clock ();
        ++spins;
    } while (c1 - c0 < CLOCKS_PER_SEC / 20 && spins < 100000000UL);
    check (c1 - c0 >= CLOCKS_PER_SEC / 20, "clock a twentieth of a second on");
}



/* ---- stdin --------------------------------------------------------------- */

static void echo (void)
{
    char line[80];
    while (fgets (line, sizeof (line), stdin)) {
#ifndef __OODOS__
        fputs (line, stdout);           /* what OODOS's console echoes as it is typed */
#endif
        printf ("got [%.*s]\n", (int) strcspn (line, "\n"), line);
    }
    printf ("end of stdin\n");
}



/* stdin as run.sh's harness types it for the keys run:
**     a b BS c CR   BS q CR   ^Z   d e ^Z   f CR   Ctrl-D
** Three ends of the file, clearerr() after each. On the host, the same rounds
** are what the console makes of the keys, written to a file and read by
** stdio (its end mid-line in the second), and OODOS's echo of each line is
** printed before it is reported.
*/
static void keys (void)
{
    char        line[80];
    int         round;
    FILE*       in = stdin;
#ifndef __OODOS__
    static const char* const Rounds[] = { "ac\nq\n", "de", "f\n" };
    static const char* const Echoes[] = { "ab\b \bc\n", "q\n", "de", "f\n" };
    unsigned    k = 0;
#endif

    for (round = 0; round < 3; ++round) {
#ifndef __OODOS__
        in = fopen ("KEYS.TXT", "w+");
        fputs (Rounds[round], in);
        rewind (in);
#endif
        while (fgets (line, sizeof (line), in)) {
            size_t n = strcspn (line, "\n");
#ifndef __OODOS__
            fputs (Echoes[k++], stdout);
#endif
            printf ("got [%.*s]%s\n", (int) n, line, line[n]? "" : " without a newline");
        }
        printf ("end of the file %d: %d\n", round + 1, feof (in) != 0);
#ifdef __OODOS__
        clearerr (in);
#else
        fclose (in);
        remove ("KEYS.TXT");
#endif
    }
}



/* ---- tmpfile ------------------------------------------------------------- */

static void tmp (void)
{
    char  buf[32];
    FILE* f = tmpfile ();
    FILE* g;

    check (f != 0, "tmpfile");
    if (f == 0) {
        return;
    }
    fputs ("scratch\n", f);
    rewind (f);
    if (fgets (buf, sizeof (buf), f) == 0) {
        strcpy (buf, "nothing");
    }
    printf ("tmpfile read [%.*s]\n", (int) strcspn (buf, "\n"), buf);
#ifdef __OODOS__
    /* oocc's tmpfile(): the first free tmpNNNNN.ooc in the current folder */
    g = fopen ("tmp00001.ooc", "rb");
    check (g != 0, "tmpfile a file while open");
    if (g) {
        fclose (g);
    }
#else
    check (1, "tmpfile a file while open");
#endif
    check (fclose (f) == 0, "tmpfile closed");
#ifdef __OODOS__
    errno = 0;
    g = fopen ("tmp00001.ooc", "rb");
    check (g == 0 && errno == ENOENT, "tmpfile gone once closed");
#else
    (void) g;
    check (1, "tmpfile gone once closed");
#endif
}



/* ---- buffering ----------------------------------------------------------- */

#define LINES   200

static int text (char* buf, int i)
/* Line i of B.TXT, as a BASIC program's saved line: its length */
{
    return sprintf (buf, "%d PRINT \"line %d of the file, read back\"\n", 10 * (i + 1), i + 1);
}

static long length (const char* name)
/* The file's length as the file system has it, by its name: -1 if none */
{
    struct stat st;
    return stat (name, &st) == 0? (long) st.st_size : -1L;
}

static int readback (FILE* f, int n)
/* f's next n lines are text()'s 0 to n-1: 1 if so */
{
    char want[64];
    char got[64];
    int  i;

    for (i = 0; i < n; ++i) {
        text (want, i);
        if (fgets (got, sizeof (got), f) == 0 || strcmp (got, want) != 0) {
            return 0;
        }
    }
    return 1;
}

static void buffer (void)
{
    FILE* f;
    char  line[64];
    char  want[64];
    long  total = 0;
    long  at101 = 0;
    long  last = 0;
    long  now;
    long  bound;
    int   pieces = 0;
    int   i;
    int   c;

    /* Written a line at a time: the file grows in a few pieces, each a full
    ** buffer but the last (at most one a 2 KB buffer and one more, so 4 for
    ** these 7 KB; the host's library has larger buffers, so fewer). A
    ** line-buffered file, as OOCLib's were before, is an OODOS write a line:
    ** 200 pieces.
    */
    f = fopen ("B.TXT", "w");
    check (f != 0, "w");
    if (f == 0) {
        return;
    }
    for (i = 0; i < LINES; ++i) {
        total += text (line, i);
        fputs (line, f);
        if ((now = length ("B.TXT")) != last) {
            ++pieces;
            last = now;
        }
    }
    check (fclose (f) == 0, "fclose");
    if ((now = length ("B.TXT")) != last) {
        ++pieces;
    }
    bound = (total + 2047) / 2048 + 1;
    printf ("%d lines, %ld bytes\n", LINES, total);
    check (now == total, "all of it in the file once closed");
    check (pieces <= bound, "written in a few pieces, not a line at a time");
    if (pieces > bound) {
        printf ("%d pieces, more than %ld\n", pieces, bound);
    }

    /* Read back as written */
    f = fopen ("B.TXT", "r");
    check (f != 0 && readback (f, LINES) && fgets (line, sizeof (line), f) == 0 && feof (f), "read back");
    if (f) {
        fclose (f);
    }

    /* w+: written, then read and written by turns, with fseek or fflush
    ** between a write and a read as C requires, and a seek between a read
    ** and a write
    */
    f = fopen ("B.TXT", "w+");
    for (i = 0; i < LINES; ++i) {
        if (i == 100) {
            at101 = ftell (f);
        }
        text (line, i);
        fputs (line, f);
    }
    check (ftell (f) == total, "ftell after writing");
    check (fseek (f, at101, SEEK_SET) == 0 && fgets (line, sizeof (line), f) != 0, "fseek back and read");
    text (want, 100);
    check (strcmp (line, want) == 0, "line 101 read back");
    now = ftell (f);
    check (fseek (f, 0, SEEK_CUR) == 0 && fputs ("XYZ", f) >= 0, "fseek, then write over line 102");
    check (ftell (f) == now + 3, "ftell after writing over");
    check (fflush (f) == 0, "fflush");
    text (want, 101);
    check (fgets (line, sizeof (line), f) != 0 && strcmp (line, want + 3) == 0, "read after fflush");
    c = getc (f);
    now = ftell (f);
    check (c != EOF && ungetc (c, f) == c && ftell (f) == now - 1 && getc (f) == c, "ungetc");
    check (fseek (f, 0, SEEK_END) == 0 && fputs ("end\n", f) >= 0, "fseek to the end, then write");
    rewind (f);
    want[0] = 0;
    for (i = 0; fgets (line, sizeof (line), f) != 0; ++i) {
        if (i == 101 && strncmp (line, "XYZ", 3) != 0) {
            break;
        }
        strcpy (want, line);
    }
    check (i == LINES + 1 && strcmp (want, "end\n") == 0, "201 lines, 102 written over");
    check (fclose (f) == 0, "fclose");

    /* a: appended at the end */
    f = fopen ("B.TXT", "a");
    for (i = 0; i < 20; ++i) {
        fprintf (f, "appended %d\n", i);
    }
    check (fclose (f) == 0, "a, appended");
    printf ("length %ld\n", length ("B.TXT"));
    remove ("B.TXT");

    /* The console a line at a time: what stdout printed before stderr is
    ** before it (on the host, where stdout is a file and stderr isn't kept,
    ** its line is printed to stdout after a flush)
    */
    printf ("console: a line on stdout\n");
#ifdef __OODOS__
    fputs ("console: then one on stderr\n", stderr);
#else
    fflush (stdout);
    fputs ("console: then one on stderr\n", stdout);
#endif
    printf ("console: and stdout again\n");
}



/* ---- exit ---------------------------------------------------------------- */

static void first (void)
{
    printf ("atexit: first registered, last run\n");
}

static void second (void)
{
    printf ("atexit: second registered, first run\n");
}

static void returned (void)
{
    printf ("atexit: after main returned\n");
}



int main (int argc, char** argv)
{
    const char* what = argc > 1? argv[1] : "";

    if (strcmp (what, "args") == 0) {
        args (argc, argv);
    } else if (strcmp (what, "files") == 0) {
        files ();
    } else if (strcmp (what, "heap") == 0) {
        heap ();
    } else if (strcmp (what, "time") == 0) {
        times ();
    } else if (strcmp (what, "echo") == 0) {
        echo ();
    } else if (strcmp (what, "keys") == 0) {
        keys ();
    } else if (strcmp (what, "tmpfile") == 0) {
        tmp ();
    } else if (strcmp (what, "buffer") == 0) {
        buffer ();
    } else if (strcmp (what, "exit") == 0 && argc > 2) {
        atexit (first);
        atexit (second);
        printf ("not yet flushed: ");
        printf ("exit %d", atoi (argv[2]));
        exit (atoi (argv[2]));
    } else if (strcmp (what, "ret") == 0 && argc > 2) {
        atexit (returned);
        return atoi (argv[2]);
    } else {
        printf ("first: args, files, heap, time, echo, keys, tmpfile, buffer, exit N or ret N\n");
        return 100;
    }
    printf ("%s: %d failed\n", what, Fails);
    return Fails;
}
