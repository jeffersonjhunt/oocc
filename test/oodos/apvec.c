/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc issue 140: APVEC.816, <ooap.h>'s test program under OODOS (test/oodos/ooap.sh).
**
**     APVEC.816 vec LIST    ooap's test vector files LIST names, a path a line, run through the library
**     APVEC.816 need        ooap_require(), then "apvec: held" and the card given back
**     APVEC.816 busy        the card taken, then APVEC.816 need run as a child while it is held
**     APVEC.816 time OP N   N of OP (none, add, mul or div) on two fixed values, for the harness's cycles
**
** vec: each file is one operation in one mode (ooap's contracts/vectors.md): a 128-byte header, then 96-byte
** records. Each record is done by the library's function for its operation, its operands and its result in the
** record's formats (ooap_format, or ooap_convert for FLD's round trip), and compared bit for bit: the result, the
** second result (FATAN2's magnitude), ERRCODE (ooap_errcode), and TEXT for FTOA. Only records in C's mode
** (nearest-even, SINGLE: $90) with exactness 0 are given; any other is counted wrong, as is a record the library has
** no function for. It says "FILE: N records, W wrong" for each file, the first few wrong records of each, and at the
** end "apvec: N records in F files, W wrong".
*/

#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ooap.h>

#define HEAD    128
#define REC     96
#define SHOWN   3

static unsigned char Head[HEAD];
static unsigned char Rec[REC];
static char Path[128];
static char Text[OOAP_TEXT_SIZE];
static unsigned long Records;
static unsigned long Wrong;
static unsigned Files;

static uint32_t U32 (const unsigned char* P)
{
    return P[0] | ((uint32_t) P[1] << 8) | ((uint32_t) P[2] << 16) | ((uint32_t) P[3] << 24);
}

static void Bytes (const char* What, const unsigned char* P, unsigned N)
{
    unsigned I;

    printf (" %s", What);
    for (I = 0; I < N; ++I) {
        printf ("%02X", P[I]);
    }
}

/* The value's bytes, little-endian, padded with zeros to 8 */
static void Le (unsigned char* P, uint32_t V)
{
    unsigned I;

    memset (P, 0, 8);
    for (I = 0; I < 4; ++I) {
        P[I] = (unsigned char) (V >> (8 * I));
    }
}

/* One record: 1 right, 0 wrong (with what it got in Got, Got2, *Err and Text) */
static int One (const unsigned char* R, unsigned char* Got, unsigned char* Got2, unsigned char* Err)
{
    unsigned Op = R[0] | (R[1] << 8);
    unsigned Fmt = R[3];
    unsigned Out = R[38];
    uint32_t A = U32 (R + 4);
    uint32_t B = U32 (R + 12);
    uint32_t M = 0;
    int Text0 = 0;

    memset (Got, 0, 8);
    memset (Got2, 0, 8);
    Text[0] = 0;
    if (R[2] != (OOAP_CT_ROUND | OOAP_CT_SINGLE) || R[37] != 0) {
        return 0;
    }
    if (Op == OOAP_C_FLD) {
        ooap_convert (Got, Out, R + 4, Fmt);
    } else if (Op == OOAP_C_FTOA) {
        if (ooap_format (Fmt)) {
            return 0;
        }
        ooap_ftoa (A, Text);
        Text0 = 1;
    } else if (Op == OOAP_C_ATOF) {
        if (ooap_format (Out)) {
            return 0;
        }
        Le (Got, ooap_atof ((const char*) R + 48));
    } else {
        if (Out != Fmt && Op != OOAP_C_FCMP) {
            return 0;
        }
        if (ooap_format (Fmt)) {
            return 0;
        }
        switch (Op) {
        case OOAP_C_FADD:   Le (Got, ooap_add (A, B)); break;
        case OOAP_C_FSUB:   Le (Got, ooap_sub (A, B)); break;
        case OOAP_C_FMUL:   Le (Got, ooap_mul (A, B)); break;
        case OOAP_C_FDIV:   Le (Got, ooap_div (A, B)); break;
        case OOAP_C_FCMP:   Got[0] = (unsigned char) ooap_cmp (A, B); break;
        case OOAP_C_FSQRT:  Le (Got, ooap_sqrt (B)); break;
        case OOAP_C_FINT:   Le (Got, ooap_floor (B)); break;
        case OOAP_C_FTRUNC: Le (Got, ooap_trunc (B)); break;
        case OOAP_C_FSIN:   Le (Got, ooap_sin (B)); break;
        case OOAP_C_FCOS:   Le (Got, ooap_cos (B)); break;
        case OOAP_C_FTAN:   Le (Got, ooap_tan (B)); break;
        case OOAP_C_FATAN:  Le (Got, ooap_atan (B)); break;
        case OOAP_C_FATAN2: Le (Got, ooap_atan2 (A, B, &M)); Le (Got2, M); break;
        case OOAP_C_FEXP:   Le (Got, ooap_exp (B)); break;
        case OOAP_C_FLN:    Le (Got, ooap_log (B)); break;
        default:            return 0;
        }
    }
    *Err = ooap_errcode;
    if (*Err != R[36]) {
        return 0;
    }
    if (Text0) {
        return strncmp (Text, (const char*) R + 48, OOAP_TEXT_SIZE) == 0;
    }
    return memcmp (Got, R + 20, 8) == 0 && memcmp (Got2, R + 28, 8) == 0;
}

static void File (const char* Name)
{
    FILE* F = fopen (Name, "rb");
    unsigned long N, I, W = 0;
    unsigned char Got[8], Got2[8], Err;

    if (F == 0 || fread (Head, 1, HEAD, F) != HEAD || memcmp (Head, "OOAPVEC", 8) != 0 ||
        Head[12] != REC || Head[13] != 0) {
        printf ("%s: not a vector file of 96-byte records\n", Name);
        ++Wrong;
        if (F) {
            fclose (F);
        }
        return;
    }
    N = U32 (Head + 20);
    for (I = 0; I < N; ++I) {
        if (fread (Rec, 1, REC, F) != REC) {
            printf ("%s: %lu records, not %lu\n", Name, I, N);
            ++W;
            break;
        }
        Err = 0xFF;
        if (!One (Rec, Got, Got2, &Err)) {
            if (++W <= SHOWN) {
                printf ("%s: record %lu (op %02X mode %02X fmt %u out %u):", Name, I, Rec[0], Rec[2], Rec[3], Rec[38]);
                Bytes ("a", Rec + 4, 8);
                Bytes ("b", Rec + 12, 8);
                Bytes ("want", Rec + 20, 8);
                Bytes ("", Rec + 28, 8);
                printf (" err %02X text \"%.32s\";", Rec[36], (const char*) Rec + 48);
                Bytes ("got", Got, 8);
                Bytes ("", Got2, 8);
                printf (" err %02X text \"%s\"\n", Err, Text);
            }
        }
    }
    fclose (F);
    ++Files;
    Records += N;
    Wrong += W;
    printf ("%s: %lu records, %lu wrong\n", Name, N, W);
}

static int Vec (const char* List)
{
    FILE* L = fopen (List, "r");
    unsigned E = ooap_open ();

    if (E) {
        printf ("apvec: ooap_open: %u\n", E);
        return 1;
    }
    if (L == 0) {
        printf ("apvec: can't open %s\n", List);
        return 1;
    }
    while (fgets (Path, sizeof Path, L)) {
        Path[strcspn (Path, "\r\n")] = 0;
        if (Path[0]) {
            File (Path);
        }
    }
    fclose (L);
    E = ooap_close ();
    if (E) {
        printf ("apvec: ooap_close: %u\n", E);
        return 1;
    }
    printf ("apvec: %lu records in %u files, %lu wrong\n", Records, Files, Wrong);
    return Wrong != 0;
}

/* N of the operation, the card held: the harness's cycles for the run, less "none"'s, are N operations' */
static int Time (const char* Op, unsigned long N)
{
    static volatile uint32_t X = 0x3FC00000;        /* 1.5 */
    static volatile uint32_t Y = 0x40490FDB;        /* pi */
    volatile uint32_t Z = 0;
    unsigned long I;
    int K = strcmp (Op, "add") == 0 ? 1 : strcmp (Op, "mul") == 0 ? 2 : strcmp (Op, "div") == 0 ? 3 : 0;

    ooap_require ();
    if (K == 1) {
        for (I = 0; I < N; ++I) Z = ooap_add (X, Y);
    } else if (K == 2) {
        for (I = 0; I < N; ++I) Z = ooap_mul (X, Y);
    } else if (K == 3) {
        for (I = 0; I < N; ++I) Z = ooap_div (X, Y);
    } else {
        for (I = 0; I < N; ++I) Z = X;
    }
    printf ("apvec: %lu of %s: %08lX\n", N, Op, (unsigned long) Z);
    return 0;
}

int main (int argc, char** argv)
{
    static char* Child[] = { "APVEC.816", "need", 0 };
    unsigned E;
    int Code;

    if (argc == 3 && strcmp (argv[1], "vec") == 0) {
        return Vec (argv[2]);
    }
    if (argc == 2 && strcmp (argv[1], "need") == 0) {
        ooap_require ();
        printf ("apvec: held\n");
        return ooap_close () != 0;
    }
    if (argc == 2 && strcmp (argv[1], "busy") == 0) {
        E = ooap_open ();
        printf ("apvec: open %u\n", E);
        fflush (stdout);
        Code = spawnv (P_WAIT, "APVEC.816", Child);
        printf ("apvec: the child ended %d\n", Code);
        printf ("apvec: close %u\n", ooap_close ());
        return 0;
    }
    if (argc == 4 && strcmp (argv[1], "time") == 0) {
        return Time (argv[2], strtoul (argv[3], 0, 10));
    }
    printf ("usage: APVEC.816 vec LIST | need | busy | time OP N\n");
    return 2;
}
