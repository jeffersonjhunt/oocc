/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#200, test_short_stdout: stdout redirected to a file on a nearly full
** volume, on OODOS (test/oodos/run.sh, SHORTOUT.816, on a volume of its own,
** against short_stdout.txt). It guards output lost silently when a
** redirected stdout fills its volume: CON_WRITE's count is short then, and
** the library must say so, not tell the program every byte went.
**
** The volume is filled here: SPARE.TXT, two blocks, then FILL.TXT until the
** volume takes no more, then SPARE.TXT removed.
**
** First with no buffer (PROC_OUTBUF 0), where OODOS's count is the bytes
** that reached the file, so it must stop at an exact byte (R200-1):
**
**   - PROBE.TXT as stdout, written by write(1, ...) until it runs short: the
**     counts, added, are the file's length, and errno is ENOSPC;
**   - PROBE.TXT removed, the volume as it was, and EXACT.TXT written so that
**     a '\n' falls where the volume ends: its CR is the file's last byte, its
**     LF doesn't fit. write's count must stop before the '\n', and the file
**     hold the bytes counted and that CR, nothing else.
**
** Then the buffer as it was. stdout is OUT.TXT, by PROC_STDIO, with OODOS's
** default buffer, as the shell's > gives it, and lines are printed until
** printf fails. Then:
**
**   - printf went negative, ferror(stdout) is set and errno is ENOSPC;
**   - write(1, ...) gives a short count or -1, and errno is ENOSPC;
**   - OUT.TXT holds a leading part of what was printed, '\n' as CR LF:
**     nothing lost in the middle, nothing written twice.
**
** OODOS's count is of bytes taken into its buffer, not written, so how much
** of it OUT.TXT holds isn't checked (oodos issue 250: a failed flush's count
** is 0 though some of its bytes may have gone). The results go to the errors
** stream, the console, by CON_EWRITE (OODOS 2.3), stdout left as it is to the
** end: what failed in stdio's buffer stays there, and the program's end
** can't write it either.
*/

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <oodos.h>

#define CON_EWRITE      0x0104u         /* OODOS 2.3; not yet <oodos.h>'s */
#define PROC_OUTBUF     0x040Eu         /* OODOS 2.3; likewise */

#define LINES   2000            /* more than the volume's 256 KB */

static char             Chunk[1024];
static char             Got[64];
static char             Said[80];

/* stdout to the file Fd (a handle plus 2), or with -1 the console again */
static void Stdout (int Fd)
{
    struct oodos_proc_stdio B;
    B.len = sizeof (B);
    B.flags = SIF_OUT;
    B.out = Fd < 0? PROC_CONSOLE : (unsigned) Fd - 2;
    oodos_callp (PROC_STDIO, &B);
}

/* The file Name: Len bytes, every one 'x' but the last, which is Last */
static int Holds (const char* Name, long Len, char Last)
{
    long N = 0;
    int  R, I, Ok = 1;
    int  Fd = open (Name, O_RDONLY);
    if (Fd < 0) {
        return 0;
    }
    while ((R = (int) read (Fd, Got, sizeof (Got))) > 0) {
        for (I = 0; I < R; ++I, ++N) {
            if (Got[I] != (N == Len - 1? Last : 'x')) {
                Ok = 0;
            }
        }
    }
    close (Fd);
    return Ok && N == Len;
}

static void Say (const char* What, int Ok)
{
    sprintf (Said, "short: %s: %s\r\n", What, Ok? "ok" : "FAILED");
    oodos_callp (CON_EWRITE, Said);
}

/* Line I as printf prints it */
static int Line (char* To, unsigned I)
{
    return sprintf (To, "%04u abcdefghijklmnopqrstuvwxyz\n", I);
}

int main (void)
{
    int         Fd, Fill, R, E, Neg, Err, WR, WE, Prefix;
    unsigned    I, J, Last;
    int         C;
    FILE*       F;
    struct oodos_proc_stdio B;
    long        Took, Left;
    unsigned    Was;

    /* The volume, nearly full */
    memset (Chunk, 'f', sizeof (Chunk));
    Fd = open ("SPARE.TXT", O_WRONLY | O_CREAT | O_TRUNC);
    R = write (Fd, Chunk, sizeof (Chunk));
    R += write (Fd, Chunk, sizeof (Chunk));
    close (Fd);
    Fill = open ("FILL.TXT", O_WRONLY | O_CREAT | O_TRUNC);
    errno = 0;
    while (write (Fill, Chunk, sizeof (Chunk)) > 0) {
    }
    E = errno;
    close (Fill);
    remove ("SPARE.TXT");
    Say ("the volume filled", R == 2 * (int) sizeof (Chunk) && E == ENOSPC);

    /* No buffer: PROBE.TXT written until it runs short */
    oodos_call (PROC_OUTBUF, 0);
    Was = oodos_a;
    memset (Chunk, 'x', sizeof (Chunk));
    Fd = open ("PROBE.TXT", O_WRONLY | O_CREAT | O_TRUNC);
    Stdout (Fd);
    Took = 0;
    errno = 0;
    while ((R = (int) write (1, Chunk, sizeof (Chunk))) == (int) sizeof (Chunk)) {
        Took += R;
    }
    if (R > 0) {
        Took += R;
    }
    E = errno;
    Stdout (-1);
    close (Fd);
    Say ("no buffer: the counts the file's length", Took > 8 && Holds ("PROBE.TXT", Took, 'x'));
    Say ("no buffer: errno ENOSPC", E == ENOSPC);
    remove ("PROBE.TXT");

    /* No buffer: EXACT.TXT, Took - 1 bytes, then a '\n' whose CR is the last
    ** byte the volume takes: the last write's 8 bytes "xxxxx\nyy" go as
    ** "xxxxx\r", and 5 are counted
    */
    Fd = open ("EXACT.TXT", O_WRONLY | O_CREAT | O_TRUNC);
    Stdout (Fd);
    Left = Took - 1 - 5;
    R = 0;
    while (Left > 0) {
        unsigned K = Left < (long) sizeof (Chunk)? (unsigned) Left : sizeof (Chunk);
        R = (int) write (1, Chunk, K);
        if (R != (int) K) {
            break;
        }
        Left -= K;
    }
    errno = 0;
    WR = Left == 0? (int) write (1, "xxxxx\nyy", 8) : -2;
    WE = errno;
    Stdout (-1);
    close (Fd);
    Say ("no buffer: the count stops before a newline cut after its CR", WR == 5);
    Say ("no buffer: its errno ENOSPC", WE == ENOSPC);
    Say ("no buffer: the file the bytes counted and the CR", Holds ("EXACT.TXT", Took, '\r'));
    remove ("EXACT.TXT");
    oodos_call (PROC_OUTBUF, Was);

    /* stdout to OUT.TXT, and printed to until printf fails */
    Fd = open ("OUT.TXT", O_WRONLY | O_CREAT | O_TRUNC);
    B.len = sizeof (B);
    B.flags = SIF_OUT;
    B.out = (unsigned) Fd - 2;
    oodos_callp (PROC_STDIO, &B);
    Neg = 0;
    for (Last = 0; Last < LINES; ++Last) {
        if (printf ("%04u abcdefghijklmnopqrstuvwxyz\n", Last) < 0) {
            Neg = 1;
            break;
        }
    }
    E = errno;
    Err = ferror (stdout) != 0;
    errno = 0;
    WR = (int) write (1, "more\n", 5);
    WE = errno;

    Say ("printf negative", Neg);
    Say ("ferror(stdout)", Err);
    Say ("printf's errno ENOSPC", E == ENOSPC);
    Say ("write(1) short or -1", WR < 5);
    Say ("write's errno ENOSPC", WE == ENOSPC);

    /* OUT.TXT: lines 0 to Last, CR LF, from its start, as far as it goes */
    Prefix = 0;
    F = fopen ("OUT.TXT", "rb");
    if (F != 0) {
        C = 0;
        Prefix = 1;
        for (I = 0; I <= Last && Prefix && C != EOF; ++I) {
            int N = Line (Got, I);
            for (J = 0; J < (unsigned) N; ++J) {
                if (Got[J] == '\n') {
                    C = getc (F);
                    if (C == EOF) {
                        break;
                    }
                    if (C != '\r') {
                        Prefix = 0;
                        break;
                    }
                }
                C = getc (F);
                if (C == EOF) {
                    break;
                }
                if (C != (unsigned char) Got[J]) {
                    Prefix = 0;
                    break;
                }
            }
        }
        if (Prefix && C != EOF && getc (F) != EOF) {
            Prefix = 0;                 /* more than was printed */
        }
        fclose (F);
    }
    Say ("OUT.TXT a leading part of what was printed", Prefix);
    return 0;
}
