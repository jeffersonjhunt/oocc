/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc (oocc issue 140): <ooap.h>, the OO-AP from C under OODOS 2.x. OODOS's
** group $15 (OODOS 2.14; the Programmer's Guide, chapter 7, "The OO-AP")
** gives the card to one program at a time and the address of its registers;
** the holder drives the scalar unit itself, as ooap's host contract gives it
** (contracts/host.md, at util/run816/ooap.pin): an operand into OPBUF in FMT's
** format, a command into CMD, STATUS read until BUSY clears, then ERRCODE, and
** for a result FST and OPBUF. OODOS never turns the card's interrupt on, so
** the library polls; it writes only CMD, REGSEL, FMT, OPBUF and TEXT.
**
** Every operation keeps R0 its destination and source (REGSEL 0, as AP_OPEN
** leaves it), and does what ooap's test vectors say a build does with a record
** (contracts/vectors.md): operand a loaded into R0 by FLD, operand b the
** command's source in OPBUF, then FST of R0. ooap_errcode is the command's
** ERRCODE ORed with the FST's, as the vectors give it; the load of a isn't in
** it, nor is it in a record's (but for a conversion's and FTOA's, whose load
** is the operation). The arithmetic and the transcendentals, the hot path,
** are in assembly (ooapop.s); the rest is here.
*/

#include <stdlib.h>
#include <oodos.h>
#include "oocc_sys.h"

#define OOAP 0                          /* the register block's offsets, from ooap's header */
#include <ooap.h>

/* Group $15's functions (OODOS 2.14's os.h AP_INFO, AP_OPEN and AP_CLOSE) */
#define FN_OPEN         0x1501u
#define FN_CLOSE        0x1502u

/* C's mode: nearest-even, every result rounded to 24 bits (os.h's APM_ROUND | APM_SINGLE) */
#define MODE_C          (OOAP_CT_ROUND | OOAP_CT_SINGLE)

/* The card's registers, as AP_OPEN gave them; 0 while the program doesn't hold it (ooapop.s's too) */
volatile unsigned char* __ooap_regs;
#define R __ooap_regs

/* (oocc#294) Whether AP_DIRECT gave the program the direct registers, for ooapjob.c's ooap_ask(): until the close */
unsigned char __ooap_direct;

/* The library's format */
static unsigned char Fmt = OOAP_FMT_IEEE32;

unsigned char ooap_errcode;



/* CMD, BUSY waited for: ERRCODE */
static unsigned char Cmd (unsigned char C)
{
    R[OOAP_CMD] = C;
    while (R[OOAP_STATUS] & OOAP_ST_BUSY) {
    }
    return R[OOAP_ERRCODE];
}



static void Put (uint32_t V)
{
    *(volatile uint32_t*) (R + OOAP_OPBUF) = V;
}



static uint32_t Get (void)
{
    return *(volatile uint32_t*) (R + OOAP_OPBUF);
}



static unsigned Ooap_open (void)
{
    unsigned E = oodos_call (FN_OPEN, MODE_C);

    if (E == 0) {
        R = (volatile unsigned char*) (((unsigned long) oodos_x << 16) | oodos_a);
        Fmt = OOAP_FMT_IEEE32;
        R[OOAP_FMT] = Fmt;
    }
    return E;
}



void ooap_require (void)
{
    static const char InUse[] = "OO-AP in use\n";
    static const char Required[] = "OO-AP required\n";
    unsigned E = ooap_open ();

    if (E == 0) {
        return;
    }
    if (E == E_BUSY) {
        _oocc_write (2, InUse, sizeof InUse - 1);
    } else {
        _oocc_write (2, Required, sizeof Required - 1);
    }
    exit (EXIT_FAILURE);
}



static unsigned Ooap_close (void)
{
    unsigned E = oodos_call (FN_CLOSE, 0);

    if (E == 0) {
        R = 0;
        __ooap_direct = 0;
    }
    return E;
}



static unsigned Ooap_format (unsigned F)
{
    if (F != OOAP_FMT_IEEE32 && F != OOAP_FMT_MBF32 && F != OOAP_FMT_INT32 && F != OOAP_FMT_FIXED) {
        return E_BADARG;
    }
    Fmt = (unsigned char) F;
    if (R) {
        R[OOAP_FMT] = Fmt;
    }
    return 0;
}



static int Ooap_cmp (uint32_t A, uint32_t B)
{
    Put (A);
    Cmd (OOAP_C_FLD);
    Put (B);
    ooap_errcode = Cmd (OOAP_C_FCMP);
    return (signed char) R[OOAP_OPBUF];
}



/* R0 = atan2(R0, x), R1 the magnitude: R1 stored first (REGSEL's source 1), then R0 */
static uint32_t Ooap_atan2 (uint32_t Y, uint32_t X, uint32_t* M)
{
    unsigned char E;

    Put (Y);
    Cmd (OOAP_C_FLD);
    Put (X);
    E = Cmd (OOAP_C_FATAN2);
    R[OOAP_REGSEL] = 0x01;
    E |= Cmd (OOAP_C_FST);
    if (M) {
        *M = Get ();
    }
    R[OOAP_REGSEL] = 0x00;
    ooap_errcode = E | Cmd (OOAP_C_FST);
    return Get ();
}



/* The formats' sizes in bytes, by code */
static const unsigned char Size[8] = { 5, 4, 1, 2, 4, 4, 4, 8 };

static void Ooap_convert (void* To, unsigned ToFmt, const void* From, unsigned FromFmt)
{
    const unsigned char* F = (const unsigned char*) From;
    unsigned char* T = (unsigned char*) To;
    unsigned char E;
    unsigned I;

    R[OOAP_FMT] = (unsigned char) FromFmt;
    for (I = 0; I < 8; ++I) {
        R[OOAP_OPBUF + I] = I < Size[FromFmt & 7] ? F[I] : 0;
    }
    E = Cmd (OOAP_C_FLD);
    R[OOAP_FMT] = (unsigned char) ToFmt;
    ooap_errcode = E | Cmd (OOAP_C_FST);
    for (I = 0; I < Size[ToFmt & 7]; ++I) {
        T[I] = R[OOAP_OPBUF + I];
    }
    R[OOAP_FMT] = Fmt;
}



static uint32_t Ooap_fromlong (long N)
{
    unsigned char E;

    R[OOAP_FMT] = OOAP_FMT_INT32;
    Put ((uint32_t) N);
    E = Cmd (OOAP_C_FLD);
    R[OOAP_FMT] = Fmt;
    ooap_errcode = E | Cmd (OOAP_C_FST);
    return Get ();
}



static long Ooap_tolong (uint32_t X)
{
    unsigned char E;

    Put (X);
    E = Cmd (OOAP_C_FLD);
    R[OOAP_FMT] = OOAP_FMT_INT32;
    ooap_errcode = E | Cmd (OOAP_C_FST);
    R[OOAP_FMT] = Fmt;
    return (long) Get ();
}



/* R0 = x, then TEXT = R0's digits */
static void Ooap_ftoa (uint32_t X, char* Text)
{
    unsigned char E;
    unsigned I;

    Put (X);
    E = Cmd (OOAP_C_FLD);
    ooap_errcode = E | Cmd (OOAP_C_FTOA);
    for (I = 0; I < OOAP_TEXT_SIZE - 1 && (Text[I] = R[OOAP_TEXT + I]) != 0; ++I) {
    }
    Text[I] = 0;
}



/* TEXT = text, then R0 = the number, stored */
static uint32_t Ooap_atof (const char* Text)
{
    unsigned char E;
    unsigned I;

    for (I = 0; I < OOAP_TEXT_SIZE - 1 && Text[I] != 0; ++I) {
        R[OOAP_TEXT + I] = Text[I];
    }
    R[OOAP_TEXT + I] = 0;
    E = Cmd (OOAP_C_ATOF);
    ooap_errcode = E | Cmd (OOAP_C_FST);
    return Get ();
}



/* oocc#254: the card under one lock, __ooap_mtx (recursive), taken by each
** call once a second thread has existed (ooapop.s's operations take it too),
** so two threads' calls never mix on the card. The format and ooap_errcode are
** the program's, shared, and read after the lock is dropped: a program whose
** threads use the OO-AP calls it under a mutex of its own (R258-4;
** doc/guide/threads.md, "Still one thread at a time")
*/
#include <threads.h>

mtx_t __ooap_mtx = { 0, 0, 0, 0, mtx_recursive };

#define LOCK()          _OOCLIB_LOCK (__ooap_mtx)
#define UNLOCK()        _OOCLIB_UNLOCK (__ooap_mtx)

/* ooapop.s's lock and unlock, A, X and Y its own to keep */
void __ooap_lock (void)
{
    LOCK ();
}

void __ooap_unlock (void)
{
    UNLOCK ();
}

/* (oocc#294) <ooap.h>'s, for ooapjob.c and a program's own code that drives the card */
void ooap_lock (void)
{
    LOCK ();
}

void ooap_unlock (void)
{
    UNLOCK ();
}

unsigned ooap_open (void)
{
    unsigned R;

    LOCK ();
    R = Ooap_open ();
    UNLOCK ();
    return R;
}

unsigned ooap_close (void)
{
    unsigned R;

    LOCK ();
    R = Ooap_close ();
    UNLOCK ();
    return R;
}

unsigned ooap_format (unsigned F)
{
    unsigned R;

    LOCK ();
    R = Ooap_format (F);
    UNLOCK ();
    return R;
}

int ooap_cmp (uint32_t A, uint32_t B)
{
    int R;

    LOCK ();
    R = Ooap_cmp (A, B);
    UNLOCK ();
    return R;
}

uint32_t ooap_atan2 (uint32_t Y, uint32_t X, uint32_t* M)
{
    uint32_t R;

    LOCK ();
    R = Ooap_atan2 (Y, X, M);
    UNLOCK ();
    return R;
}

void ooap_convert (void* To, unsigned ToFmt, const void* From, unsigned FromFmt)
{
    LOCK ();
    Ooap_convert (To, ToFmt, From, FromFmt);
    UNLOCK ();
}

uint32_t ooap_fromlong (long N)
{
    uint32_t R;

    LOCK ();
    R = Ooap_fromlong (N);
    UNLOCK ();
    return R;
}

long ooap_tolong (uint32_t X)
{
    long R;

    LOCK ();
    R = Ooap_tolong (X);
    UNLOCK ();
    return R;
}

void ooap_ftoa (uint32_t X, char* Text)
{
    LOCK ();
    Ooap_ftoa (X, Text);
    UNLOCK ();
}

uint32_t ooap_atof (const char* Text)
{
    uint32_t R;

    LOCK ();
    R = Ooap_atof (Text);
    UNLOCK ();
    return R;
}
