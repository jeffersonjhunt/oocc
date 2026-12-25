/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc issue 177: fread and fwrite of a request at least as large as the
** stream's buffer (2 KB) go straight between the caller's memory and the
** file, by FS_READ and FS_WRITE (OODOS moves the bytes by DMA); smaller ones
** keep the buffer. Run from test/oodos/run.sh's volume, T:, in its root. Each
** check prints a line, the same built by the host's gcc and run in the host's
** folder, so run.sh compares them. Every file made is gone at the end.
**
** - Mixed: small and large writes and reads on one "w+" stream, ftell after
**   each, fseek between them, ungetc then a large fread, a large write over
**   the middle after a read, a large fread cut short at the end of the file.
** - Update streams: "r+" read, then written, then read; "r+" written first
**   and "w+" read first (oocc#203); "a" and "a+", whose writes go at the end,
**   "a+" read first, and ftell after each append (oocc#203).
** - 65,535 bytes, the most one request can be, written and read whole.
** - A buffer that crosses a bank (OODOS's MEM_ALLOC with MAF_CROSS): a large
**   fread into it, fresh and after a small one, and a large fwrite from it.
**   FS_READ and FS_WRITE refuse a buffer that crosses a bank, so the library
**   splits there. On the host the same offsets in a plain block.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __OODOS__
#include <oodos.h>
#endif

#define BIG         65535U
#define CROSS       0x12000UL   /* the crossing block: a bank and 32 pages (the furthest read ends at 0x11C00) */

static unsigned Fails;
static unsigned char Buf[5000];
static unsigned char Got[5000];

static void Check (int Ok, const char* What)
{
    printf ("%s: %s\n", What, Ok ? "ok" : "FAILED");
    if (!Ok) {
        ++Fails;
    }
}

/* Byte I of the files written here */
static unsigned char Pat (unsigned long I)
{
    return (unsigned char) ((I * 13) ^ (I >> 9));
}

static void Fill (unsigned char* P, unsigned long At, unsigned N)
{
    unsigned I;
    for (I = 0; I < N; ++I) {
        P[I] = Pat (At + I);
    }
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

/* A byte of memory by its address, rebuilt each time: a C step wraps within
** its bank (spec/abi-65816.md 9.5), and these blocks cross one
*/
static unsigned char* At (unsigned long Base, unsigned long Off)
{
    return (unsigned char*) (Base + Off);
}

#ifdef __OODOS__
static unsigned long Block (unsigned Pages, unsigned Flags)
{
    struct oodos_mem_alloc B;

    B.len = sizeof (B);
    B.flags = Flags;
    B.pages = Pages;
    B.bank = 0;
    if (oodos_callp (MEM_ALLOC, &B) != 0) {
        return 0;
    }
    return ((unsigned long) oodos_x << 16) | oodos_a;
}
#define BIGBLOCK()      Block (256, 0)
#define CROSSBLOCK()    Block ((unsigned) (CROSS >> 8), MAF_CROSS | MAF_BANK)
#else
#define BIGBLOCK()      ((unsigned long) malloc (BIG))
#define CROSSBLOCK()    ((unsigned long) malloc (CROSS))
#endif

static void Mixed (void)
{
    FILE* F = fopen ("MIX.DAT", "w+");
    unsigned I;

    Check (F != 0, "mixed: fopen w+");
    if (F == 0) {
        return;
    }
    Fill (Buf, 0, 5000);
    Check (fwrite (Buf, 1, 100, F) == 100 && ftell (F) == 100L, "mixed: fwrite 100, small");
    Check (fwrite (Buf + 100, 1, 3000, F) == 3000 && ftell (F) == 3100L, "mixed: fwrite 3,000, large");
    Check (fwrite (Buf + 3100, 100, 19, F) == 19 && ftell (F) == 5000L, "mixed: fwrite 19 of 100, small");
    rewind (F);
    Check (fread (Got, 1, 10, F) == 10 && ftell (F) == 10L, "mixed: fread 10");
    Check (fread (Got + 10, 1, 4000, F) == 4000 && ftell (F) == 4010L && Same (Got, 0, 4010),
           "mixed: fread 4,000, 2,038 of them buffered");
    Check (fgetc (F) == Pat (4010) && ungetc ('Q', F) == 'Q' && ftell (F) == 4010L, "mixed: fgetc, ungetc");
    memset (Got, 0, sizeof (Got));
    Check (fread (Got, 1, 2500, F) == 990 && Got[0] == 'Q' && Same (Got + 1, 4011, 989),
           "mixed: ungetc's byte, then a large fread to the end: 990");
    Check (feof (F) && !ferror (F) && fgetc (F) == EOF, "mixed: the end of the file, no error");
    Check (fseek (F, 1000, SEEK_SET) == 0 && fread (Got, 2048, 1, F) == 1 && ftell (F) == 3048L &&
           Same (Got, 1000, 2048), "mixed: fseek, fread one of 2,048");
    Check (fseek (F, -48, SEEK_CUR) == 0 && ftell (F) == 3000L && fread (Got, 1, 2500, F) == 2000 &&
           Same (Got, 3000, 2000), "mixed: fseek back, a large fread cut short");
    /* a large write over the middle, after a read */
    memset (Buf, 'w', 3000);
    Check (fseek (F, 500, SEEK_SET) == 0 && fwrite (Buf, 1, 3000, F) == 3000 && ftell (F) == 3500L,
           "mixed: fseek, fwrite 3,000 after a read");
    memset (Got, 0, sizeof (Got));
    Check (fseek (F, 0, SEEK_SET) == 0 && fread (Got, 1, 5000, F) == 5000, "mixed: fseek, fread 5,000");
    for (I = 500; I < 3500 && Got[I] == 'w'; ++I) {
    }
    Check (Same (Got, 0, 500) && I == 3500 && Same (Got + 3500, 3500, 1500), "mixed: what it holds");
    /* a small write after a large one, then fflush and a read at the end */
    Fill (Buf, 0, 5000);
    Check (fseek (F, 0, SEEK_END) == 0 && fwrite (Buf, 1, 2500, F) == 2500 && fwrite (Buf, 1, 7, F) == 7 &&
           ftell (F) == 7507L, "mixed: at the end, fwrite 2,500 and 7");
    Check (fflush (F) == 0 && fread (Got, 1, 3000, F) == 0 && feof (F) && !ferror (F),
           "mixed: fflush, a large fread at the end: 0");
    Check (fseek (F, -2507, SEEK_END) == 0 && fread (Got, 1, 3000, F) == 2507 && feof (F) &&
           Same (Got, 0, 2500) && Same (Got + 2500, 0, 7), "mixed: fseek from the end, fread 3,000: 2,507");
    Check (fseek (F, 4000, SEEK_SET) == 0 && fread (Got, 1000, 3, F) == 3 && fread (Got, 1000, 3, F) == 0 &&
           feof (F), "mixed: fread of three 1,000s, whole, then none");
    Check (fclose (F) == 0, "mixed: fclose");
}

static void Update (void)
{
    FILE* F;
    unsigned I;

    /* r+: read, then written, then read (an fseek between each) */
    F = fopen ("MIX.DAT", "r+");
    Check (F != 0, "update: fopen r+");
    if (F != 0) {
        Check (fread (Got, 1, 2100, F) == 2100 && Same (Got, 0, 500), "update: fread 2,100");
        memset (Buf, 'r', 2100);
        Check (fseek (F, 0, SEEK_CUR) == 0 && fwrite (Buf, 1, 2100, F) == 2100 && ftell (F) == 4200L,
               "update: fseek, fwrite 2,100");
        Check (fseek (F, 2000, SEEK_SET) == 0 && fread (Got, 1, 2300, F) == 2300, "update: fseek, fread 2,300");
        for (I = 100; I < 2300 && Got[I] == 'r'; ++I) {
        }
        Check (Got[0] == 'w' && Got[99] == 'w' && I == 2200 && Same (Got + 2200, 4200, 100), "update: what it holds");
        Check (fclose (F) == 0, "update: fclose");
    }

    /* oocc#203: an update stream's first operation either way: r+ written first, w+ read first (the end) */
    F = fopen ("MIX.DAT", "r+");
    Check (F != 0 && fwrite ("HEAD", 1, 4, F) == 4 && ftell (F) == 4L && !ferror (F), "update: r+, fwrite first");
    Check (F != 0 && fseek (F, 0, SEEK_SET) == 0 && fread (Got, 1, 6, F) == 6 && memcmp (Got, "HEAD", 4) == 0 &&
           Same (Got + 4, 4, 2), "update: r+, what it holds");
    if (F != 0) {
        fclose (F);
    }
    F = fopen ("NEW.DAT", "w+");
    Check (F != 0 && fread (Got, 1, 10, F) == 0 && feof (F) && !ferror (F), "update: w+, fread first: the end");
    Check (F != 0 && fseek (F, 0, SEEK_SET) == 0 && fwrite (Buf, 1, 3, F) == 3 && fclose (F) == 0 &&
           remove ("NEW.DAT") == 0, "update: then written");

    /* a: each write at the end, small and large; ftell counts from the end (oocc#203) */
    Fill (Buf, 0, 5000);
    F = fopen ("APP.DAT", "w");
    Check (F != 0 && fwrite (Buf, 1, 1000, F) == 1000 && fclose (F) == 0, "append: a file of 1,000");
    F = fopen ("APP.DAT", "a");
    Check (F != 0 && fwrite (Buf + 1000, 1, 3000, F) == 3000 && ftell (F) == 4000L &&
           fwrite (Buf + 4000, 1, 10, F) == 10 && ftell (F) == 4010L && fclose (F) == 0,
           "append: fopen a, fwrite 3,000 and 10, ftell 4,000 and 4,010");
    /* a+: read from the start first (oocc#203), then written at the end, wherever the stream was */
    F = fopen ("APP.DAT", "a+");
    Check (F != 0, "append: fopen a+");
    if (F != 0) {
        memset (Got, 0, sizeof (Got));
        Check (fread (Got, 1, 2500, F) == 2500 && Same (Got, 0, 2500) && ftell (F) == 2500L,
               "append: fread 2,500 first, from the start");
        Check (fseek (F, 0, SEEK_CUR) == 0 && fwrite (Buf + 4010, 1, 990, F) == 990 && ftell (F) == 5000L &&
               fwrite (Buf, 1, 2048, F) == 2048 && ftell (F) == 7048L,
               "append: fwrite 990 and 2,048 at the end, ftell 5,000 and 7,048");
        Check (fclose (F) == 0, "append: fclose");
    }
    F = fopen ("APP.DAT", "r");
    memset (Got, 0, sizeof (Got));
    Check (F != 0 && fread (Got, 1, 5000, F) == 5000 && Same (Got, 0, 5000) && fread (Buf, 1, 3000, F) == 2048 &&
           Same (Buf, 0, 2048) && fgetc (F) == EOF && feof (F), "append: what it holds, 7,048");
    if (F != 0) {
        fclose (F);
    }
    /* a+ and r+: read to the end, then written with no fseek (C 7.21.5.3; oocc#203) */
    F = fopen ("APP.DAT", "a+");
    Check (F != 0 && fread (Got, 1, 5000, F) == 5000 && fread (Got, 1, 3000, F) == 2048 && fgetc (F) == EOF &&
           feof (F) && fwrite (Buf, 1, 952, F) == 952 && !ferror (F) && ftell (F) == 8000L && fclose (F) == 0,
           "append: a+ read to the end, fwrite 952");
    F = fopen ("APP.DAT", "r+");
    Check (F != 0 && fseek (F, 7900, SEEK_SET) == 0 && fread (Got, 1, 500, F) == 100 && feof (F) &&
           fwrite (Buf + 952, 1, 100, F) == 100 && !ferror (F) && ftell (F) == 8100L && fclose (F) == 0,
           "update: r+ read to the end, fwrite 100");
    F = fopen ("APP.DAT", "r");
    Check (F != 0 && fseek (F, 7048, SEEK_SET) == 0 && fread (Got, 1, 2000, F) == 1052 && Same (Got, 0, 1052),
           "update: what the two hold");
    if (F != 0) {
        fclose (F);
    }
    Check (remove ("APP.DAT") == 0 && remove ("MIX.DAT") == 0, "update: remove");
}

static void Whole (void)
{
    unsigned long B = BIGBLOCK ();
    unsigned char* P = (unsigned char*) B;
    FILE* F;
    unsigned I;
    int Ok = 1;

    Check (B != 0, "65,535: a 64 KB block");
    if (B == 0) {
        return;
    }
    for (I = 0; I < BIG; ++I) {
        P[I] = Pat (I);
    }
    F = fopen ("BIG.DAT", "w");
    Check (F != 0 && fwrite (P, 1, BIG, F) == BIG && ftell (F) == 65535L && fclose (F) == 0,
           "65,535: fwrite, one request");
    memset (P, 0, BIG);
    F = fopen ("BIG.DAT", "r");
    Check (F != 0 && fread (P, 1, BIG, F) == BIG && ftell (F) == 65535L, "65,535: fread, one request");
    for (I = 0; I < BIG; ++I) {
        if (P[I] != Pat (I)) {
            Ok = 0;
            break;
        }
    }
    Check (Ok, "65,535: the bytes read");
    Check (F != 0 && fread (P, 1, BIG, F) == 0 && feof (F) && !ferror (F), "65,535: then 0, the end");
    if (F != 0) {
        fclose (F);
    }
}

static void Crossing (void)
{
    unsigned long B = CROSSBLOCK ();
    unsigned long I;
    FILE* F;
    int Ok;

    Check (B != 0, "crossing: a block across a bank");
    if (B == 0) {
        return;
    }

    /* A large fread into it, from 4 KB before the bank's end, on a stream just opened */
    *At (B, 0xEFFFUL) = 0x5A;
    F = fopen ("BIG.DAT", "r");
    Check (F != 0 && fseek (F, 5000, SEEK_SET) == 0 && fread (At (B, 0xF000UL), 1, 8192, F) == 8192 &&
           ftell (F) == 13192L, "crossing: fread 8,192 across a bank");
    for (Ok = 1, I = 0; I < 8192; ++I) {
        if (*At (B, 0xF000UL + I) != Pat (5000 + I)) {
            Ok = 0;
            break;
        }
    }
    Check (Ok && *At (B, 0xEFFFUL) == 0x5A, "crossing: the bytes read, both banks'");

    /* The same after a small fread: what was buffered crosses the bank */
    Check (F != 0 && fseek (F, 0, SEEK_SET) == 0 && fread (Got, 1, 100, F) == 100 &&
           fread (At (B, 0xFC00UL), 1, 8192, F) == 8192 && ftell (F) == 8292L,
           "crossing: fread 100, then 8,192 across a bank, 1,948 of them buffered");
    for (Ok = 1, I = 0; I < 8192; ++I) {
        if (*At (B, 0xFC00UL + I) != Pat (100 + I)) {
            Ok = 0;
            break;
        }
    }
    Check (Ok && Same (Got, 0, 100), "crossing: the bytes read");
    if (F != 0) {
        fclose (F);
    }

    /* Records of 512, small requests, read one after another into it from 3,840 bytes before the bank's end: the
    ** eighth crosses it (oocc#177's review, R177-1), and goes straight to the file as a large one does
    */
    F = fopen ("BIG.DAT", "r");
    Check (F != 0, "crossing: fopen for records");
    for (Ok = F != 0, I = 0; I < 15 && Ok; ++I) {
        Ok = fread (At (B, 0xF100UL + I * 512), 1, 512, F) == 512;
    }
    Check (Ok && ftell (F) == 7680L, "crossing: fread 15 records of 512 across a bank");
    for (Ok = 1, I = 0; I < 7680; ++I) {
        if (*At (B, 0xF100UL + I) != Pat (I)) {
            Ok = 0;
            break;
        }
    }
    Check (Ok, "crossing: the records read");
    if (F != 0) {
        fclose (F);
    }
    for (I = 0; I < 7680; ++I) {
        *At (B, 0xF100UL + I) = Pat (I + 3);
    }
    F = fopen ("REC.DAT", "w");
    for (Ok = F != 0, I = 0; I < 15 && Ok; ++I) {
        Ok = fwrite (At (B, 0xF100UL + I * 512), 1, 512, F) == 512;
    }
    Check (Ok && ftell (F) == 7680L && fclose (F) == 0, "crossing: fwrite 15 records of 512 across a bank");
    F = fopen ("REC.DAT", "r");
    Check (F != 0 && fread (Got, 1, 3840, F) == 3840 && Same (Got, 3, 3840) && fread (Got, 1, 3840, F) == 3840 &&
           Same (Got, 3843, 3840) && fread (Got, 1, 1, F) == 0, "crossing: the records written");
    if (F != 0) {
        fclose (F);
    }

    /* A large fwrite from it */
    for (I = 0; I < 8192; ++I) {
        *At (B, 0xF000UL + I) = Pat (I + 7);
    }
    F = fopen ("CROSS.DAT", "w");
    Check (F != 0 && fwrite (At (B, 0xF000UL), 1, 8192, F) == 8192 && fclose (F) == 0,
           "crossing: fwrite 8,192 across a bank");
    F = fopen ("CROSS.DAT", "r");
    Check (F != 0 && fread (Got, 1, 4096, F) == 4096 && Same (Got, 7, 4096) && fread (Got, 1, 4096, F) == 4096 &&
           Same (Got, 4103, 4096) && fread (Got, 1, 1, F) == 0, "crossing: the bytes written");
    if (F != 0) {
        fclose (F);
    }
    Check (remove ("CROSS.DAT") == 0 && remove ("REC.DAT") == 0 && remove ("BIG.DAT") == 0, "crossing: remove");
}

int main (void)
{
    Mixed ();
    Update ();
    Whole ();
    Crossing ();
    printf ("STREAMS: %s\n", Fails == 0 ? "all as expected" : "FAILED");
    return Fails != 0;
}
