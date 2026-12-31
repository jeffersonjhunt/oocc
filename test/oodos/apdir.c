/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#294: APDIR.816, ooap_h_direct_wrappers (test/oodos/ooap.sh): <ooap.h>'s wrappers of OODOS 2.18's group $15
** interface 2, on the emulated OO-AP, with the card held. It says "apdir: ok WHAT" or "apdir: FAIL WHAT" for each
** check, and at the end "apdir: N failed", ending with 1 if any did.
**
**   - The direct path, ooap_ask(): V1 and V0 written through DIN, then a DOP (V2 = V0 + V1 on 32-bit lanes), then
**     another (V3 = V2 - V1 on 16-bit lanes), each answer read through DWIN and held to what C works out. It guards
**     a wrapper writing a register in the wrong order or width: a DOP whose last byte (+3, which issues it) is
**     written before the others runs the instruction before it (or a refused one); DIN or DWPTR written a byte
**     where it takes two (the second byte lost, or the register not set) puts the operands where the answer
**     doesn't read them. A prepared program (ooap_prog, DRUN) is asked the same way, then freed.
**   - The lock: the main thread takes the card's lock (ooap_lock) and writes half a question by hand (apdir.s, the
**     guide's copyable assembly: DWPTR and DIN), lets a second thread ask its own question through ooap_ask, and
**     waits until that thread waits for the lock (the lock's waiting bit) or has asked; then writes the rest, issues
**     it, reads its answer and drops the lock. Both answers must be right: a wrapper that doesn't take the lock
**     lets the second thread's DIN writes come between the main thread's, and one answer is wrong.
**   - The ring's calls, once each: a handle allocated, written, a VADD job on it waited for and then sent with
**     OOAP_NOWAIT and polled, a batch of two with a write before and a read after, the answers read back, the
**     handle freed; and a poll with nothing to poll, E_NOJOB.
**
** No time is used: each wait is on the card's BUSY, a job's poll, or the lock's byte.
*/

#include <stdio.h>
#include <string.h>
#include <threads.h>
#include <oodos.h>
#include <ooap.h>

/* The library's lock (libsrc/oodos/ooap.c): mtx_t's state, bit 1 set by a thread that is to wait for it */
extern mtx_t __ooap_mtx;

/* apdir.s, the guide's assembly */
volatile unsigned char* ap_regs;
unsigned char ap_vin;
unsigned ap_words[32];
unsigned char ap_op[4];
void ap_start (void);
void ap_din (unsigned first, unsigned n);
unsigned ap_dop (void);

#define VADD    0x10
#define VSUB    0x11
#define W16     OOAP_DM_W16
#define W32     OOAP_DM_W32

static unsigned Failed;

static void Check (int Ok, const char* What)
{
    printf ("apdir: %s %s\n", Ok ? "ok" : "FAIL", What);
    if (!Ok) {
        ++Failed;
    }
}

static unsigned long A[16], B[16], C[16], Sum[16], Sum2[16], Got[16], Got2[16];

/* lanes of 32 bits as bytes */
static int Same (const unsigned long* X, const unsigned long* Y)
{
    return memcmp (X, Y, 64) == 0;
}

static void Op (unsigned char* O, unsigned char Op, unsigned char Mode, unsigned char Regs, unsigned char Src2)
{
    O[OOAP_DOP_OP] = Op;
    O[OOAP_DOP_MODE] = Mode;
    O[OOAP_DOP_REGS] = Regs;
    O[OOAP_DOP_SRC2] = Src2;
}

/* The second thread: once let go, its own question, V5 = V0 + V1 with V0 = C */
static volatile unsigned char Go, Asked;
static struct ooap_ask Q2;
static unsigned E2;

static int Second (void* Arg)
{
    (void) Arg;
    while (!Go) {
        thrd_yield ();
    }
    memset (&Q2, 0, sizeof (Q2));
    Q2.vin = 0;
    Q2.in = C;
    Q2.inlen = 64;
    Op (Q2.op, VADD, W32, 0x50, 0x01);
    Q2.vout = 5;
    Q2.out = Got2;
    Q2.outlen = 64;
    E2 = ooap_ask (&Q2);
    Asked = 1;
    return 0;
}

static unsigned char Rec[2][OOAP_J_LEN];

/* A JOB record: COUNT 16 INT32 elements, D = A op B, the operands' first elements in h */
static void Job (unsigned char* J, unsigned char Op, unsigned H, unsigned Ao, unsigned Bo, unsigned Do)
{
    unsigned Off[3];
    unsigned K;

    Off[0] = Ao;
    Off[1] = Bo;
    Off[2] = Do;
    memset (J, 0, OOAP_J_LEN);
    J[OOAP_J_OP] = Op;
    J[OOAP_J_WIDTHS] = (OOAP_JW_4 << OOAP_JW_A) | (OOAP_JW_4 << OOAP_JW_B) | (OOAP_JW_4 << OOAP_JW_D);
    J[OOAP_J_FMT] = OOAP_FMT_INT32;
    J[OOAP_J_COUNT] = 16;
    for (K = 0; K < 3; ++K) {
        unsigned char* O = J + OOAP_J_A + K * OOAP_JO_LEN;
        O[OOAP_JO_HANDLE] = (unsigned char) H;
        O[OOAP_JO_OFF] = (unsigned char) Off[K];
        O[OOAP_JO_STRIDE] = 1;
    }
}

int main (void)
{
    static const unsigned char Def[] = { 7, 0, 4, 0, OOAP_PS_DOP, VADD, W32, 0x40, 0x01 };    /* V4 = V0 + V1 */
    struct ooap_ask Q;
    struct ooap_result R;
    struct ooap_xfer In, Out;
    unsigned I, E, H, St;
    thrd_t T;

    for (I = 0; I < 16; ++I) {          /* small halves: no lane overflows, at 16 bits or 32 */
        A[I] = 0x00030005ul * (I + 1);
        B[I] = 0x00010002ul * (I + 2);
        C[I] = 0x00500070ul + I;
        Sum[I] = A[I] + B[I];
        Sum2[I] = C[I] + B[I];
    }
    if (ooap_open () != 0) {
        puts ("apdir: FAIL the open");
        return 1;
    }
    memset (&Q, 0, sizeof (Q));
    Check (ooap_ask (&Q) == E_NOTFOUND, "a question before ooap_direct is E_NOTFOUND");
    Check (ooap_direct (&ap_regs) == 0 && ap_regs != 0, "ooap_direct");

    /* The direct path */
    memset (&Q, 0, sizeof (Q));
    Q.vl = 16;
    Q.vin = 1;
    Q.in = B;
    Q.inlen = 64;
    Check (ooap_ask (&Q) == 0 && Q.err == 0, "V1 written through DIN");
    Q.vin = 0;
    Q.in = A;
    Op (Q.op, VADD, W32, 0x20, 0x01);
    Q.vout = 2;
    Q.out = Got;
    Q.outlen = 64;
    memset (Got, 0, sizeof (Got));
    Check (ooap_ask (&Q) == 0 && Q.err == 0 && (Q.stat & OOAP_DS_DONE) && Same (Got, Sum),
           "V2 = V0 + V1, 32-bit lanes");
    {
        unsigned* G = (unsigned*) Got;
        const unsigned* S = (const unsigned*) Sum;
        const unsigned* Bw = (const unsigned*) B;
        int Ok;

        memset (&Q, 0, sizeof (Q));
        Q.vl = 32;
        Op (Q.op, VSUB, W16, 0x32, 0x01);
        Q.vout = 3;
        Q.out = Got;
        Q.outlen = 64;
        memset (Got, 0, sizeof (Got));
        Ok = ooap_ask (&Q) == 0 && Q.err == 0;
        for (I = 0; I < 32; ++I) {
            Ok = Ok && G[I] == (unsigned) (S[I] - Bw[I]);
        }
        Check (Ok, "V3 = V2 - V1, 16-bit lanes");
    }
    Check (ooap_prog (Def, sizeof (Def), &St) == 0 && St == 0, "ooap_prog: program 7, V4 = V0 + V1");
    memset (&Q, 0, sizeof (Q));
    Q.vl = 16;
    Q.prog = 7;
    Q.vout = 4;
    Q.out = Got;
    Q.outlen = 64;
    memset (Got, 0, sizeof (Got));
    Check (ooap_ask (&Q) == 0 && Q.err == 0 && Same (Got, Sum), "DRUN of program 7");
    Check (ooap_progfree (7) == 0, "ooap_progfree");
    Q.outlen = 0;
    Check (ooap_ask (&Q) == 0 && Q.err == OOAP_E_BADJOB, "DRUN of program 7 freed: E_BADJOB");

    /* The lock: half a question by hand, the second thread's between, the rest */
    Go = 0;
    Asked = 0;
    Check (thrd_create (&T, Second, 0) == thrd_success, "the second thread");
    ooap_lock ();
    ap_vin = 0;
    memcpy (ap_words, A, 64);
    ap_start ();
    ap_din (0, 16);
    Go = 1;
    while (!(__ooap_mtx.state & 2) && !Asked) {
        thrd_yield ();
    }
    ap_din (16, 16);
    Op (ap_op, VADD, W32, 0x60, 0x01);         /* V6 = V0 + V1 */
    E = ap_dop ();
    memset (&Q, 0, sizeof (Q));
    Q.vout = 6;
    Q.out = Got;
    Q.outlen = 64;
    memset (Got, 0, sizeof (Got));
    Check (E == 0 && ooap_ask (&Q) == 0 && Same (Got, Sum), "the main thread's question, the lock held");
    ooap_unlock ();
    thrd_join (T, 0);
    Check (E2 == 0 && Q2.err == 0 && Same (Got2, Sum2), "the second thread's question, after the lock");

    /* The ring's calls */
    Check (ooap_alloc (256, &H) == 0 && H != 0, "ooap_alloc");
    Check (ooap_write (H, 0, A, 64) == 0 && ooap_write (H, 64, B, 64) == 0, "ooap_write");
    Job (Rec[0], VADD, H, 0, 16, 32);
    memset (&R, 0xFF, sizeof (R));
    Check (ooap_job (Rec[0], OOAP_WAIT, &R) == 0 && R.status == 0 && R.done == 16 && !R.running, "ooap_job, waited");
    memset (Got, 0, sizeof (Got));
    Check (ooap_read (H, 128, Got, 64) == 0 && Same (Got, Sum), "ooap_read: the job's answer");
    Check (ooap_job (Rec[0], OOAP_NOWAIT, &R) == 0, "ooap_job, OOAP_NOWAIT");
    do {
        E = ooap_job (0, OOAP_POLL, &R);
    } while (E == 0 && R.running);
    Check (E == 0 && R.status == 0 && R.done == 16, "ooap_job, OOAP_POLL");
    Check (ooap_job (0, OOAP_POLL, &R) == E_NOJOB, "OOAP_POLL with nothing to poll: E_NOJOB");
    Job (Rec[0], VADD, H, 0, 16, 32);           /* D = A + B */
    Job (Rec[1], VSUB, H, 32, 16, 48);          /* then that less B, A again */
    In.handle = H;
    In.buf = C;
    In.offset = 0;
    In.length = 64;                             /* A's place written with C first */
    Out.handle = H;
    Out.buf = Got;
    Out.offset = 128;
    Out.length = 128;                           /* D and the second's answer, read after */
    {
        static unsigned long Both[32];

        Out.buf = Both;
        Check (ooap_batch (Rec, 2, &In, &Out, OOAP_WAIT, &R) == 0 && R.status == 0 && R.index == 1 &&
               Same (Both, Sum2) && Same (Both + 16, C), "ooap_batch: a write, two jobs, a read");
    }
    Check (ooap_free (H) == 0, "ooap_free");
    Check (ooap_close () == 0, "ooap_close");
    printf ("apdir: %u failed\n", Failed);
    return Failed ? 1 : 0;
}
