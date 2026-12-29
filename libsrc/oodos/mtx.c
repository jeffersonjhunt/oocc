/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#254: C11's mutexes (<threads.h>) for OODOS 2.17's programs, and the
** lock and the waits under them, which the library's own locks use too (its
** lock points: _OOCLIB_LOCK). The oocs wiki's "OODOS threads and OOGS jobs",
** sections 4 and 6.
**
** A lock is its byte (mtx_t's state, OODOS's struct th_lock): bit 0 held, bit
** 1 a thread may wait. Taken by the locked TSB of bit 0 (thlock.s); if it was
** held, the waiting bit is set and the take tried again, and if that fails the
** thread sleeps in TH_WAIT while the byte is 3 (held, waiting), and tries again
** after each wake. Dropped by TRB of bit 0; if the waiting bit was set, it is
** cleared and one sleeper woken (TH_WAKE of 1), which sets it again before it
** tries, so the next drop wakes the next. No spinning: OODOS is called only to
** sleep and to wake (the owner's rule: OODOS's lock calls, not the library's
** own loops).
**
** A timed take (mtx_timedlock, cnd_timedwait) turns its TIME_UTC deadline into
** a point on TM_MS's millisecond count once, at the call, and gives each
** TH_WAIT what is left of it. A deadline before the clock's first year (2000)
** has passed whatever the time, and the clock isn't read for it; with no clock
** (E_NOTIME) any deadline counts as passed (RT2-6).
*/

#include <threads.h>
#include <oodos.h>
#include "oodos_lib.h"

/* ---- the lock ---- */

void __th_lock (volatile unsigned char* b)
{
    struct oodos_th_wait W;

    if (!__th_tsb (b, 1)) {
        return;
    }
    for (;;) {
        __th_tsb (b, 2);
        if (!__th_tsb (b, 1)) {
            return;
        }
        W.len = sizeof (W);
        W.flags = TWF_BYTE;
        W.addr = b;
        W.value = 3;
        W.ms = 0;
        if (oodos_callp (TH_WAIT, &W) != 0) {
            oodos_call (PROC_YIELD, 0);         /* a lock outside the program's memory: give way */
        }
    }
}

/* 1 taken, 0 the deadline (a TM_MS point) passed first */
unsigned __th_timedlock (volatile unsigned char* b, unsigned long End)
{
    struct oodos_th_wait W;
    long Left;

    if (!__th_tsb (b, 1)) {
        return 1;
    }
    for (;;) {
        __th_tsb (b, 2);
        if (!__th_tsb (b, 1)) {
            return 1;
        }
        Left = (long) (End - __tm_ms ());
        if (Left <= 0) {
            return 0;
        }
        W.len = sizeof (W);
        W.flags = TWF_BYTE;
        W.addr = b;
        W.value = 3;
        W.ms = Left > 0xFFFFL ? 0xFFFFu : (unsigned) Left;
        if (oodos_callp (TH_WAIT, &W) != 0) {
            oodos_call (PROC_YIELD, 0);
        }
    }
}

void __th_unlock (volatile unsigned char* b)
{
    __th_trb (b, 1);
    if (*b & 2) {
        __th_trb (b, 2);
        oodos_call (TH_WAKE, (unsigned long) b | (1UL << 24));
    }
}

unsigned long __tm_ms (void)
{
    oodos_call (TM_MS, 0);
    return ((unsigned long) oodos_x << 16) | oodos_a;
}

/* The most a deadline is put ahead of TM_MS's count, so End - now stays a
** positive long (R258-3): a deadline further off is clamped to it, and comes
** due early, when its caller reads the clock again (__th_deadline returns 2)
*/
#define MS_MAX  0x7FFFFFFFUL

/* The deadline ts (TIME_UTC) as a TM_MS point: 0 if it has passed (or there is
** no clock); else *End and 1, or 2 if *End is clamped to MS_MAX ahead, so that
** at *End the caller asks again
*/
unsigned __th_deadline (const struct timespec* ts, unsigned long* End)
{
    struct timespec Now;
    unsigned long Sec;
    long NSec;
    unsigned long Ms;

    if ((unsigned long) ts->tv_sec < 946684800UL) {     /* before 2000-01-01: past, the clock unread */
        return 0;
    }
    if (timespec_get (&Now, TIME_UTC) == 0) {           /* no clock */
        return 0;
    }
    if ((unsigned long) ts->tv_sec < (unsigned long) Now.tv_sec) {
        return 0;
    }
    Sec = (unsigned long) ts->tv_sec - (unsigned long) Now.tv_sec;
    NSec = ts->tv_nsec - Now.tv_nsec;
    if (NSec < 0) {
        if (Sec == 0) {
            return 0;
        }
        NSec += 1000000000L;
        --Sec;
    }
    if (Sec == 0 && NSec == 0) {
        return 0;
    }
    if (Sec >= MS_MAX / 1000UL) {
        *End = __tm_ms () + MS_MAX;
        return 2;
    }
    Ms = Sec * 1000UL + (unsigned long) ((NSec + 999999L) / 1000000L);
    *End = __tm_ms () + Ms;
    return 1;
}

/* ---- C11's mutexes ---- */

/* A recursive lock held by the caller: one more */
static int Again (mtx_t* mtx)
{
    if ((mtx->type & mtx_recursive) && (mtx->state & 1) && mtx->owner == thrd_current ()) {
        ++mtx->depth;
        return 1;
    }
    return 0;
}

static void Taken (mtx_t* mtx)
{
    if (mtx->type & mtx_recursive) {
        mtx->owner = thrd_current ();
        mtx->depth = 1;
    }
}

int mtx_lock (mtx_t* mtx)
{
    if (Again (mtx)) {
        return thrd_success;
    }
    __th_lock (&mtx->state);
    Taken (mtx);
    return thrd_success;
}

int mtx_trylock (mtx_t* mtx)
{
    if (Again (mtx)) {
        return thrd_success;
    }
    if (__th_tsb (&mtx->state, 1)) {
        return thrd_busy;
    }
    Taken (mtx);
    return thrd_success;
}

int mtx_timedlock (mtx_t* mtx, const struct timespec* ts)
{
    unsigned long End;
    unsigned D;

    if (Again (mtx)) {
        return thrd_success;
    }
    if (!__th_tsb (&mtx->state, 1)) {
        Taken (mtx);
        return thrd_success;
    }
    /* A clamped deadline (2) is read again when it comes due (R258-3) */
    for (D = __th_deadline (ts, &End); D != 0; D = D == 2 ? __th_deadline (ts, &End) : 0) {
        if (__th_timedlock (&mtx->state, End)) {
            Taken (mtx);
            return thrd_success;
        }
    }
    return thrd_timedout;
}

int mtx_unlock (mtx_t* mtx)
{
    if (mtx->type & mtx_recursive) {
        if (--mtx->depth != 0) {
            return thrd_success;
        }
        mtx->owner = 0;         /* before the drop: a new holder's owner is never the old one's */
    }
    __th_unlock (&mtx->state);
    return thrd_success;
}
