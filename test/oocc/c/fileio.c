/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(e2): stdio on the host's files through run816's mailbox (libsrc/native816/sys, spec/run816-hostio.md):
** a file written, appended to, read back, positioned with fseek/ftell, fgetpos/fsetpos and SEEK_CUR (with bytes
** unwritten), updated in place ("r+"), renamed and
** removed; "a+" read and written (C6(a)); the errors run816 answers with (ENOENT, EBADF); a temporary file;
** stdin at its end (run.sh gives
** /dev/null); stderr written apart from stdout; and the host's time. run.sh runs it in a work folder. expect: 42 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

int close (int fd);

int main (void)
{
    FILE* f;
    char b[64];
    long size;
    int i;

    /* write, then append */
    if ((f = fopen ("io.txt", "w")) == 0) return 1;
    for (i = 0; i < 100; ++i) {
        fprintf (f, "%02d", i);                 /* 200 bytes, past one 256-byte buffer with the next */
    }
    if (fclose (f) != 0) return 2;
    if ((f = fopen ("io.txt", "a")) == 0) return 3;
    if (fputs ("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789ABCDEFGHIJ", f) == EOF) return 4;
    fclose (f);

    /* read back: the size, a position, the end */
    if ((f = fopen ("io.txt", "rb")) == 0) return 5;
    if (fseek (f, 0, SEEK_END) != 0 || (size = ftell (f)) != 256) return 6;
    if (fseek (f, 198, SEEK_SET) != 0 || fread (b, 1, 4, f) != 4 || memcmp (b, "9901", 4) != 0) return 7;
    if (ftell (f) != 202) return 8;
    if (fseek (f, -2, SEEK_END) != 0 || fgetc (f) != 'I' || fgetc (f) != 'J' || fgetc (f) != EOF) return 9;
    if (!feof (f)) return 10;
    fclose (f);

    /* update in place */
    if ((f = fopen ("io.txt", "r+b")) == 0) return 11;
    if (fseek (f, 2, SEEK_SET) != 0 || fputs ("xx", f) == EOF) return 12;
    if (fseek (f, 0, SEEK_SET) != 0 || fread (b, 1, 6, f) != 6 || memcmp (b, "00xx02", 6) != 0) return 13;
    fclose (f);

    /* fgetpos and fsetpos with bytes still unwritten, and SEEK_CUR */
    if ((f = fopen ("pos.txt", "w+")) == 0) return 26;
    {
        fpos_t p;
        if (fputs ("abc", f) == EOF || ftell (f) != 3) return 27;
        if (fgetpos (f, &p) != 0 || fputs ("def", f) == EOF) return 28;
        if (fsetpos (f, &p) != 0 || ftell (f) != 3 || fgetc (f) != 'd') return 29;
        if (fseek (f, -2, SEEK_CUR) != 0 || fgetc (f) != 'c') return 30;
    }
    fclose (f);
    remove ("pos.txt");

    /* rename and remove, and their errors */
    if (rename ("io.txt", "io2.txt") != 0) return 14;
    errno = 0;
    if (fopen ("io.txt", "r") != 0 || errno != ENOENT) return 15;
    if (remove ("io2.txt") != 0) return 16;
    errno = 0;
    if (remove ("io2.txt") == 0 || errno != ENOENT) return 17;
    errno = 0;
    if (close (12) != -1 || errno != EBADF) return 18;

    /* C6(a): "a+" read after a write and a rewind (PDCLib's _PDCLIB_prepread refused any stream with
    ** _PDCLIB_FAPPEND: EBADF), and written again at the end after the read; "a" alone still can't be read */
    if ((f = fopen ("ap.txt", "w")) == 0 || fputs ("one\n", f) == EOF || fclose (f) != 0) return 26;
    if ((f = fopen ("ap.txt", "a+")) == 0 || fputs ("two\n", f) == EOF) return 27;
    rewind (f);
    if (fgets (b, sizeof b, f) == 0 || strcmp (b, "one\n") != 0) return 28;
    if (fseek (f, 0, SEEK_CUR) != 0 || fputs ("three\n", f) == EOF || fclose (f) != 0) return 29;
    if ((f = fopen ("ap.txt", "r")) == 0 || fread (b, 1, sizeof b, f) != 14 || memcmp (b, "one\ntwo\nthree\n", 14) != 0)
        return 30;
    fclose (f);
    if ((f = fopen ("ap.txt", "a")) == 0 || getc (f) != EOF || !ferror (f)) return 31;
    fclose (f);
    remove ("ap.txt");

    /* a temporary file, gone when closed */
    if ((f = tmpfile ()) == 0) return 19;
    if (fputs ("temp", f) == EOF || fseek (f, 0, SEEK_SET) != 0 || fgets (b, sizeof b, f) == 0) return 20;
    if (strcmp (b, "temp") != 0) return 21;
    fclose (f);
    if (fopen ("tmp00001.ooc", "r") != 0) return 22;

    /* stdin at its end; stderr apart; the time */
    if (getchar () != EOF || !feof (stdin)) return 23;
    if (fprintf (stderr, "fileio: to stderr\n") != 18) return 24;
    if (time (0) < 1700000000UL) return 25;
    return 42;
}
