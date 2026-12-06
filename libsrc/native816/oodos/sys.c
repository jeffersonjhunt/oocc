/*
** oocc C6(a): the native library's system layer under OODOS 2.x, for programs
** built with cl65 -t oodos (plans/c6-oodos-programs.md, part 3). Every call
** is one of OODOS's (oscall.s; the OODOS 2.x Programmer's Guide, chapter 3),
** as oodos's hw/future/oocc-programs.md plans them. See ../sys/oocc_sys.h,
** whose calls these are.
**
** fds 0, 1 and 2 are the console; a file's fd is its OODOS handle (1-32)
** plus 2. Output to the console turns '\n' into CR LF. Input from it is a
** line at a time: echoed, with Backspace (or Delete) taking back a
** character, Return ending the line as '\n', and Ctrl-D at a line's start
** the end of the file (oocc's choice: OODOS's console has no end).
*/

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <oodos.h>
#include "pdclib/_PDCLIB_internal.h"
#include "oocc_sys.h"



/* OODOS's error as errno's (oodos's hw/future/oocc-programs.md): a name not
** there, ENOENT; and so on; what C has no word for, EIO
*/
static int Fail (unsigned E)
{
    switch (E) {
        case E_NOTFOUND:    errno = ENOENT;     break;
        case E_EXISTS:      errno = EEXIST;     break;
        case E_NOTDIR:      errno = ENOTDIR;    break;
        case E_ISDIR:       errno = EISDIR;     break;
        case E_NOTEMPTY:    errno = ENOTEMPTY;  break;
        case E_NOSPACE:     errno = ENOSPC;     break;
        case E_WPROT:       errno = EROFS;      break;
        case E_NOMEM:       errno = ENOMEM;     break;
        case E_BADNAME:     /* fall through */
        case E_BADARG:      errno = EINVAL;     break;
        case E_BUSY:        errno = EBUSY;      break;
        case E_FULL:        errno = EMFILE;     break;
        default:            errno = EIO;        break;
    }
    return -1;
}



/* The console's output: '\n' as CR LF, in runs through CON_WRITE, which ends a
** string at a 0, so a 0 byte goes by CON_OUT
*/
static int ConWrite (const char* Buf, unsigned N)
{
    char        Run[66];
    unsigned    K = 0;
    unsigned    I;

    for (I = 0; I < N; ++I) {
        char C = Buf[I];
        if (K >= 64 || C == 0) {
            Run[K] = 0;
            oodos_callp (CON_WRITE, Run);
            K = 0;
        }
        if (C == 0) {
            oodos_call (CON_OUT, 0);
        } else {
            if (C == '\n') {
                Run[K++] = '\r';
            }
            Run[K++] = C;
        }
    }
    if (K != 0) {
        Run[K] = 0;
        oodos_callp (CON_WRITE, Run);
    }
    return (int) N;
}



/* The console's input: a line, cooked, then read out of Line */
#define LINEMAX 254
static char     Line[LINEMAX + 2];
static unsigned LineLen;
static unsigned LinePos;
static unsigned char EofNext;   /* ^Z ended a line part-typed: its bytes, then the end of the file */

static void Echo (char C)
{
    oodos_call (CON_OUT, (unsigned char) C);
}

static int ConRead (char* Buf, unsigned N)
{
    unsigned K;

    if (N == 0) {
        return 0;
    }
    if (LinePos >= LineLen) {
        LineLen = LinePos = 0;
        if (EofNext) {
            EofNext = 0;
            return 0;
        }
        for (;;) {
            unsigned C;
            oodos_call (CON_IN, 0);
            C = oodos_a & 0xFF;
            if (C == '\r' || C == '\n') {
                Echo ('\r');
                Echo ('\n');
                Line[LineLen++] = '\n';
                break;
            }
            if (C == 8 || C == 127) {
                if (LineLen != 0) {
                    --LineLen;
                    Echo (8);
                    Echo (' ');
                    Echo (8);
                }
            } else if (C == 4) {
                if (LineLen == 0) {
                    return 0;               /* Ctrl-D: the end of the file */
                }
            } else if (C == 0x1A) {
                /* ^Z, anywhere: the end of the file (the owner, 2026-12-06).
                ** OODOS 2.3 gives a program whose input is redirected from a
                ** file $1A on every CON_IN past its end. A line part-typed is
                ** read first, as Ctrl-D's Unix rule has it.
                */
                if (LineLen == 0) {
                    return 0;
                }
                EofNext = 1;
                break;
            } else if (LineLen < LINEMAX) {
                Line[LineLen++] = (char) C;
                Echo ((char) C);
            }
        }
    }
    K = LineLen - LinePos;
    if (K > N) {
        K = N;
    }
    memcpy (Buf, Line + LinePos, K);
    LinePos += K;
    return (int) K;
}



/* FS_READ and FS_WRITE on a file's fd */
static int ReadWrite (unsigned Fn, int Fd, char* Buf, unsigned N)
{
    struct oodos_fs_rw B;
    unsigned E;

    B.len = sizeof (B);
    B.handle = (unsigned) Fd - 2;
    B.buf = Buf;
    B.count = N;
    B.done = 0;
    E = oodos_callp (Fn, &B);
    if (E != 0) {
        return Fail (E);
    }
    return (int) B.done;
}



int _oocc_write (int fd, const char* buf, unsigned n)
{
    if (fd == 1 || fd == 2) {
        return ConWrite (buf, n);
    }
    if (fd < 3) {
        errno = EBADF;
        return -1;
    }
    return ReadWrite (FS_WRITE, fd, (char*) buf, n);
}



int _oocc_read (int fd, char* buf, unsigned n)
{
    if (fd == 0) {
        return ConRead (buf, n);
    }
    if (fd < 3) {
        errno = EBADF;
        return -1;
    }
    return ReadWrite (FS_READ, fd, buf, n);
}



/* fopen's x (EXCL), a flag of oodos.lib's own (filemode.c): PDCLib's
** status bits 0-13 are taken
*/
#define OODOS_FEXCL     (1u << 14)

int _oocc_open (const char* name, unsigned mode)
{
    struct oodos_fs_open B;
    unsigned E;
    unsigned M;

    /* C's modes as OODOS's (oodos's hw/future/oocc-programs.md): r, read;
    ** w, write, made, emptied; a, write, made, each write at the end; +,
    ** both read and write; x, refused if it is there
    */
    if (mode & _PDCLIB_FAPPEND) {
        M = FSO_WRITE | FSO_CREATE | FSO_APPEND;
    } else if (mode & _PDCLIB_FWRITE) {
        M = FSO_WRITE | FSO_CREATE | FSO_TRUNC;
    } else {
        M = FSO_READ;
    }
    if (mode & _PDCLIB_FRW) {
        M |= FSO_READ | FSO_WRITE;
    }
    if (mode & OODOS_FEXCL) {
        M |= FSO_EXCL;
    }
    B.len = sizeof (B);
    B.mode = M;
    B.path = name;
    E = oodos_callp (FS_OPEN, &B);
    if (E != 0) {
        return Fail (E);
    }
    return (int) oodos_a + 2;
}



int _oocc_close (int fd)
{
    unsigned E;
    if (fd < 3) {
        if (fd < 0) {
            errno = EBADF;
            return -1;
        }
        return 0;
    }
    E = oodos_call (FS_CLOSE, (unsigned) fd - 2);
    return E != 0? Fail (E) : 0;
}



long _oocc_seek (int fd, long offset, int whence)
{
    struct oodos_fs_seek B;
    unsigned E;

    if (fd < 3) {
        errno = fd < 0? EBADF : ESPIPE;
        return -1;
    }
    if (whence < 0 || whence > 2) {
        errno = EINVAL;
        return -1;
    }
    B.len = sizeof (B);
    B.handle = (unsigned) fd - 2;
    B.offset = offset;
    B.whence = (unsigned) whence;      /* SEEK_SET, SEEK_CUR and SEEK_END are 0, 1 and 2, as OODOS's */
    E = oodos_callp (FS_SEEK, &B);
    if (E != 0) {
        return Fail (E);
    }
    return (long) (((unsigned long) oodos_x << 16) | oodos_a);
}



int _oocc_remove (const char* name)
{
    unsigned E = oodos_callp (FS_DELETE, name);
    return E != 0? Fail (E) : 0;
}



/* The volume a path is on, into Vol (at most Cap bytes, its 0 included): the
** name before its ':', or, with none, the current volume's, from PROC_CWD;
** 0 if there is none
*/
static int VolumeOf (const char* Path, char* Vol, unsigned Cap)
{
    const char* C = strchr (Path, ':');
    unsigned    N;

    if (C == 0) {
        struct oodos_proc_cwd B;
        static char Cwd[80];
        B.len = sizeof (B);
        B.cap = sizeof (Cwd);
        B.buf = Cwd;
        if (oodos_callp (PROC_CWD, &B) != 0 || (C = strchr (Cwd, ':')) == 0) {
            return 0;
        }
        Path = Cwd;
    }
    N = (unsigned) (C - Path);
    if (N >= Cap) {
        return 0;
    }
    memcpy (Vol, Path, N);
    Vol[N] = 0;
    return 1;
}

static int SameName (const char* A, const char* B)
/* Volume names, as OODOS compares them: case aside */
{
    for (;; ++A, ++B) {
        char X = *A, Y = *B;
        if (X >= 'a' && X <= 'z') X -= 'a' - 'A';
        if (Y >= 'a' && Y <= 'z') Y -= 'a' - 'A';
        if (X != Y) {
            return 0;
        }
        if (X == 0) {
            return 1;
        }
    }
}

int _oocc_rename (const char* oldname, const char* newname)
{
    struct oodos_fs_rename B;
    unsigned E;

    B.len = sizeof (B);
    B.reserved = 0;
    B.from = oldname;
    B.to = newname;
    E = oodos_callp (FS_RENAME, &B);
    if (E == 0) {
        return 0;
    }
    if (E == E_BADARG) {
        /* E_BADARG is two volumes, a root, or a folder into itself: the
        ** first is C's EXDEV (oodos's hw/future/oocc-programs.md)
        */
        char V1[32], V2[32];
        if (VolumeOf (oldname, V1, sizeof (V1)) && VolumeOf (newname, V2, sizeof (V2)) && !SameName (V1, V2)) {
            errno = EXDEV;
            return -1;
        }
    }
    return Fail (E);
}



/* The days before each month, in a year not a leap year */
static const unsigned Before[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };

long _oocc_time (void)
/* OS_TIME_GET's date and time, the clock's local time, as seconds since 1970
** (as if it were UTC: OODOS keeps no time zone). The clock's years are
** 2000-2199, every fourth a leap year, as the clock counts them.
*/
{
    struct oodos_time T;
    unsigned long Days;
    unsigned Y;
    unsigned E;

    T.len = sizeof (T);
    E = oodos_callp (OS_TIME_GET, &T);
    if (E != 0) {
        return Fail (E);
    }
    Y = T.year - 1970;
    Days = 365UL * Y + (Y + 1) / 4 + Before[T.month - 1] + (T.day - 1);
    if (T.month > 2 && (T.year & 3) == 0) {
        ++Days;
    }
    return (long) (((Days * 24 + T.hour) * 60 + T.minute) * 60 + T.second);
}



/* argv: _oocc_argv the pointers, Words the strings, from the command line
** OODOS gave the program (crt0.s keeps it in _oocc_cmdline): at most 255
** characters, so at most 128 words, and their strings at most 255 bytes and
** their 0s
*/
extern char* _oocc_cmdline;
char*        _oocc_argv[130];
static char  Words[256 + 130];

/* The milliseconds at the program's start, for clock() (clock.c) */
unsigned long _oodos_ms0;

int _oocc_args (void)
/* Split the command line into argv; argc. argv[0] is "": OODOS doesn't pass
** the program's name. Words are separated by spaces; a double quote starts
** or ends a quoted part, in which a space is kept; the quotes are removed;
** nothing escapes (oodos's hw/future/oocc-programs.md, its owner's answers 1
** and 2). "" is an empty word.
*/
{
    const char* S = _oocc_cmdline;
    char*       W = Words;
    int         Argc = 1;

    oodos_call (TM_MS, 0);
    _oodos_ms0 = ((unsigned long) oodos_x << 16) | oodos_a;

    *W = 0;
    _oocc_argv[0] = W++;
    for (;;) {
        int Quoted = 0;
        while (*S == ' ') {
            ++S;
        }
        if (*S == 0) {
            break;
        }
        _oocc_argv[Argc++] = W;
        while (*S != 0 && (Quoted || *S != ' ')) {
            if (*S == '"') {
                Quoted = !Quoted;
            } else {
                *W++ = *S;
            }
            ++S;
        }
        *W++ = 0;
    }
    _oocc_argv[Argc] = 0;
    return Argc;
}
