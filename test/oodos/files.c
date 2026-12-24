/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc issue 174: oodos.lib's POSIX file calls, open, read, write, lseek,
** close, unlink, remove, mkdir and rmdir, on one set of descriptors with
** stdio (fileno). Run from test/oodos/run.sh's volume, T:, in its root:
** DIR/IN.TXT ("in" and a newline) is there. Each check prints a line, the
** same built by the host's gcc and run in the host's folder of the same
** files, so run.sh compares them; what only OODOS can say (the console's
** descriptors, which the host's runner gives as a file and a pipe, and
** open's access bits, of which the host's O_RDONLY is 0) is checked under
** OODOS and printed as a fixed line on the host. errno is printed by its
** name. Every file and folder made is gone at the end.
**
** - Each call: what it gives, and its errors with their errno: O_CREAT|O_EXCL
**   on a file that is there, O_APPEND, O_TRUNC, lseek past the end and a read
**   there giving 0, a write to a descriptor open only for reading, and the
**   rest below.
** - Mixing: fileno of stdin, stdout and stderr; printf's line, then
**   write(1, ...), in order; fopen, then fileno and read on it.
** - One Off Doom's and Wolfenstein's patterns: a file read in pieces by lseek,
**   as a WAD's lumps are; a save written by open, write and close, and read
**   back; a save that failed removed.
** - oocc issue 178: read and write give an ssize_t, a count past 32,767 as
**   itself: 65,535 bytes written and read whole, and a short count at the end.
*/

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#ifndef __OODOS__
#include <sys/stat.h>
#define MKDIR(N)    mkdir (N, 0777)
#else
#define MKDIR(N)    mkdir (N)
#endif

static unsigned Fails;
static unsigned char Buf[1024];
static unsigned char Got[1024];

static const char* Name (int E)
{
    switch (E) {
        case 0:         return "0";
        case ENOENT:    return "ENOENT";
        case EBADF:     return "EBADF";
        case EEXIST:    return "EEXIST";
        case EISDIR:    return "EISDIR";
        case ENOTDIR:   return "ENOTDIR";
        case ENOTEMPTY: return "ENOTEMPTY";
        case EINVAL:    return "EINVAL";
        case ESPIPE:    return "ESPIPE";
        default:        return "another";
    }
}

static void Check (int Ok, const char* What)
{
    printf ("%s: %s\n", What, Ok ? "ok" : "FAILED");
    if (!Ok) {
        ++Fails;
    }
}

static void Err (long R, const char* What)
/* R the failure's result, errno its error: say which */
{
    printf ("%s: %s, %s\n", What, R == -1 ? "-1" : "not -1", Name (errno));
    if (R != -1) {
        ++Fails;
    }
}

/* Byte I of the files written here */
static unsigned char Pat (unsigned long I)
{
    return (unsigned char) ((I * 7) ^ (I >> 8));
}

static int Same (const unsigned char* P, unsigned long At, unsigned N)
{
    unsigned I;

    for (I = 0; I < N; ++I) {
        if (P[I] != Pat (At + I)) {
            return 0;
        }
    }
    return 1;
}

/* Write N bytes of the pattern from At to Fd, in pieces of Piece: all of them */
static int WritePat (int Fd, unsigned long At, unsigned long N, unsigned Piece)
{
    while (N != 0) {
        unsigned K = N < Piece ? (unsigned) N : Piece;
        unsigned I;
        for (I = 0; I < K; ++I) {
            Buf[I] = Pat (At + I);
        }
        if (write (Fd, Buf, K) != (int) K) {
            return 0;
        }
        At += K;
        N -= K;
    }
    return 1;
}

static void Mixing (void)
{
    FILE* F;
    int Fd;
    int N;

    Check (fileno (stdin) == 0 && fileno (stdout) == 1 && fileno (stderr) == 2,
           "fileno: stdin 0, stdout 1, stderr 2");
    printf ("printf's line, first\n");
#ifndef __OODOS__
    fflush (stdout);        /* the host's stdout, a file, isn't line-buffered; OODOS's console is */
#endif
    N = write (1, "write (1, ...)'s line, second\n", 30);
    Check (N == 30, "write (1, ...): 30 bytes");
    Check (write (2, "", 0) == 0, "write (2, \"\", 0): 0");
    F = fopen ("DIR/IN.TXT", "r");
    Fd = F != 0 ? fileno (F) : -1;
    Check (Fd > 2, "fopen DIR/IN.TXT: fileno past the console's");
    N = read (Fd, Got, sizeof (Got));
    Check (N == 3 && memcmp (Got, "in\n", 3) == 0, "read on fileno: \"in\" and a newline");
    Check (read (Fd, Got, sizeof (Got)) == 0, "read on fileno at the end: 0");
    Check (F != 0 && fclose (F) == 0, "fclose");
}

static void Calls (void)
{
    int Fd;

    /* open, write, close; open, read, close */
    Fd = open ("CALLS.DAT", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    Check (Fd > 2, "open CALLS.DAT O_WRONLY|O_CREAT|O_TRUNC");
    Check (WritePat (Fd, 0, 300, 300), "write 300 bytes");
    errno = 0;
    Err (read (Fd, Got, 10), "read on O_WRONLY");
    Check (close (Fd) == 0, "close");
    errno = 0;
    Err (close (Fd), "close again");
    errno = 0;
    Err (write (Fd, "x", 1), "write on a closed descriptor");
    errno = 0;
    Err (read (Fd, Got, 1), "read on a closed descriptor");
    errno = 0;
    Err (lseek (Fd, 0, SEEK_SET), "lseek on a closed descriptor");
    errno = 0;
    Err (close (-1), "close -1");
    Fd = open ("CALLS.DAT", O_RDONLY);
    Check (Fd > 2, "open CALLS.DAT O_RDONLY");
    Check (read (Fd, Got, 1024) == 300 && Same (Got, 0, 300), "read: the 300 bytes");
    Check (read (Fd, Got, 1024) == 0, "read at the end: 0");
    errno = 0;
    Err (write (Fd, "x", 1), "write on O_RDONLY");

    /* lseek */
    Check (lseek (Fd, 10, SEEK_SET) == 10, "lseek 10 SEEK_SET: 10");
    Check (lseek (Fd, 5, SEEK_CUR) == 15 && read (Fd, Got, 5) == 5 && Same (Got, 15, 5),
           "lseek 5 SEEK_CUR: 15, and its bytes");
    Check (lseek (Fd, -3, SEEK_END) == 297 && read (Fd, Got, 10) == 3 && Same (Got, 297, 3),
           "lseek -3 SEEK_END: 297, and the last 3 bytes");
    Check (lseek (Fd, 0, SEEK_CUR) == 300, "lseek 0 SEEK_CUR: 300, the position");
    Check (lseek (Fd, 50, SEEK_END) == 350, "lseek 50 SEEK_END: 350, past the end");
    Check (read (Fd, Got, 10) == 0, "read past the end: 0");
    errno = 0;
    Err (lseek (Fd, -1, SEEK_SET), "lseek -1 SEEK_SET");
    errno = 0;
    Err (lseek (Fd, 0, 7), "lseek whence 7");
    Check (close (Fd) == 0, "close");

    /* O_CREAT|O_EXCL; O_RDWR; O_APPEND; O_TRUNC */
    errno = 0;
    Err (open ("CALLS.DAT", O_WRONLY | O_CREAT | O_EXCL, 0644), "open CALLS.DAT O_CREAT|O_EXCL, there");
    Fd = open ("EXCL.DAT", O_RDWR | O_CREAT | O_EXCL, 0644);
    Check (Fd > 2, "open EXCL.DAT O_RDWR|O_CREAT|O_EXCL, not there");
    Check (write (Fd, "abc", 3) == 3 && lseek (Fd, 1, SEEK_SET) == 1 && read (Fd, Got, 5) == 2 &&
           memcmp (Got, "bc", 2) == 0, "O_RDWR: write, lseek and read back");
    Check (close (Fd) == 0, "close");
    Fd = open ("CALLS.DAT", O_WRONLY | O_APPEND);
    Check (Fd > 2, "open CALLS.DAT O_WRONLY|O_APPEND");
    Check (lseek (Fd, 0, SEEK_SET) == 0 && write (Fd, "END", 3) == 3, "lseek 0, write END");
    Check (lseek (Fd, 0, SEEK_END) == 303, "O_APPEND: END at the end, 303 bytes");
    Check (close (Fd) == 0, "close");
    Fd = open ("CALLS.DAT", O_RDONLY);
    Check (read (Fd, Got, 1024) == 303 && Same (Got, 0, 300) && memcmp (Got + 300, "END", 3) == 0,
           "read: the 300 bytes and END");
    close (Fd);
    Fd = open ("CALLS.DAT", O_WRONLY | O_TRUNC);
    Check (Fd > 2 && lseek (Fd, 0, SEEK_END) == 0, "open CALLS.DAT O_WRONLY|O_TRUNC: 0 bytes");
    close (Fd);

    /* open's errors */
    errno = 0;
    Err (open ("NOPE.DAT", O_RDONLY), "open NOPE.DAT O_RDONLY");
    errno = 0;
    Err (open ("NOPE/X.DAT", O_WRONLY | O_CREAT, 0644), "open NOPE/X.DAT O_CREAT");
    errno = 0;
    Err (open ("DIR", O_WRONLY), "open DIR O_WRONLY");
    errno = 0;
    Err (open ("DIR/IN.TXT/X", O_RDONLY), "open DIR/IN.TXT/X");
#ifdef __OODOS__
    errno = 0;
    Err (open ("DIR/IN.TXT", 0), "open with no access");
#else
    printf ("open with no access: -1, EINVAL\n");
#endif
    Fd = open ("DIR", O_RDONLY);
    Check (Fd > 2, "open DIR O_RDONLY");
    errno = 0;
    Err (read (Fd, Got, 10), "read a folder's descriptor");
    close (Fd);

    /* The console's descriptors */
#ifdef __OODOS__
    errno = 0;
    Err (lseek (0, 0, SEEK_SET), "lseek 0");
    errno = 0;
    Err (lseek (1, 0, SEEK_CUR), "lseek 1");
    errno = 0;
    Err (read (1, Got, 1), "read 1");
    errno = 0;
    Err (write (0, "x", 1), "write 0");
#else
    printf ("lseek 0: -1, ESPIPE\n");
    printf ("lseek 1: -1, ESPIPE\n");
    printf ("read 1: -1, EBADF\n");
    printf ("write 0: -1, EBADF\n");
#endif
    errno = 0;
    Err (read (30, Got, 1), "read 30, not open");
    errno = 0;
    Err (write (30, "x", 1), "write 30, not open");
    errno = 0;
    Err (close (30), "close 30, not open");
    errno = 0;
    Err (read (-1, Got, 1), "read -1");

    /* unlink, remove */
    Check (unlink ("EXCL.DAT") == 0, "unlink EXCL.DAT");
    errno = 0;
    Err (unlink ("EXCL.DAT"), "unlink EXCL.DAT again");
    errno = 0;
    Err (open ("EXCL.DAT", O_RDONLY), "open EXCL.DAT, unlinked");
    Check (remove ("CALLS.DAT") == 0, "remove CALLS.DAT");
    errno = 0;
    Err (remove ("CALLS.DAT"), "remove CALLS.DAT again");

    /* mkdir, rmdir */
    Check (MKDIR ("NEWDIR") == 0, "mkdir NEWDIR");
    errno = 0;
    Err (MKDIR ("NEWDIR"), "mkdir NEWDIR again");
    errno = 0;
    Err (MKDIR ("NOPE/SUB"), "mkdir NOPE/SUB");
    Fd = open ("NEWDIR/F.DAT", O_WRONLY | O_CREAT, 0644);
    Check (Fd > 2 && write (Fd, "f", 1) == 1 && close (Fd) == 0, "a file in NEWDIR");
    errno = 0;
    Err (rmdir ("NEWDIR"), "rmdir NEWDIR, not empty");
    errno = 0;
    Err (rmdir ("NEWDIR/F.DAT"), "rmdir NEWDIR/F.DAT, a file");
    Check (unlink ("NEWDIR/F.DAT") == 0, "unlink NEWDIR/F.DAT");
    Check (rmdir ("NEWDIR") == 0, "rmdir NEWDIR");
    errno = 0;
    Err (rmdir ("NEWDIR"), "rmdir NEWDIR again");
}

/* One Off Doom's WAD: a file of 3,000 bytes, its lumps read by lseek and read
** in the order a level asks for them, not the file's
*/
static void Pieces (void)
{
    static const unsigned At[] = { 1000, 12, 2500, 0, 2990, 1700 };
    static const unsigned Len[] = { 500, 700, 500, 12, 10, 1024 };
    int Fd;
    unsigned I;
    int Ok = 1;

    Fd = open ("WAD.DAT", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    Check (Fd > 2 && WritePat (Fd, 0, 3000, 700) && close (Fd) == 0, "WAD.DAT written, 3,000 bytes");
    Fd = open ("WAD.DAT", O_RDONLY);
    for (I = 0; I < sizeof (At) / sizeof (At[0]); ++I) {
        unsigned N = Len[I];
        int R;
        if (At[I] + N > 3000) {
            N = 3000 - At[I];
        }
        if (lseek (Fd, At[I], SEEK_SET) != (long) At[I]) {
            Ok = 0;
        }
        R = read (Fd, Got, Len[I]);
        if (R != (int) N || !Same (Got, At[I], N)) {
            Ok = 0;
        }
    }
    Check (Ok, "WAD.DAT's lumps read by lseek and read, in another order");
    Check (lseek (Fd, 0, SEEK_END) == 3000, "WAD.DAT: lseek SEEK_END 3,000");
    Check (close (Fd) == 0, "close");
    Check (remove ("WAD.DAT") == 0, "remove WAD.DAT");
}

/* A save, as Doom and Wolfenstein write theirs: a header, then the state in
** pieces, closed, read back; a save that failed partway removed
*/
static void Saves (void)
{
    int Fd;
    int Ok;
    unsigned long At;
    int R;

    Fd = open ("SAVE0.SAV", O_WRONLY | O_CREAT | O_TRUNC, 0666);
    Check (Fd > 2, "open SAVE0.SAV to write");
    Check (write (Fd, "SAVEGAME", 8) == 8 && WritePat (Fd, 8, 2600, 256) && close (Fd) == 0,
           "the save written: a header and 2,600 bytes in pieces of 256");
    Fd = open ("SAVE0.SAV", O_RDONLY);
    Check (Fd > 2 && read (Fd, Got, 8) == 8 && memcmp (Got, "SAVEGAME", 8) == 0, "read back: the header");
    Ok = 1;
    At = 8;
    while ((R = read (Fd, Got, 1000)) > 0) {
        if (!Same (Got, At, (unsigned) R)) {
            Ok = 0;
        }
        At += (unsigned) R;
    }
    Check (Ok && R == 0 && At == 2608, "read back: the 2,600 bytes, then 0");
    Check (close (Fd) == 0, "close");

    /* A save that failed: written in part, closed, removed */
    Fd = open ("SAVE1.SAV", O_WRONLY | O_CREAT | O_TRUNC, 0666);
    Check (Fd > 2 && write (Fd, "SAVEGAME", 8) == 8 && close (Fd) == 0, "SAVE1.SAV written in part");
    Check (remove ("SAVE1.SAV") == 0, "the failed save removed");
    errno = 0;
    Err (open ("SAVE1.SAV", O_RDONLY), "open SAVE1.SAV, removed");
    Check (remove ("SAVE0.SAV") == 0, "remove SAVE0.SAV");
}

/* oocc#178: read and write give an ssize_t, 32 bits: a count past 32,767 is
** itself, not negative as an int was. 65,535 bytes, the most one call
** moves, written and read back whole; 40,000 read from the start; the last
** 100 read by a call asking for all 65,535 (the short count at the end),
** then 0.
*/
#define BIG 65535U

#ifdef __OODOS__
#include <oodos.h>
/* A bank of OODOS's for the buffer: malloc gives at most 65,529 bytes, and the
** data bank hasn't 64 KB free. Freed when the program ends.
*/
static unsigned char* BigBuffer (void)
{
    struct oodos_mem_alloc B;

    B.len = sizeof (B);
    B.flags = 0;
    B.pages = 256;
    B.bank = 0;
    if (oodos_callp (MEM_ALLOC, &B) != 0) {
        return 0;
    }
    return (unsigned char*) (((unsigned long) oodos_x << 16) | oodos_a);
}
#else
static unsigned char BigStatic[BIG];
static unsigned char* BigBuffer (void)
{
    return BigStatic;
}
#endif

static void Large (void)
{
    int Fd;
    ssize_t N;
    unsigned long I;
    int Ok = 1;
    unsigned char* Big = BigBuffer ();

    if (Big == 0) {
        Check (0, "a 64 KB buffer");
        return;
    }
    for (I = 0; I < BIG; ++I) {
        Big[I] = Pat (I);
    }
    Fd = open ("BIG.DAT", O_RDWR | O_CREAT | O_TRUNC, 0644);
    N = write (Fd, Big, BIG);
    Check (Fd > 2 && N == 65535L && N > 32767, "write 65,535 bytes: 65,535, an ssize_t");
    memset (Big, 0, BIG);
    N = (lseek (Fd, 0, SEEK_SET) == 0)? read (Fd, Big, BIG) : -1;
    for (I = 0; I < BIG; ++I) {
        if (Big[I] != Pat (I)) {
            Ok = 0;
        }
    }
    Check (N == 65535L && Ok, "read 65,535 bytes: 65,535, and the bytes");
    N = (lseek (Fd, 0, SEEK_SET) == 0)? read (Fd, Big, 40000U) : -1;
    Check (N == 40000L && N > 0, "read 40,000 bytes: 40,000, not negative");
    N = (lseek (Fd, -100, SEEK_END) == 65435L)? read (Fd, Big, BIG) : -1;
    Check (N == 100 && Same (Big, 65435UL, 100), "read 65,535 at 100 from the end: 100, the short count");
    Check (read (Fd, Big, BIG) == 0, "read at the end: 0");
    errno = 0;
    N = write (30, Big, BIG);
    Check (N == -1L && errno == EBADF, "write 65,535 to 30, not open: -1 in all 32 bits, EBADF");
    Check (close (Fd) == 0 && unlink ("BIG.DAT") == 0, "BIG.DAT closed and removed");
}

int main (void)
{
    Mixing ();
    Calls ();
    Pieces ();
    Saves ();
    Large ();
    printf ("FILES: %s\n", Fails == 0 ? "all as expected" : "FAILED");
    return Fails != 0;
}
