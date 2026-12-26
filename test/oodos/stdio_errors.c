/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#225: stdio's error paths, on OODOS (test/oodos/run.sh, STDIOERR.816,
** on a volume of its own, against stdio_errors.txt), by test_short_stdout's
** full volume (short_stdout.c): filled here, then a probe of what it takes,
** written by write(1, ...) with no buffer (PROC_OUTBUF 0), where OODOS's
** count is the bytes that reached the file. Three tests:
**
**   - stdio_fwrite_lbf_short_flush: stdout, line-buffered, to A.TXT, the
**     volume's room but 5 bytes taken by write(1, ...), then fwrite of a line
**     and a part: its flush takes 5 of the line's bytes. Room is made
**     (SPARE2.TXT removed), stdout is B.TXT, and fflush(stdout) writes the
**     rest. A.TXT and B.TXT, together, must be what fwrite was given, each
**     byte once: stdio kept the rest of the line, then the part, in its
**     buffer, not some of the line twice.
**   - stdio_fclose_failed_flush: on the volume full again, fclose of a stream
**     whose flush fails is EOF and closes it: its handle is closed (EBADF)
**     and, round after round, more than OODOS's 32 handles, fopen gets a
**     stream. Then a stream whose handle was the errors stream, which
**     OODOS's FS_CLOSE fails (E_NOSPACE: what was printed to it didn't reach
**     the file): fclose is EOF, errno ENOSPC.
**   - stdio_vfprintf_failed_flush: stdout, its buffer the first 256 bytes of
**     Area, to H.TXT on the volume full again: a printf whose %s, longer
**     than the buffer, fails its flush part way, then verbatim bytes. It is
**     EOF, errno the flush's ENOSPC (not EBADF, from the putc's refused
**     after it), and Area's bytes past the buffer are as they were: the
**     verbatim bytes weren't stored past its end. Then room is made
**     (SPARE3.TXT removed) and what the buffer holds written to G.TXT, so
**     the next test starts from an empty buffer, and the volume is filled
**     again.
**   - stdio_clearerr_after_failed_flush: stdout, its buffer the first 256
**     bytes of Area, to C.TXT on the full volume: 256 fputc's, the last one's
**     flush failing, clearerr(stdout), then fputc, puts and printf. Each is
**     EOF (the full buffer can't be flushed), and Area's bytes past the
**     buffer are as they were: nothing was stored past its end.
**
** The results go to the errors stream, the console, by CON_EWRITE, and stdout
** is left on C.TXT to the end, as short_stdout.c leaves it: what failed stays
** in its buffer, and the program's end can't write it either.
*/

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <oodos.h>

#define CON_EWRITE      0x0104u         /* OODOS 2.3; not yet <oodos.h>'s */
#define PROC_OUTBUF     0x040Eu         /* OODOS 2.3; likewise */

#define BUF     256                     /* stdout's buffer, in Area */
#define GUARD   16                      /* Area's bytes past it */
#define ROUNDS  40                      /* more than OODOS's 32 handles */

static char             Chunk[1024];
static char             Got[64];
static char             Said[96];
static char             Area[BUF + GUARD];
static char             Long[BUF + 45];         /* longer than the buffer */

/* stdout to the file Fd (a handle plus 2), or with -1 the console again */
static void Stdout (int Fd)
{
    struct oodos_proc_stdio B;
    B.len = sizeof (B);
    B.flags = SIF_OUT;
    B.out = Fd < 0? PROC_CONSOLE : (unsigned) Fd - 2;
    oodos_callp (PROC_STDIO, &B);
}

/* The errors stream to the file Fd, or with -1 the console again */
static void Errors (int Fd)
{
    struct oodos_proc_stdio B;
    B.len = sizeof (B);
    B.flags = SIF_ERR;
    B.err = Fd < 0? PROC_CONSOLE : (unsigned) Fd - 2;
    oodos_callp (PROC_STDIO, &B);
}

/* The file Name: Xs bytes 'x', then Tail, and nothing more */
static int Holds (const char* Name, long Xs, const char* Tail)
{
    long N = 0;
    long Len = Xs + (long) strlen (Tail);
    int  R, I, Ok = 1;
    int  Fd = open (Name, O_RDONLY);
    if (Fd < 0) {
        return 0;
    }
    while ((R = (int) read (Fd, Got, sizeof (Got))) > 0) {
        for (I = 0; I < R; ++I, ++N) {
            if (N >= Len || Got[I] != (N < Xs? 'x' : Tail[N - Xs])) {
                Ok = 0;
            }
        }
    }
    close (Fd);
    return Ok && N == Len;
}

/* A file Name made, empty */
static void Make (const char* Name)
{
    close (open (Name, O_WRONLY | O_CREAT | O_TRUNC));
}

/* A file Name written until the volume takes no more: errno ENOSPC */
static int Fill (const char* Name)
{
    int Fd = open (Name, O_WRONLY | O_CREAT | O_TRUNC);
    int E;
    errno = 0;
    while (write (Fd, Chunk, sizeof (Chunk)) > 0) {
    }
    E = errno;
    close (Fd);
    return E == ENOSPC;
}

static void Say (const char* What, int Ok)
{
    sprintf (Said, "%s: %s\r\n", What, Ok? "ok" : "FAILED");
    oodos_callp (CON_EWRITE, Said);
}

int main (void)
{
    static const char Line[] = "abcdefghij\nABCDE";    /* a line and a part */
    int         Fd, Fb, R, E, W, WE, Cut, Fl, Ok, Failed, R1, R2, R3;
    unsigned    I;
    long        Took, Left;
    FILE*       F;

    /* stdout's buffer, line-buffered as it was, and the bytes past it */
    memset (Area, 'G', sizeof (Area));
    setvbuf (stdout, Area, _IOLBF, BUF);

    /* The volume, nearly full; SPARE2.TXT and SPARE3.TXT room for later, and the files
    ** the full volume's tests write to made now
    */
    memset (Chunk, 'f', sizeof (Chunk));
    Fd = open ("SPARE.TXT", O_WRONLY | O_CREAT | O_TRUNC);
    R = write (Fd, Chunk, sizeof (Chunk));
    R += write (Fd, Chunk, sizeof (Chunk));
    close (Fd);
    Fd = open ("SPARE2.TXT", O_WRONLY | O_CREAT | O_TRUNC);
    R += write (Fd, Chunk, sizeof (Chunk));
    R += write (Fd, Chunk, sizeof (Chunk));
    close (Fd);
    Fd = open ("SPARE3.TXT", O_WRONLY | O_CREAT | O_TRUNC);
    R += write (Fd, Chunk, sizeof (Chunk));
    R += write (Fd, Chunk, sizeof (Chunk));
    close (Fd);
    Make ("C.TXT");
    Make ("D.TXT");
    Make ("E.TXT");
    Make ("G.TXT");
    Make ("H.TXT");
    Ok = Fill ("FILL.TXT");
    remove ("SPARE.TXT");
    Say ("stdio: the volume filled", R == 6 * (int) sizeof (Chunk) && Ok);

    /* No buffer: PROBE.TXT written until it runs short */
    oodos_call (PROC_OUTBUF, 0);
    memset (Chunk, 'x', sizeof (Chunk));
    Fd = open ("PROBE.TXT", O_WRONLY | O_CREAT | O_TRUNC);
    Stdout (Fd);
    Took = 0;
    while ((R = (int) write (1, Chunk, sizeof (Chunk))) == (int) sizeof (Chunk)) {
        Took += R;
    }
    if (R > 0) {
        Took += R;
    }
    Stdout (-1);
    close (Fd);
    remove ("PROBE.TXT");
    Say ("stdio: the probe", Took > 8);

    /* stdio_fwrite_lbf_short_flush: A.TXT, its room but 5 bytes taken, then
    ** the line and its part, of which the flush takes "abcde"
    */
    Fd = open ("A.TXT", O_WRONLY | O_CREAT | O_TRUNC);
    Stdout (Fd);
    Left = Took - 5;
    while (Left > 0) {
        unsigned K = Left < (long) sizeof (Chunk)? (unsigned) Left : sizeof (Chunk);
        if ((unsigned) write (1, Chunk, K) != K) {
            break;
        }
        Left -= K;
    }
    Cut = Left == 0 && fwrite (Line, 1, sizeof (Line) - 1, stdout) < sizeof (Line) - 1 && ferror (stdout);
    remove ("SPARE2.TXT");
    Fb = open ("B.TXT", O_WRONLY | O_CREAT | O_TRUNC);
    Stdout (Fb);
    clearerr (stdout);
    Fl = fflush (stdout);
    Stdout (-1);
    close (Fd);
    close (Fb);
    Say ("stdio_fwrite_lbf_short_flush: fwrite cut short", Cut);
    Say ("stdio_fwrite_lbf_short_flush: fflush with room", Fl == 0);
    Say ("stdio_fwrite_lbf_short_flush: each byte written once",
         Holds ("A.TXT", Took - 5, "abcde") && Holds ("B.TXT", 0, "fghij\r\nABCDE"));

    /* The volume full again */
    memset (Chunk, 'f', sizeof (Chunk));
    Say ("stdio: the volume filled again", Fill ("FILL2.TXT"));

    /* stdio_vfprintf_failed_flush: stdout to H.TXT, and a printf whose
    ** conversion's putc fails its flush, verbatim bytes after it
    */
    memset (Long, 'v', sizeof (Long) - 1);
    Fd = open ("H.TXT", O_WRONLY);
    Stdout (Fd);
    errno = 0;
    R = printf ("%sZZZZ", Long);
    E = errno;
    Ok = 1;
    for (I = BUF; I < sizeof (Area); ++I) {
        if (Area[I] != 'G') {
            Ok = 0;
        }
    }
    Failed = ferror (stdout) != 0;
    remove ("SPARE3.TXT");
    Fb = open ("G.TXT", O_WRONLY);
    Stdout (Fb);
    clearerr (stdout);
    Fl = fflush (stdout);
    Stdout (-1);
    close (Fd);
    close (Fb);
    memset (Area + BUF, 'G', GUARD);
    Say ("stdio_vfprintf_failed_flush: printf EOF", R == EOF && Failed);
    Say ("stdio_vfprintf_failed_flush: its errno ENOSPC", E == ENOSPC);
    Say ("stdio_vfprintf_failed_flush: past the buffer as it was", Ok);
    Say ("stdio_vfprintf_failed_flush: the buffer written with room", Fl == 0);
    Say ("stdio: the volume filled again", Fill ("FILL3.TXT"));

    /* stdio_clearerr_after_failed_flush: stdout to C.TXT, its buffer filled
    ** and its flush failed, then clearerr and more
    */
    Fd = open ("C.TXT", O_WRONLY);
    Stdout (Fd);
    R = 0;
    for (I = 0; I < BUF; ++I) {
        R = fputc ('y', stdout);
    }
    Failed = R == EOF && ferror (stdout);
    clearerr (stdout);
    R1 = fputc ('1', stdout);
    R2 = puts ("2");
    R3 = printf ("3");
    Ok = 1;
    for (I = BUF; I < sizeof (Area); ++I) {
        if (Area[I] != 'G') {
            Ok = 0;
        }
    }
    Say ("stdio_clearerr_after_failed_flush: the flush failed", Failed);
    Say ("stdio_clearerr_after_failed_flush: past the buffer as it was", Ok);
    Say ("stdio_clearerr_after_failed_flush: fputc, puts and printf EOF", R1 == EOF && R2 == EOF && R3 < 0);

    /* stdio_fclose_failed_flush: a stream whose handle was the errors stream,
    ** printed to and short: FS_CLOSE's E_NOSPACE, and the errors stream the
    ** console again
    */
    F = fopen ("E.TXT", "a");
    Fd = F != 0? fileno (F) : -1;
    Errors (Fd);
    oodos_callp (CON_EWRITE, "e\r\n");
    W = oodos_a;
    errno = 0;
    R = F != 0? fclose (F) : 0;
    E = errno;
    Errors (-1);
    Say ("stdio_fclose_failed_flush: the errors stream short", W < 3);
    Say ("stdio_fclose_failed_flush: a failing close EOF", R == EOF);
    Say ("stdio_fclose_failed_flush: its errno ENOSPC", E == ENOSPC);

    /* stdio_fclose_failed_flush: a byte in a stream's buffer that its flush
    ** can't write
    */
    F = fopen ("D.TXT", "a");
    Fd = F != 0? fileno (F) : -1;
    errno = 0;
    R = F != 0 && fputc ('q', F) == 'q'? fclose (F) : 0;
    E = errno;
    errno = 0;
    W = (int) write (Fd, "q", 1);
    WE = errno;
    Say ("stdio_fclose_failed_flush: a failing flush EOF", R == EOF);
    Say ("stdio_fclose_failed_flush: its errno ENOSPC", E == ENOSPC);
    Say ("stdio_fclose_failed_flush: its handle closed", W == -1 && WE == EBADF);
    for (I = 0; I < ROUNDS; ++I) {
        F = fopen ("D.TXT", "a");
        if (F == 0 || fputc ('q', F) != 'q' || fclose (F) != EOF) {
            break;
        }
    }
    Say ("stdio_fclose_failed_flush: fopen a stream every round", I == ROUNDS);
    return 0;
}
