/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: getc, fgetc, fread, fgets and ungetc mixed on one stream, across its
** buffer's refills (oocc#21). A file of 7,000 bytes, lines of different
** lengths and every byte value, is written, then read back by turns: a run of
** getc, a run of fgetc, an fread of an odd size, an fgets, and now and then a
** byte pushed back by ungetc and read again. Every byte must be the file's, in
** order, ftell must say where each turn ended, and feof and ferror must be
** clear until the end. At the end: EOF from each, with the end-of-file
** indicator set and no error; a byte pushed back is read and clears it; and
** clearerr. A stream opened only to write gives EOF and its error indicator
** from getc. Built by the host's gcc it prints the same lines
** (test/oodos/run.sh compares them).
*/

#include <stdio.h>
#include <string.h>

#define SIZE    7000

static unsigned char Want[SIZE];
static unsigned char Got[600];
static unsigned Fails;

static void Check (int Ok, const char* What)
{
    printf ("%s: %s\n", What, Ok ? "ok" : "FAILED");
    if (!Ok) {
        ++Fails;
    }
}

static void Make (void)
/* Lines of 1 to 90 bytes, each ended by a newline; one line in eight holds
** every byte value in turn, 0 and the newline among them
*/
{
    unsigned I = 0;
    unsigned Line = 0;
    unsigned N;
    unsigned char B = 0;

    while (I < SIZE) {
        N = 1 + (Line * 37u) % 90u;
        while (N-- > 0 && I < SIZE - 1) {
            Want[I] = (Line % 8 == 3) ? B++ : (unsigned char) ('a' + (I + Line) % 26);
            ++I;
        }
        Want[I++] = '\n';
        ++Line;
    }
}

int main (void)
{
    FILE* F;
    unsigned long At = 0;       /* The next byte the stream should give */
    unsigned Turn = 0;
    unsigned BadAt = 0;
    int Bad = 0;
    int C;
    unsigned N;
    unsigned K;
    size_t R;
    char* S;

    Make ();
    F = fopen ("GETCMIX.TMP", "wb");
    Check (F != 0 && fwrite (Want, 1, SIZE, F) == SIZE && fclose (F) == 0, "7000 bytes written");

    F = fopen ("GETCMIX.TMP", "rb");
    Check (F != 0, "opened to read");
    while (!Bad && At < SIZE) {
        N = 1 + (Turn * 13u) % 250u;            /* This turn's bytes, at most */
        if (N > SIZE - At) {
            N = (unsigned) (SIZE - At);
        }
        switch (Turn % 5 == 4 && SIZE - At < 2 ? 0 : Turn % 5) {
            case 0:                             /* getc */
                for (K = 0; K < N; ++K) {
                    if ((C = getc (F)) != Want[At]) {
                        Bad = 1;
                        break;
                    }
                    ++At;
                }
                break;
            case 1:                             /* fgetc */
                for (K = 0; K < N; ++K) {
                    if ((C = fgetc (F)) != Want[At]) {
                        Bad = 1;
                        break;
                    }
                    ++At;
                }
                break;
            case 2:                             /* fread */
                R = fread (Got, 1, N, F);
                if (R != N || memcmp (Got, Want + At, N) != 0) {
                    Bad = 1;
                }
                At += N;
                break;
            case 3:                             /* fgets, to the line's end or N bytes */
                S = fgets ((char*) Got, (int) N + 1, F);
                for (K = 0; K < N; ++K) {
                    if (S == 0 || Got[K] != Want[At + K]) {
                        Bad = 1;
                        break;
                    }
                    if (Want[At + K] == '\n') {
                        ++K;
                        break;
                    }
                }
                At += K;
                break;
            case 4:                             /* a byte read, pushed back and read again by each */
                C = getc (F);
                if (C != Want[At] || ungetc (C, F) != C || ftell (F) != (long) At || fgetc (F) != C ||
                    ungetc ('#', F) != '#' || fread (Got, 1, 2, F) != 2 || Got[0] != '#' || Got[1] != Want[At + 1]) {
                    Bad = 1;
                }
                At += 2;
                break;
        }
        if (!Bad && (ftell (F) != (long) At || feof (F) || ferror (F))) {
            Bad = 1;
        }
        BadAt = Turn++;
    }
    Check (!Bad, "every byte, by getc, fgetc, fread, fgets and ungetc in turn, with ftell");
    if (Bad) {
        printf ("  at turn %u, byte %lu\n", BadAt, At);
    }

    Check (At == SIZE && getc (F) == EOF && feof (F) && !ferror (F), "at the end: getc EOF, feof, no error");
    Check (fgetc (F) == EOF && getc (F) == EOF && feof (F) && !ferror (F), "again: EOF, still no error");
    Check (fread (Got, 1, 5, F) == 0 && fgets ((char*) Got, 5, F) == 0 && feof (F) && !ferror (F),
           "fread and fgets at the end: nothing, no error");
    Check (ungetc ('z', F) == 'z' && !feof (F) && getc (F) == 'z' && getc (F) == EOF && feof (F),
           "ungetc at the end: read back, then EOF");
    clearerr (F);
    Check (!feof (F) && !ferror (F) && getc (F) == EOF && feof (F) && !ferror (F), "clearerr, then EOF again");
    Check (fseek (F, 100, SEEK_SET) == 0 && !feof (F) && getc (F) == Want[100], "fseek back: the byte there");
    fclose (F);

    F = fopen ("GETCMIX.TMP", "wb");
    Check (F != 0 && getc (F) == EOF && ferror (F) && !feof (F), "getc of a stream opened to write: EOF, an error");
    fclose (F);
    remove ("GETCMIX.TMP");

    printf ("GETCMIX: %s\n", Fails == 0 ? "all as expected" : "FAILED");
    return Fails != 0;
}
