/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc issue 181: a function of many branches, for test/oodos/cc.sh, which
** compiles it with CC65.816 on the OO-2. It is test/oodos/files.c's Calls()
** (oocc#174) and the helpers it calls, the smallest part of that file that
** CC65.816 at -O took past cc.sh's 40,000 million cycles: PromoteSlots's loop
** weights (src/cc65/codeopt.c, SPLoopWeights) looked up every branch's target
** by a search of the whole function, for every insn, so its cost grew with
** the cube of the function's size. Any one of Calls()'s seven groups of
** checks taken out, it compiled in 17,000 to 32,000 million; with the
** targets found once, the whole in about 3,600 million. It is compiled, not
** run: what it does is files.c's.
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

int main (void)
{
    Calls ();
    printf ("FILES: %s\n", Fails == 0 ? "all as expected" : "FAILED");
    return Fails != 0;
}
