/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc (oocc#294): <ooap.h>'s jobs and direct mode, OODOS 2.18's group $15
** interface 2 (the Programmer's Guide, chapter 3, $1503-$150D, and chapter
** 7, "The OO-AP's jobs and direct mode"), for the program holding the card.
** Each call fills OODOS's block (its layout the guide's, with the 4-byte
** pointers of the large model -t oodos builds in) and makes the call under
** the card's lock, __ooap_mtx, as ooap.c's scalar calls do. ooap_ask() is
** the direct path: one question on the card's direct registers, its writes in
** the order and width the host contract (0.4, "The direct mode") asks, under
** the same lock, so no other thread's question comes between its writes and
** its reads (the OO-AP design, section 2, "Threads"). A module of its own, so a
** program that only does arithmetic doesn't link it.
*/

#include <string.h>
#include <oodos.h>

#define OOAP 0                          /* the register block's offsets, from ooap's header */
#include <ooap.h>

/* Group $15's interface 2 (OODOS 2.18's os.h) */
#define FN_ALLOC        0x1503u
#define FN_FREE         0x1504u
#define FN_WRITE        0x1505u
#define FN_READ         0x1506u
#define FN_UCLOAD       0x1507u
#define FN_UCFLOAD      0x1508u
#define FN_JOB          0x1509u
#define FN_BATCH        0x150Au
#define FN_FLOAD        0x150Bu
#define FN_PROG         0x150Cu
#define FN_DIRECT       0x150Du

#define APU_EMPTY       0x0001u         /* ap_ucload's: no file, the overlay bank emptied */
#define APPF_FREE       0x0001u         /* ap_prog's: free, not define */
#define BATCH_MAX       16u

/* OODOS's blocks */
struct alloc_b {                        /* AP_ALLOC: 8 */
    unsigned            len;
    unsigned long       bytes;
    unsigned            flags;
};
struct xfer_b {                         /* AP_WRITE, AP_READ, and a batch's in and out: 16 */
    unsigned            len, handle;
    void*               buf;
    unsigned long       offset, length;
};
struct ucload_b {                       /* AP_UCLOAD, AP_UCFLOAD: 16 */
    unsigned            len, flags;
    unsigned long       data;           /* the .MC file's address, or AP_UCFLOAD's file handle */
    unsigned long       length;
    unsigned char       status, reason;
    unsigned            res;
};
struct job_b {                          /* AP_JOB: 60 */
    unsigned            len, flags;
    unsigned            status, done, first, index;
    unsigned            res[2];
    unsigned char       rec[OOAP_J_LEN];
};
struct batch_b {                        /* AP_BATCH: 52 */
    unsigned            len, flags;
    unsigned            status, done, first, index;
    unsigned            n, res;
    const void*         recs;
    struct xfer_b       in, out;
};
struct fload_b {                        /* AP_FLOAD: 16 */
    unsigned            len, handle, file, flags;
    unsigned long       offset, length;
};
struct prog_b {                         /* AP_PROG: 14 */
    unsigned            len, flags;
    unsigned            prog;
    const void*         rec;
    unsigned            reclen, status;
};

/* ooap.c's: the card's registers (0 while the program doesn't hold it), and
** whether ooap_direct() gave it the direct ones (cleared by ooap_close())
*/
extern volatile unsigned char* __ooap_regs;
extern unsigned char __ooap_direct;

#define LOCK()          ooap_lock ()
#define UNLOCK()        ooap_unlock ()

/* The call, locked: OODOS's error, and A into *A if A isn't 0 */
static unsigned Call (unsigned Fn, const void* B, unsigned* A)
{
    unsigned E;

    LOCK ();
    E = oodos_callp (Fn, B);
    if (E == 0 && A) {
        *A = oodos_a;
    }
    UNLOCK ();
    return E;
}

/* A C descriptor's OODOS file handle (open.c: the handle plus 2), 0 for none */
static unsigned File (int Fd)
{
    return Fd > 2 ? (unsigned) (Fd - 2) : 0;
}



unsigned ooap_alloc (unsigned long Bytes, unsigned* Handle)
{
    struct alloc_b B;

    B.len = sizeof (B);
    B.bytes = Bytes;
    B.flags = 0;
    return Call (FN_ALLOC, &B, Handle);
}



unsigned ooap_free (unsigned Handle)
{
    unsigned E;

    LOCK ();
    E = oodos_call (FN_FREE, Handle);
    UNLOCK ();
    return E;
}



static unsigned Xfer (unsigned Fn, unsigned Handle, unsigned long Offset, void* Buf, unsigned long Length)
{
    struct xfer_b B;

    B.len = sizeof (B);
    B.handle = Handle;
    B.buf = Buf;
    B.offset = Offset;
    B.length = Length;
    return Call (Fn, &B, 0);
}

unsigned ooap_write (unsigned Handle, unsigned long Offset, const void* Buf, unsigned long Length)
{
    return Xfer (FN_WRITE, Handle, Offset, (void*) Buf, Length);
}

unsigned ooap_read (unsigned Handle, unsigned long Offset, void* Buf, unsigned long Length)
{
    return Xfer (FN_READ, Handle, Offset, Buf, Length);
}



unsigned ooap_fload (unsigned Handle, unsigned long Offset, int Fd, unsigned long* Length)
{
    struct fload_b B;
    unsigned E;

    B.len = sizeof (B);
    B.handle = Handle;
    B.file = File (Fd);
    B.flags = 0;
    B.offset = Offset;
    B.length = Length ? *Length : 0;
    E = Call (FN_FLOAD, &B, 0);
    if (E == 0 && Length) {
        *Length = B.length;
    }
    return E;
}



static unsigned Ucload (unsigned Fn, unsigned long Data, unsigned Flags, unsigned long Length, unsigned* Why)
{
    struct ucload_b B;
    unsigned E;

    B.len = sizeof (B);
    B.flags = Flags;
    B.data = Data;
    B.length = Length;
    B.status = 0;
    B.reason = 0;
    B.res = 0;
    E = Call (Fn, &B, 0);
    if (Why) {
        *Why = B.status | ((unsigned) B.reason << 8);
    }
    return E;
}

unsigned ooap_ucload (const void* Mc, unsigned long Length, unsigned* Why)
{
    return Mc ? Ucload (FN_UCLOAD, (unsigned long) Mc, 0, Length, Why) : Ucload (FN_UCLOAD, 0, APU_EMPTY, 0, Why);
}

unsigned ooap_ucfload (int Fd, unsigned long Length, unsigned* Why)
{
    return Ucload (FN_UCFLOAD, File (Fd), 0, Length, Why);
}



/* A job's or a batch's results: A 1 with OOAP_POLL while it runs */
static unsigned Results (unsigned E, unsigned A, const unsigned* Out, struct ooap_result* R)
{
    if (R) {
        R->running = E == 0 && A == 1;
        if (E == 0 && !R->running) {
            R->status = Out[0];
            R->done = Out[1];
            R->first = Out[2];
            R->index = Out[3];
        }
    }
    return E;
}

unsigned ooap_job (const void* Rec, unsigned Flags, struct ooap_result* R)
{
    struct job_b B;
    unsigned A = 0;

    memset (&B, 0, sizeof (B));
    B.len = sizeof (B);
    B.flags = Flags;
    if (Rec) {
        memcpy (B.rec, Rec, OOAP_J_LEN);
    }
    return Results (Call (FN_JOB, &B, &A), A, &B.status, R);
}

static void Side (struct xfer_b* B, const struct ooap_xfer* X)
{
    if (X && X->handle) {
        B->len = sizeof (*B);
        B->handle = X->handle;
        B->buf = X->buf;
        B->offset = X->offset;
        B->length = X->length;
    }
}

unsigned ooap_batch (const void* Recs, unsigned N, const struct ooap_xfer* In, const struct ooap_xfer* Out,
                     unsigned Flags, struct ooap_result* R)
{
    struct batch_b B;
    unsigned A = 0;

    memset (&B, 0, sizeof (B));
    B.len = sizeof (B);
    B.flags = Flags;
    B.n = N;
    B.recs = Recs;
    Side (&B.in, In);
    Side (&B.out, Out);
    return Results (Call (FN_BATCH, &B, &A), A, &B.status, R);
}



static unsigned Prog (unsigned Flags, unsigned P, const void* Def, unsigned Length, unsigned* Status)
{
    struct prog_b B;
    unsigned E;

    B.len = sizeof (B);
    B.flags = Flags;
    B.prog = P;
    B.rec = Def;
    B.reclen = Length;
    B.status = 0;
    E = Call (FN_PROG, &B, 0);
    if (Status) {
        *Status = B.status;
    }
    return E;
}

unsigned ooap_prog (const void* Def, unsigned Length, unsigned* Status)
{
    return Prog (0, 0, Def, Length, Status);
}

unsigned ooap_progfree (unsigned P)
{
    return Prog (APPF_FREE, P, 0, 0, 0);
}



unsigned ooap_direct (volatile unsigned char** Regs)
{
    unsigned E;

    LOCK ();
    E = oodos_call (FN_DIRECT, 0);
    if (E == 0) {
        __ooap_direct = 1;
    }
    if (Regs) {
        *Regs = E ? 0 : (volatile unsigned char*) (((unsigned long) oodos_x << 16) | oodos_a);
    }
    UNLOCK ();
    return E;
}



/* The direct path: one question. A 16-bit store to the card is its two bytes,
** the lower first (a pointer's byte, then its register; DIN's next two bytes)
*/
#define W16(Off, V)     (*(volatile unsigned*) (R + (Off)) = (V))

static void Ask (volatile unsigned char* R, struct ooap_ask* Q)
{
    const unsigned char* In = (const unsigned char*) Q->in;
    unsigned char* Out = (unsigned char*) Q->out;
    unsigned I;
    unsigned N;

    if (Q->vl) {
        R[OOAP_VL] = Q->vl;
    }
    if (Q->inlen) {
        W16 (OOAP_DWPTR, (unsigned) Q->vin << 8);       /* the register's byte 0 */
        for (I = 0; I + 1 < Q->inlen; I += 2) {
            W16 (OOAP_DIN, In[I] | ((unsigned) In[I + 1] << 8));
        }
        if (I < Q->inlen) {
            R[OOAP_DIN] = In[I];                        /* an odd last byte, alone */
        }
    }
    if (Q->prog) {
        R[OOAP_DRUN] = Q->prog;
    } else if (Q->op[OOAP_DOP_OP]) {
        R[OOAP_DOP + OOAP_DOP_OP] = Q->op[OOAP_DOP_OP];
        R[OOAP_DOP + OOAP_DOP_MODE] = Q->op[OOAP_DOP_MODE];
        R[OOAP_DOP + OOAP_DOP_REGS] = Q->op[OOAP_DOP_REGS];
        R[OOAP_DOP + OOAP_DOP_SRC2] = Q->op[OOAP_DOP_SRC2];     /* last: it issues the instruction */
    }
    while (R[OOAP_DSTAT] & OOAP_DS_BUSY) {
    }
    Q->stat = R[OOAP_DSTAT];
    Q->err = R[OOAP_DERR];
    Q->elem = R[OOAP_DELEM] | ((unsigned) R[OOAP_DELEM + 1] << 8);
    Q->step = R[OOAP_DPSTEP];
    for (I = 0; I < Q->outlen; I += 16) {               /* DWIN's 16 bytes at a time, DRPTR moved */
        W16 (OOAP_DRPTR, ((unsigned) Q->vout << 8) | I);
        N = Q->outlen - I < 16 ? Q->outlen - I : 16;
        memcpy (Out + I, (const unsigned char*) (R + OOAP_DWIN), N);
    }
}

unsigned ooap_ask (struct ooap_ask* Q)
{
    unsigned E = 0;

    if (Q->inlen > OOAP_VREG_SIZE || Q->outlen > OOAP_VREG_SIZE || Q->vin >= OOAP_VREGS ||
        Q->vout >= OOAP_VREGS || Q->prog > OOAP_PROG_MAX) {
        return E_BADARG;
    }
    LOCK ();
    if (__ooap_regs && __ooap_direct) {
        Ask (__ooap_regs, Q);
    } else {
        E = E_NOTFOUND;
    }
    UNLOCK ();
    return E;
}
