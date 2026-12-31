/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc (oocc issue 140): the OO-AP, the OO-2's math card, from C under OODOS
** 2.x, for programs built with cl65 -t oodos (doc/oodos.md, "The OO-AP").
** OODOS's group $15 gives the card to one program at a time; while it holds
** it, this library drives the card's scalar registers itself, one command an
** operation, with no system call per operation and no float from the
** compiler.
**
** A value is a uint32_t holding a number's bits in the library's format:
** IEEE single (OOAP_FMT_IEEE32, little-endian, as a float's bits) unless
** ooap_format() chose another 4-byte format. The card takes it in C's mode,
** nearest-even rounding with every result rounded to 24 bits (CONTROL's ROUND
** and SINGLE). IEEE single is the card's storage format, not IEEE arithmetic:
** no infinities, NaNs or denormals; a result past the card's range saturates
** to the largest value with OVF, and one below it flushes to 0 with UNF.
**
** The card's names (OOAP_FMT_*, OOAP_EC_*, OOAP_C_*) are ooap's own header's,
** include/ooap/ooap.h, vendored from ooap at util/run816/ooap.pin.
*/

#ifndef _OOAP_H
#define _OOAP_H

#include <stdint.h>
#include <ooap/ooap.h>

/* Taking the card and giving it back */
unsigned ooap_open (void);
/* Take the card, cleared, in C's mode, the library's format IEEE single: 0,
** or OODOS's error: E_NODEV (no OO-AP fitted, or one OODOS doesn't drive),
** E_BUSY (another program holds it, or this one already does), E_IO (the card
** failed OODOS's check), E_NOFUNC (an OODOS without group $15)
*/

void ooap_require (void);
/* ooap_open(), or for a program that can't go on without the card, its
** message on stderr and exit(EXIT_FAILURE): "OO-AP in use" for E_BUSY, "OO-AP
** required" for any other failure
*/

unsigned ooap_close (void);
/* Give the card back, reset and cleared: 0, or OODOS's error (E_NOTFOUND: no
** one holds it; E_BUSY: another program does). A program that ends holding
** it gives it back as it ends, however it ends.
*/

unsigned ooap_format (unsigned fmt);
/* The library's format for its values from now on: OOAP_FMT_IEEE32 (the
** default), OOAP_FMT_MBF32 (GW-BASIC's single), OOAP_FMT_INT32 or
** OOAP_FMT_FIXED (16.16): 0, or E_BADARG for any other, the format kept
*/

/* What the last operation said: its ERRCODE, the command's bits ORed with
** those of the store of its result (OOAP_EC_OVF, _UNF, _DZ, _OPERR, ...), as
** ooap's test vectors give them. For a two-operand operation (add, subtract,
** multiply, divide, compare, atan2) the load of the first operand isn't in
** it: an IEEE infinity or NaN as the first operand loads as the largest value
** or 0 without OPERR, where as the second it sets OPERR. A conversion's,
** ooap_fromlong's, ooap_tolong's and ooap_ftoa's load is the operation, and in
** it.
*/
extern unsigned char ooap_errcode;

/* Arithmetic */
uint32_t ooap_add (uint32_t a, uint32_t b);     /* a + b */
uint32_t ooap_sub (uint32_t a, uint32_t b);     /* a - b */
uint32_t ooap_mul (uint32_t a, uint32_t b);     /* a * b */
uint32_t ooap_div (uint32_t a, uint32_t b);     /* a / b; b 0: DZ, and the largest value of a's sign */
int ooap_cmp (uint32_t a, uint32_t b);          /* -1, 0 or 1 as a is less than, equal to or greater than b */
uint32_t ooap_sqrt (uint32_t x);                /* x < 0: OPERR, and 0 */
uint32_t ooap_floor (uint32_t x);
uint32_t ooap_trunc (uint32_t x);               /* toward 0 */

/* The transcendentals: within 1 ulp of the true value (tan within 2 where
** |cos x| < 2^-8), the same bits on every OO-AP
*/
uint32_t ooap_sin (uint32_t x);
uint32_t ooap_cos (uint32_t x);
uint32_t ooap_tan (uint32_t x);
uint32_t ooap_atan (uint32_t x);
uint32_t ooap_atan2 (uint32_t y, uint32_t x, uint32_t* r);
/* atan2(y, x), and in *r (if r isn't 0) the magnitude, sqrt(x*x + y*y) */
uint32_t ooap_exp (uint32_t x);
uint32_t ooap_log (uint32_t x);                 /* the natural log; x <= 0: OPERR */

/* Conversions */
void ooap_convert (void* to, unsigned tofmt, const void* from, unsigned fromfmt);
/* The number at from, in fromfmt, into to, in tofmt: any of the card's
** formats (OOAP_FMT_MBF40 ... OOAP_FMT_MBF64), each its own size (1 to 8
** bytes). Rounded by the mode to 24 bits; an integer or FIXED result
** truncated toward 0 and saturated, with OPERR, when out of range
*/
uint32_t ooap_fromlong (long n);                /* n as a value */
long ooap_tolong (uint32_t x);                  /* x truncated toward 0, saturated with OPERR */

/* Text, as GW-BASIC's STR$ and VAL read and write a single */
void ooap_ftoa (uint32_t x, char* text);
/* x's digits into text, NUL-terminated: 32 bytes at most, the NUL included */
uint32_t ooap_atof (const char* text);
/* The number text starts with (its first 31 characters at most), as VAL
** reads it: 0 if none
*/

/* (oocc#294) The card's jobs and its direct mode, OODOS 2.18's group $15
** interface 2 (AP_ALLOC to AP_DIRECT; the Programmer's Guide, chapter 7, "The
** OO-AP's jobs and direct mode"), for the program holding the card. Each
** returns 0, or OODOS's error: E_NOTFOUND if no one holds the card, E_BUSY if
** another program does, E_NOFUNC on an OODOS before 2.18, and each call's own.
** A handle is OODOS's name for a block of the card's vector memory, 1-255,
** the card's own number for it, as a JOB record names it. The card's records
** and statuses (the JOB record, PROG_DEF's arguments, OOAP_E_*) are ooap's
** host contract's, as <ooap/ooap.h> names them. Every call takes the card's
** lock, as the scalar calls do (doc/guide/threads.md). The errors are
** <oodos.h>'s, E_NOJOB (OODOS 2.18) among them.
*/

/* Vector memory */
unsigned ooap_alloc (unsigned long bytes, unsigned* handle);
/* A handle of bytes (1 on, rounded up to the card's slot, OOAP_SLOT), zeroed,
** into *handle: 0, or E_BADARG, E_FULL (255 held already), E_NOMEM
*/
unsigned ooap_free (unsigned handle);
/* E_BUSY: a direct-mode program names it (free the program first) */
unsigned ooap_write (unsigned handle, unsigned long offset, const void* buf, unsigned long length);
unsigned ooap_read (unsigned handle, unsigned long offset, void* buf, unsigned long length);
/* length bytes (1 on) between buf and the handle from its byte offset, by
** DMA: 0, or E_BADARG (not the holder's handle, 0 bytes, or past its end),
** E_IO
*/
unsigned ooap_fload (unsigned handle, unsigned long offset, int fd, unsigned long* length);
/* *length bytes (0: to the file's end) from the open file fd (open()'s, or a
** stream's fileno() before it has read), from its position, straight into the
** handle from offset: 0 and in *length the bytes loaded, or the error
*/

/* An overlay of the card's microcode (a .MC file): its operations, $80 on.
** A refusal (E_BADARG, a damaged file's E_DATA ...) puts the card's status in
** *why's low byte and its reason (OOAP_UR_*) in the high one, if why isn't 0
*/
unsigned ooap_ucload (const void* mc, unsigned long length, unsigned* why);
/* From memory: the .MC file at mc, length bytes; mc 0: the overlay bank emptied */
unsigned ooap_ucfload (int fd, unsigned long length, unsigned* why);
/* From the open file fd, from its position: length bytes, 0 to its end. It
** may be one inside the program's own bundle, NAME.APP/OVERLAY.MC
*/

/* Jobs: a JOB record of OOAP_J_LEN (44) bytes, as the host contract has it,
** its handles the holder's
*/
#define OOAP_WAIT       0x0000u         /* the job's flags: back when it is done */
#define OOAP_NOWAIT     0x0001u         /* back once it is sent: OOAP_POLL for its results */
#define OOAP_POLL       0x0002u         /* send nothing: the results of the job or batch sent with OOAP_NOWAIT */
struct ooap_result {
    unsigned            status;         /* the card's: 0, an exception (OOAP_E_OVF ...) or a refusal */
    unsigned            done;           /* the elements done */
    unsigned            first;          /* the first exception's element, OOAP_JR_NONE for none */
    unsigned            index;          /* a batch's record they are from, 0 on */
    unsigned            running;        /* OOAP_POLL: 1 while it still runs (and nothing else filled), else 0 */
};
unsigned ooap_job (const void* rec, unsigned flags, struct ooap_result* r);
/* One job (rec 0 with OOAP_POLL), its results into *r (if r isn't 0): 0, or
** E_BADARG, E_NOJOB (OOAP_POLL with nothing sent), E_IO (no reply). A job the
** card refuses isn't an error: r->status says why
*/
struct ooap_xfer {
    unsigned            handle;         /* 0: none */
    void*               buf;
    unsigned long       offset, length; /* in the handle, in bytes */
};
unsigned ooap_batch (const void* recs, unsigned n, const struct ooap_xfer* in, const struct ooap_xfer* out,
                     unsigned flags, struct ooap_result* r);
/* n records (1-16) in order, in written into the card before them and out
** read after the last (either 0, or its handle 0: none): as ooap_job
*/

/* Direct-mode programs (PROG_DEF), and the direct registers */
unsigned ooap_prog (const void* def, unsigned length, unsigned* status);
/* Define a program: PROG_DEF's arguments, length bytes (4-252): 0, or
** E_BADARG, the card's status in *status (if status isn't 0)
*/
unsigned ooap_progfree (unsigned prog);
/* Free program prog, 1-31, or 0 for all */
unsigned ooap_direct (volatile unsigned char** regs);
/* The direct registers the program's until ooap_close(): 0, and in *regs (if
** regs isn't 0) the card's registers, as the scalar calls reach them, for
** assembly of the program's own that drives them (doc/oodos.md); or the error
*/

/* One question on the direct registers, under the card's lock: VL set (if
** vl isn't 0); inlen bytes (0-64) from in written through DIN into register
** vin from its byte 0, DWPTR first, each 2 bytes one 16-bit store; then DRUN
** of prog (1-31), or if prog is 0 the DOP instruction op, its last byte
** written last, which issues it (op[0] 0: neither, for an AUTO program DIN
** started); DSTAT read until BUSY clears; then outlen bytes (0-64) of register
** vout from its byte 0 read through DWIN into out. The card's answer is put in
** stat, err, elem and step: DSTAT, DERR (0, or the card's status: an
** exception or a refusal), DELEM and DPSTEP
*/
struct ooap_ask {
    unsigned char       vl;             /* VL, 1-64 lanes; 0 leaves it */
    unsigned char       vin;            /* DIN's register, V0-V15 */
    unsigned            inlen;
    const void*         in;
    unsigned char       op[OOAP_DOP_LEN];   /* OOAP_DOP_OP, _MODE, _REGS and _SRC2's bytes */
    unsigned char       prog;
    unsigned char       vout;           /* the answer's register */
    unsigned            outlen;
    void*               out;
    unsigned char       stat, err;      /* out: DSTAT and DERR */
    unsigned            elem;           /* out: DELEM */
    unsigned char       step;           /* out: DPSTEP */
};
unsigned ooap_ask (struct ooap_ask* q);
/* 0 and the answer in *q, or E_NOTFOUND (the program hasn't the direct
** registers: ooap_direct() first), E_BADARG (inlen or outlen past 64, a
** register past 15, prog past 31)
*/

/* The card's lock (recursive), which every call above takes: a program's
** own code that drives the card's registers takes it around each question,
** so no other thread's call comes between (doc/guide/threads.md)
*/
void ooap_lock (void);
void ooap_unlock (void);

#endif
