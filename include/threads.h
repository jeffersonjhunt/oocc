/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#254: C11's threads, <threads.h>, for OODOS 2.17's programs (cl65 -t oodos),
** over OODOS's threads (TH_START to TH_WAKE, group $04's interface 5; the oocs
** wiki's "OODOS threads and OOGS jobs", section 6). Every call is built: none is
** a stub. The guide's doc/guide/threads.md says how each maps onto OODOS, and
** what in the library is still one thread at a time.
**
** Not here: _Thread_local, which oocc's compiler doesn't have (use tss_), and
** POSIX threads, which aren't planned.
*/

#ifndef _THREADS_H
#define _THREADS_H

#ifndef __OODOS__
#error "<threads.h> is OODOS's (cl65 -t oodos): this target has no threads (__STDC_NO_THREADS__)"
#endif

#include <time.h>
#include "ooclib/_OOCLIB_internal.h"

#define TSS_DTOR_ITERATIONS     4
#define ONCE_FLAG_INIT          _OOCLIB_ONCE_FLAG_INIT

/* The thread's ID: OODOS's (the main thread's is the program's) */
typedef unsigned int            thrd_t;
typedef int                     (*thrd_start_t) (void*);
typedef _OOCLIB_mtx_t           mtx_t;
typedef _OOCLIB_cnd_t           cnd_t;
typedef _OOCLIB_once_flag       once_flag;
typedef _OOCLIB_tss_t           tss_t;
typedef void                    (*tss_dtor_t) (void*);

enum {
    mtx_plain           = 0,
    mtx_recursive       = 1,
    mtx_timed           = 2
};

enum {
    thrd_success        = 0,
    thrd_timedout       = 1,
    thrd_busy           = 2,
    thrd_nomem          = 3,
    thrd_error          = 4
};

/* Threads */
int thrd_create (thrd_t* thr, thrd_start_t func, void* arg);
thrd_t thrd_current (void);
int thrd_detach (thrd_t thr);
int thrd_equal (thrd_t thr0, thrd_t thr1);
_OOCLIB_Noreturn void thrd_exit (int res) _OOCLIB_NORETURN;
int thrd_join (thrd_t thr, int* res);
int thrd_sleep (const struct timespec* duration, struct timespec* remaining);
void thrd_yield (void);

/* Mutexes */
void mtx_destroy (mtx_t* mtx);
int mtx_init (mtx_t* mtx, int type);
int mtx_lock (mtx_t* mtx);
int mtx_timedlock (mtx_t* mtx, const struct timespec* ts);
int mtx_trylock (mtx_t* mtx);
int mtx_unlock (mtx_t* mtx);

/* Conditions */
int cnd_broadcast (cnd_t* cond);
void cnd_destroy (cnd_t* cond);
int cnd_init (cnd_t* cond);
int cnd_signal (cnd_t* cond);
int cnd_timedwait (cnd_t* cond, mtx_t* mtx, const struct timespec* ts);
int cnd_wait (cnd_t* cond, mtx_t* mtx);

/* Once */
void call_once (once_flag* flag, void (*func) (void));

/* Thread-specific storage: TSS_KEYS keys at most */
#define TSS_KEYS                16
int tss_create (tss_t* key, tss_dtor_t dtor);
void tss_delete (tss_t key);
void* tss_get (tss_t key);
int tss_set (tss_t key, void* val);

#endif
