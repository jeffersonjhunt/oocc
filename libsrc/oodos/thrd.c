/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#254: C11's threads, conditions, call_once and thread-specific storage
** (<threads.h>) over OODOS 2.17's threads (TH_START to TH_WAKE): the oocs
** wiki's "OODOS threads and OOGS jobs", section 6. The mutexes are mtx.c's.
**
** A thread starts at Entry, which calls the C11 start function, runs its tss_
** destructors, frees its tss_ block and returns the start's int, which TH_JOIN
** gives as its exit code. Its stack is THRD_STACK bytes (bank 0's pool);
** TH_START clears its direct page, and so its errno, its results and its
** library state (spec/abi-65816.md section 5).
*/

#include <stdlib.h>
#include <string.h>
#include <threads.h>
#include <oodos.h>
#include "oodos_lib.h"

/* A thread's stack: printf and the library's deepest paths with room left */
#define THRD_STACK      2048u

struct Start {
    thrd_start_t        Func;
    void*               Arg;
};

static void TssEnd (void);

static int Entry (void* P)
{
    struct Start S = *(struct Start*) P;
    int Res;

    free (P);
    Res = S.Func (S.Arg);
    TssEnd ();
    return Res;
}

/* ---- threads ---- */

int thrd_create (thrd_t* thr, thrd_start_t func, void* arg)
{
    struct oodos_th_start B;
    struct Start* S;
    unsigned E;

    /* before TH_START: the library's locks from now on (RT-14), and only here,
    ** so a program that starts no thread links none of their code
    */
    if (!__thrd_live) {
        __thrd_lock = mtx_lock;
        __thrd_unlock = mtx_unlock;
        __thrd_arm ();          /* every lock point's RTL a JML to the lock (oocc#264) */
        __thrd_live = 1;
    }
    S = malloc (sizeof (*S));
    if (S == 0) {
        return thrd_nomem;
    }
    S->Func = func;
    S->Arg = arg;
    B.len = sizeof (B);
    B.flags = 0;
    B.entry = (unsigned long) Entry;
    B.arg = S;
    B.stack = THRD_STACK;
    B.dp = 0;
    E = oodos_callp (TH_START, &B);
    if (E != 0) {
        free (S);
        return E == E_NOMEM ? thrd_nomem : thrd_error;
    }
    *thr = oodos_a;
    return thrd_success;
}

int thrd_equal (thrd_t thr0, thrd_t thr1)
{
    return thr0 == thr1;
}

int thrd_join (thrd_t thr, int* res)
{
    if (oodos_call (TH_JOIN, thr) != 0) {
        return thrd_error;
    }
    if (res) {
        *res = (int) oodos_a;
    }
    return thrd_success;
}

int thrd_detach (thrd_t thr)
{
    return oodos_call (TH_JOIN, thr | ((unsigned long) TJF_DETACH << 16)) ? thrd_error : thrd_success;
}

void thrd_exit (int res)
{
    TssEnd ();
    if (__thrd_dp () != __oodos_maind) {
        oodos_call (TH_EXIT, (unsigned) res);
    }
    /* The main thread (C11 7.26.5.5): once no other thread is alive, the
    ** program ends as by exit (EXIT_SUCCESS). TH_JOIN 0 collects only detached
    ** threads, so a worker blocked in thrd_join of another still gets its code
    ** (RT2-2).
    */
    oodos_call (TH_JOIN, 0);
    exit (EXIT_SUCCESS);
}

/* The duration on TM_MS's count, clamped as a deadline is (__th_deadline's
** MS_MAX), slept in TM_SLEEP's pieces of at most 0xFFFF ms until the count
** reaches its end; a duration beyond the clamp sleeps the rest again (R258-3)
*/
int thrd_sleep (const struct timespec* duration, struct timespec* remaining)
{
    unsigned long Sec;
    unsigned long Ms;
    unsigned long End;
    long Left;

    if (duration->tv_nsec < 0 || duration->tv_nsec >= 1000000000L) {    /* tv_sec is unsigned (time_t) */
        return -2;
    }
    Sec = (unsigned long) duration->tv_sec;
    do {
        if (Sec >= 0x7FFFFFFFUL / 1000UL) {
            Ms = (0x7FFFFFFFUL / 1000UL) * 1000UL;
            Sec -= 0x7FFFFFFFUL / 1000UL;
        } else {
            Ms = Sec * 1000UL + (unsigned long) ((duration->tv_nsec + 999999L) / 1000000L);
            Sec = 0;
        }
        End = __tm_ms () + Ms;
        while ((Left = (long) (End - __tm_ms ())) > 0) {
            oodos_call (TM_SLEEP, Left > 0xFFFFL ? 0xFFFFu : (unsigned) Left);
        }
    } while (Sec != 0);
    if (remaining) {            /* no signal cuts a sleep short on OODOS */
        remaining->tv_sec = 0;
        remaining->tv_nsec = 0;
    }
    return 0;
}

void thrd_yield (void)
{
    oodos_call (PROC_YIELD, 0);
}

/* ---- conditions ---- */

int cnd_init (cnd_t* cond)
{
    memset (cond, 0, sizeof (*cond));
    return thrd_success;
}

void cnd_destroy (cnd_t* cond)
{
    (void) cond;
}

/* A wait on the condition: woken, or its sequence changed, is thrd_success (a
** spurious wake, as C11 allows, when nothing was signalled); with a deadline,
** thrd_timedout only once it has passed by TM_MS's count, not when one
** TH_WAIT's milliseconds (at most 0xFFFF) run out (R258-1); a clamped deadline
** is read again when it comes due (R258-3)
*/
static int Wait (cnd_t* cond, mtx_t* mtx, const struct timespec* ts)
{
    struct oodos_th_wait W;
    unsigned long End = 0;
    unsigned D = 0;
    unsigned Seq;
    long Left;
    int Rc = thrd_success;

    if (ts && (D = __th_deadline (ts, &End)) == 0) {
        return thrd_timedout;
    }
    __th_lock (&cond->lock);
    ++cond->waiters;
    Seq = cond->seq;
    __th_unlock (&cond->lock);
    mtx_unlock (mtx);
    W.len = sizeof (W);
    W.flags = 0;
    W.addr = &cond->seq;
    W.value = Seq;
    for (;;) {
        W.ms = 0;
        if (ts) {
            Left = (long) (End - __tm_ms ());
            if (Left <= 0) {
                if (D == 2 && (D = __th_deadline (ts, &End)) != 0) {
                    continue;
                }
                Rc = thrd_timedout;
                break;
            }
            W.ms = Left > 0xFFFFL ? 0xFFFFu : (unsigned) Left;
        }
        /* A torn read of the word only makes a mismatch: a spurious wake */
        if (oodos_callp (TH_WAIT, &W) != 0) {
            oodos_call (PROC_YIELD, 0);
            break;
        }
        if (oodos_a != TWH_TIME) {
            break;
        }
    }
    __th_lock (&cond->lock);
    --cond->waiters;
    __th_unlock (&cond->lock);
    mtx_lock (mtx);
    return Rc;
}

int cnd_wait (cnd_t* cond, mtx_t* mtx)
{
    return Wait (cond, mtx, 0);
}

int cnd_timedwait (cnd_t* cond, mtx_t* mtx, const struct timespec* ts)
{
    return Wait (cond, mtx, ts);
}

static int Raise (cnd_t* cond, unsigned long Count)
{
    unsigned char Any;

    __th_lock (&cond->lock);
    ++cond->seq;
    Any = cond->waiters;
    __th_unlock (&cond->lock);
    if (Any) {
        oodos_call (TH_WAKE, (unsigned long) &cond->seq | (Count << 24));
    }
    return thrd_success;
}

int cnd_signal (cnd_t* cond)
{
    return Raise (cond, 1);
}

int cnd_broadcast (cnd_t* cond)
{
    return Raise (cond, 0);
}

/* ---- call_once: bit 7 claimed (TSB), bit 0 done ---- */

void call_once (once_flag* flag, void (*func) (void))
{
    struct oodos_th_wait W;

    if (flag->state & 1) {
        return;
    }
    if (!__th_tsb (&flag->state, 0x80)) {
        func ();
        __th_tsb (&flag->state, 1);
        oodos_call (TH_WAKE, (unsigned long) &flag->state);    /* all of them */
        return;
    }
    W.len = sizeof (W);
    W.flags = TWF_BYTE;
    W.addr = &flag->state;
    W.value = 0x80;
    W.ms = 0;
    while (!(flag->state & 1)) {
        if (oodos_callp (TH_WAIT, &W) != 0) {
            oodos_call (PROC_YIELD, 0);
        }
    }
}

/* ---- thread-specific storage ----
** TSS_KEYS keys. Each key's slot has a generation, raised at each tss_create;
** a thread's block (D+$32, malloc'd at its first tss_set) keeps each value
** with the generation it was set under, so a value set under a deleted key
** reads NULL once the slot is used again (RT2-7).
*/

struct Key {
    tss_dtor_t          Dtor;
    unsigned            Gen;
    unsigned char       Used;
};
struct Val {
    void*               Val;
    unsigned            Gen;
};

static struct Key Keys[TSS_KEYS];
static mtx_t KeysLock;

int tss_create (tss_t* key, tss_dtor_t dtor)
{
    unsigned K;

    mtx_lock (&KeysLock);
    for (K = 0; K < TSS_KEYS; ++K) {
        if (!Keys[K].Used) {
            Keys[K].Used = 1;
            Keys[K].Dtor = dtor;
            ++Keys[K].Gen;
            mtx_unlock (&KeysLock);
            *key = K;
            return thrd_success;
        }
    }
    mtx_unlock (&KeysLock);
    return thrd_error;
}

void tss_delete (tss_t key)
{
    if (key < TSS_KEYS) {
        mtx_lock (&KeysLock);
        Keys[key].Used = 0;     /* no destructor runs (C11) */
        mtx_unlock (&KeysLock);
    }
}

void* tss_get (tss_t key)
{
    struct Val* B = __tss_block ();

    if (B == 0 || key >= TSS_KEYS || !Keys[key].Used || B[key].Gen != Keys[key].Gen) {
        return 0;
    }
    return B[key].Val;
}

int tss_set (tss_t key, void* val)
{
    struct Val* B = __tss_block ();

    if (key >= TSS_KEYS || !Keys[key].Used) {
        return thrd_error;
    }
    if (B == 0) {
        B = calloc (TSS_KEYS, sizeof (*B));
        if (B == 0) {
            return thrd_nomem;
        }
        __tss_setblock (B);
    }
    B[key].Val = val;
    B[key].Gen = Keys[key].Gen;
    return thrd_success;
}

/* At a thread's return or thrd_exit: the destructors, TSS_DTOR_ITERATIONS
** rounds at most, then the block freed
*/
static void TssEnd (void)
{
    struct Val* B = __tss_block ();
    unsigned Round;
    unsigned K;
    unsigned Any;
    void* V;

    if (B == 0) {
        return;
    }
    for (Round = 0; Round < TSS_DTOR_ITERATIONS; ++Round) {
        Any = 0;
        for (K = 0; K < TSS_KEYS; ++K) {
            if (Keys[K].Used && Keys[K].Dtor && B[K].Gen == Keys[K].Gen && B[K].Val != 0) {
                V = B[K].Val;
                B[K].Val = 0;
                Keys[K].Dtor (V);
                Any = 1;
            }
        }
        if (!Any) {
            break;
        }
    }
    __tss_setblock (0);
    free (B);
}
