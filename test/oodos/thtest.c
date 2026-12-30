/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#254: THTEST.816, the program test/oodos/threads.cpp runs for the
** threads design's tests 13 to 15 (the oocs wiki's "OODOS threads and OOGS
** jobs", section 10), a case a run: THTEST results, THTEST heap, THTEST c11;
** for the review of pull request 258, THTEST far and THTEST stream; and for
** oocc#264, THTEST late.
**
** No case uses time. Where the test must hold a thread, the thread spins in its
** own code on its byte of Hold until the test writes it (a hold), after setting
** its byte of At, so the test knows it is there; both are read and written
** through the emulator's memory interface, at the addresses the first line
** says: "thtest: id N at=0xAAAAAA hold=0xHHHHHH code=0xCCCCCC" (code: a
** function's, so the test knows THTEST's code bank). Where a thread waits on
** another thread of the program, it waits on a condition (a byte, or a
** thrd_join), never on a time.
**
** Each case's result lines begin "thtest: "; its last is "thtest: CASE done".
*/

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <threads.h>
#include <oodos.h>

volatile unsigned char At[8];
volatile unsigned char Hold[8];

static void HoldAt (unsigned n)
{
    At[n] = 1;
    while (!Hold[n]) {
    }
}

/* Until the byte is set, giving way meanwhile */
static void Until (volatile unsigned char* b)
{
    while (!*b) {
        thrd_yield ();
    }
}

/* ---- test 13: call_results_and_errno_are_each_threads ---- */

/* oocc 1.13.0's object (thold.s), which reads _oodos_a by symbol */
unsigned old_result (void);

static volatile unsigned char BDone;
static volatile unsigned char Stop;

static int ResA (void* p)
{
    FILE* f;
    int e;
    unsigned a;

    (void) p;
    f = fopen ("NOFILE.X", "r");        /* fails: ENOENT, E_NOTFOUND */
    HoldAt (0);                         /* held before it reads them, while B fails otherwise */
    e = errno;
    a = oodos_a;
    printf ("thtest: A %s errno %s a %u\n", f ? "opened" : "failed", e == ENOENT ? "ENOENT" : "other", a);
    return 0;
}

static int ResB (void* p)
{
    int r;

    (void) p;
    r = mkdir ("DIR", 0777);            /* fails: EEXIST, E_EXISTS */
    printf ("thtest: B %s errno %s a %u\n", r ? "failed" : "made", errno == EEXIST ? "EEXIST" : "other", oodos_a);
    BDone = 1;
    return 0;
}

/* The worker beside the old object: failing library calls the whole time, counted */
static volatile unsigned Fails;

static int Busy (void* p)
{
    (void) p;
    while (!Stop) {
        fopen ("NOFILE.X", "r");
        ++Fails;
    }
    return 0;
}

/* The worker has made two more failing calls: main makes no call meanwhile (on one CPU, the worker runs when a tick
** preempts main's spin)
*/
static void TwoFails (void)
{
    unsigned f = Fails;

    while ((unsigned) (Fails - f) < 2) {
    }
}

static void Results (void)
{
    thrd_t a, b, w;
    unsigned i, bad = 0;
    struct oodos_mem_info m;

    thrd_create (&a, ResA, 0);
    Until (&At[0]);
    thrd_create (&b, ResB, 0);
    Until (&BDone);
    thrd_join (b, 0);
    At[1] = 1;                          /* B has failed and said so: the test lets A go */
    thrd_join (a, 0);

    thrd_create (&w, Busy, 0);
    for (i = 0; i < 1000; ++i) {
        /* a main-thread call with a known result, the worker's failing calls (E_NOTFOUND) after it, then the old
        ** object's read: MEM_INFO's A, 0, and TH_JOIN of the main thread's own ID, E_BADARG
        */
        if (i & 1) {
            oodos_call (TH_JOIN, oodos_pid);
        } else {
            m.len = sizeof (m);
            oodos_callp (MEM_INFO, &m);
        }
        TwoFails ();
        if (old_result () != ((i & 1) ? E_BADARG : 0)) {
            ++bad;
        }
    }
    Stop = 1;
    thrd_join (w, 0);
    printf ("thtest: old object %u of 1000 wrong\n", bad);
}

/* ---- test 14: malloc_waits_for_the_heap ---- */

extern mtx_t __oodos_heap_mtx;          /* the library's heap lock (libsrc/oodos/heap.c) */

static char* PA;
static char* PB;

static int HeapA (void* p)
{
    (void) p;
    mtx_lock (&__oodos_heap_mtx);
    HoldAt (0);                         /* the heap held, until B is asleep on it */
    mtx_unlock (&__oodos_heap_mtx);
    PA = malloc (200);
    return 0;
}

static int HeapB (void* p)
{
    (void) p;
    Until (&At[0]);                     /* A has the heap: this malloc sleeps, the test sees it, then lets A go */
    PB = malloc (200);
    return 0;
}

static void Heap (void)
{
    thrd_t a, b;
    size_t before, after;
    char* warm;

    warm = malloc (200);                /* the heap's arena made before it is measured */
    free (warm);
    before = __heapmemavail ();
    thrd_create (&b, HeapB, 0);         /* both started before the heap is held: thrd_create takes a block */
    thrd_create (&a, HeapA, 0);
    thrd_join (a, 0);
    thrd_join (b, 0);
    printf ("thtest: heap blocks %s\n", PA && PB && (PA + 200 <= PB || PB + 200 <= PA) ? "apart" : "overlap");
    free (PA);
    free (PB);
    after = __heapmemavail ();
    printf ("thtest: heap %s\n", after == before ? "as it was" : "changed");
}

/* ---- test 15: c11_threads_calls ---- */

static volatile unsigned char Ran;

static int Seven (void* p)
{
    return (int) (unsigned) (unsigned long) p + 7;
}

static int Detached (void* p)
{
    (void) p;
    Ran = 1;
    return 0;
}

static once_flag Once = ONCE_FLAG_INIT;
static volatile unsigned Calls;

static void OnceFn (void)
{
    HoldAt (1);                         /* the winner held, while the others wait */
    ++Calls;
}

static int Oncer (void* p)
{
    (void) p;
    call_once (&Once, OnceFn);
    return (int) Calls;
}

static mtx_t M;
static cnd_t C;
static unsigned Waiting, Tokens, Woken;

static int Waiter (void* p)
{
    (void) p;
    mtx_lock (&M);
    ++Waiting;
    while (Tokens == 0) {
        cnd_wait (&C, &M);
    }
    --Tokens;
    ++Woken;
    mtx_unlock (&M);
    return 0;
}

static unsigned Get (unsigned* v)
{
    unsigned n;

    mtx_lock (&M);
    n = *v;
    mtx_unlock (&M);
    return n;
}

static mtx_t T;
static volatile int TimedRc, TryRc;

static int Timed (void* p)
{
    static const struct timespec Past = { 0, 0 };

    (void) p;
    TimedRc = mtx_timedlock (&T, &Past);
    return 0;
}

static mtx_t R;

static int Try (void* p)
{
    (void) p;
    TryRc = mtx_trylock (&R);
    if (TryRc == thrd_success) {
        mtx_unlock (&R);
    }
    return 0;
}

static tss_t K;
static volatile unsigned Dtors;
static volatile unsigned char Deleted, Seen;

static void Dtor (void* v)
{
    (void) v;
    ++Dtors;
}

static int Tss (void* p)
{
    int mine = (int) (unsigned) (unsigned long) p;

    tss_set (K, p);
    thrd_yield ();
    if ((int) (unsigned) (unsigned long) tss_get (K) != mine) {
        return 1;
    }
    if (mine == 2) {
        thrd_exit (0);                  /* the destructor at thrd_exit */
    }
    return 0;                           /* and at a return */
}

static int Stale (void* p)
{
    (void) p;
    tss_set (K, (void*) 5);
    Seen = 1;
    Until (&Deleted);                   /* the main thread deletes K and makes a key in its slot */
    return tss_get (K) == 0 ? 0 : 1;
}

static thrd_t JB;

static int JoinB (void* p)
{
    (void) p;
    HoldAt (4);                         /* held until A is asleep joining it and main in thrd_exit */
    return 42;
}

static int JoinA (void* p)
{
    int res = 0;

    (void) p;
    if (thrd_join (JB, &res) != thrd_success) {
        res = -1;
    }
    printf ("thtest: join got %d\n", res);
    printf ("thtest: c11 done");        /* no newline: exit's flush must write it */
    return 0;
}

static void C11 (void)
{
    thrd_t t[4], d;
    int res, i, ok;
    size_t before;
    char* warm;

    /* thrd_create and thrd_join give the start's int; thrd_detach frees */
    thrd_create (&t[0], Seven, (void*) 35);
    thrd_join (t[0], &res);
    printf ("thtest: join %d\n", res);
    thrd_create (&d, Detached, 0);
    printf ("thtest: detach %s\n", thrd_detach (d) == thrd_success ? "ok" : "failed");
    Until (&Ran);
    {
        unsigned n = 2;
        while (n != 1) {                /* its record collected by a TH_SELF once it has ended */
            oodos_call (TH_SELF, 0);
            n = oodos_x;
            if (n != 1) {
                thrd_yield ();
            }
        }
    }
    printf ("thtest: detached freed, join %s\n", thrd_join (d, &res) == thrd_error ? "refused" : "taken");

    /* call_once with four threads racing */
    for (i = 0; i < 4; ++i) {
        thrd_create (&t[i], Oncer, 0);
    }
    ok = 1;
    for (i = 0; i < 4; ++i) {
        thrd_join (t[i], &res);
        ok = ok && res == 1;
    }
    printf ("thtest: once %u %s\n", Calls, ok ? "seen by all" : "not seen");

    /* cnd_signal wakes one waiter; cnd_broadcast wakes all four */
    mtx_init (&M, mtx_plain);
    cnd_init (&C);
    thrd_create (&t[0], Waiter, 0);
    while (Get (&Waiting) != 1) {
        thrd_yield ();
    }
    HoldAt (2);                         /* the test sees the waiter asleep */
    mtx_lock (&M);
    Tokens = 1;
    cnd_signal (&C);
    mtx_unlock (&M);
    thrd_join (t[0], 0);
    printf ("thtest: signal woke %u\n", Woken);
    Waiting = Woken = 0;
    for (i = 0; i < 4; ++i) {
        thrd_create (&t[i], Waiter, 0);
    }
    while (Get (&Waiting) != 4) {
        thrd_yield ();
    }
    HoldAt (3);                         /* the test sees all four asleep */
    mtx_lock (&M);
    Tokens = 4;
    cnd_broadcast (&C);
    mtx_unlock (&M);
    for (i = 0; i < 4; ++i) {
        thrd_join (t[i], 0);
    }
    printf ("thtest: broadcast woke %u\n", Woken);

    /* mtx_timedlock with the deadline {0, 0} on a held lock */
    mtx_init (&T, mtx_timed);
    mtx_lock (&T);
    thrd_create (&t[0], Timed, 0);
    thrd_join (t[0], 0);
    mtx_unlock (&T);
    printf ("thtest: timedlock %s\n", TimedRc == thrd_timedout ? "timedout" : "not timedout");

    /* a recursive mutex taken twice and dropped twice */
    mtx_init (&R, mtx_plain | mtx_recursive);
    mtx_lock (&R);
    mtx_lock (&R);
    mtx_unlock (&R);
    thrd_create (&t[0], Try, 0);
    thrd_join (t[0], 0);
    i = TryRc;
    mtx_unlock (&R);
    thrd_create (&t[0], Try, 0);
    thrd_join (t[0], 0);
    printf ("thtest: recursive %s then %s\n", i == thrd_busy ? "busy" : "free", TryRc == thrd_success ? "free" : "busy");

    /* tss_ values per thread, their destructor at thrd_exit and at a return, the heap as it was after; a reused
    ** key's slot reads NULL in a thread that had set the old key
    */
    warm = malloc (200);
    free (warm);
    before = __heapmemavail ();
    tss_create (&K, Dtor);
    thrd_create (&t[0], Tss, (void*) 1);
    thrd_create (&t[1], Tss, (void*) 2);
    thrd_join (t[0], &res);
    thrd_join (t[1], &i);
    printf ("thtest: tss %s, %u destructors, heap %s\n", res == 0 && i == 0 ? "own" : "shared", Dtors,
            __heapmemavail () == before ? "as it was" : "changed");
    thrd_create (&t[0], Stale, 0);
    Until (&Seen);
    tss_delete (K);
    tss_create (&K, 0);
    Deleted = 1;
    thrd_join (t[0], &res);
    printf ("thtest: tss reused %s\n", res == 0 ? "null" : "stale");

    /* the main thread's thrd_exit while A is blocked in thrd_join of B */
    thrd_create (&JB, JoinB, 0);
    Until (&At[4]);
    thrd_create (&t[0], JoinA, 0);
    printf ("thtest: joiner B %u\n", JB);
    thrd_exit (0);
}

/* ---- timed_waits_far_deadline_succeed (R258-1, R258-3) ---- */

/* Deadlines far ahead: a mutex's 30 days off (past what TM_MS's count holds
** as a positive long: clamped, and read again), a condition's 3 days and 30
** days. Each must still be waiting after the main thread has slept 70 s of
** the machine's clock (past one TH_WAIT's 65.5 s), and return thrd_success
** when the main thread lets it go.
*/
static mtx_t FarM, FarN;
static cnd_t FarC;
static struct timespec Far3, Far30;
static volatile unsigned char FarGo;
static volatile int FarRc[3];

static int FarLock (void* p)
{
    (void) p;
    FarRc[0] = mtx_timedlock (&FarM, &Far30);
    if (FarRc[0] == thrd_success) {
        mtx_unlock (&FarM);
    }
    return 0;
}

static int FarWait (void* p)
{
    const struct timespec* ts = p;
    int Rc = thrd_success;
    unsigned i = ts == &Far3 ? 1 : 2;

    mtx_lock (&FarN);
    while (!FarGo && Rc == thrd_success) {
        Rc = cnd_timedwait (&FarC, &FarN, ts);
    }
    FarRc[i] = Rc;
    mtx_unlock (&FarN);
    return 0;
}

static void FarCase (void)
{
    thrd_t t[3];
    struct timespec Now, Nap = { 70, 0 };
    unsigned i;

    if (timespec_get (&Now, TIME_UTC) == 0) {
        puts ("thtest: far: no clock");
        return;
    }
    Far3 = Now;
    Far3.tv_sec += 3UL * 86400UL;
    Far30 = Now;
    Far30.tv_sec += 30UL * 86400UL;
    mtx_init (&FarM, mtx_timed);
    mtx_init (&FarN, mtx_plain);
    cnd_init (&FarC);
    mtx_lock (&FarM);
    thrd_create (&t[0], FarLock, 0);
    thrd_create (&t[1], FarWait, &Far3);
    thrd_create (&t[2], FarWait, &Far30);
    HoldAt (0);                         /* the test sees the three asleep */
    thrd_sleep (&Nap, 0);               /* 70 s of the machine's clock */
    HoldAt (1);                         /* the test sees them still asleep */
    mtx_unlock (&FarM);
    mtx_lock (&FarN);
    FarGo = 1;
    cnd_broadcast (&FarC);
    mtx_unlock (&FarN);
    for (i = 0; i < 3; ++i) {
        thrd_join (t[i], 0);
    }
    printf ("thtest: far mtx %d cnd3 %d cnd30 %d\n", FarRc[0], FarRc[1], FarRc[2]);
}

/* ---- stream_reads_are_locked (R258-2) ---- */

/* Thread A holds the stream's lock (FILE's mtx, as a locked read takes it)
** and has read a byte; thread B's fgetc on the same stream, with bytes waiting
** in the buffer, must sleep on that lock until A lets it go.
*/
static FILE* SF;
static volatile int SA, SB;

static int StreamA (void* p)
{
    (void) p;
    mtx_lock (&SF->mtx);
    SA = fgetc (SF);
    HoldAt (0);                         /* inside the locked read: B's fgetc sleeps meanwhile */
    mtx_unlock (&SF->mtx);
    return 0;
}

static int StreamB (void* p)
{
    (void) p;
    Until (&At[0]);
    SB = fgetc (SF);
    return 0;
}

static void StreamCase (void)
{
    thrd_t a, b;
    FILE* w;

    w = fopen ("STREAM.TXT", "w");
    if (w == 0 || fputs ("abc", w) == EOF || fclose (w) != 0 || (SF = fopen ("STREAM.TXT", "r")) == 0) {
        puts ("thtest: stream: no file");
        return;
    }
    thrd_create (&b, StreamB, 0);
    thrd_create (&a, StreamA, 0);
    thrd_join (a, 0);
    thrd_join (b, 0);
    fclose (SF);
    remove ("STREAM.TXT");
    printf ("thtest: stream A %c B %c\n", SA, SB);
}

/* ---- lock_points_switch_after_use (oocc#264) ---- */

/* The program uses stdio and the heap before it starts a thread: a stream
** read once, so bytes wait in its buffer (fgetc's fast path), and a malloc
** and free. Then thread A holds in turn that stream's lock, the heap's and
** stdout's, and thread B's fgetc on the stream, its malloc and its printf
** must each sleep on the lock A holds until A lets it go: every lock point
** switched over at the first thrd_create, whatever it was used for before.
*/
static FILE* LF;
static volatile int LB;
static char* LP;

static int LateA (void* p)
{
    (void) p;
    mtx_lock (&LF->mtx);
    HoldAt (0);                         /* B's fgetc sleeps, bytes in the buffer since before any thread */
    mtx_unlock (&LF->mtx);
    mtx_lock (&__oodos_heap_mtx);
    HoldAt (1);                         /* B's malloc sleeps */
    mtx_unlock (&__oodos_heap_mtx);
    mtx_lock (&stdout->mtx);
    HoldAt (2);                         /* B's printf sleeps */
    mtx_unlock (&stdout->mtx);
    return 0;
}

static int LateB (void* p)
{
    (void) p;
    Until (&At[0]);
    LB = fgetc (LF);
    Until (&At[1]);
    LP = malloc (100);
    Until (&At[2]);
    printf ("thtest: late B printed\n");
    return 0;
}

static void Late (void)
{
    thrd_t a, b;
    FILE* w;
    char* p;

    w = fopen ("LATE.TXT", "w");
    if (w == 0 || fputs ("abc", w) == EOF || fclose (w) != 0 || (LF = fopen ("LATE.TXT", "r")) == 0 ||
        fgetc (LF) != 'a') {
        puts ("thtest: late: no file");
        return;
    }
    p = malloc (100);
    free (p);
    thrd_create (&b, LateB, 0);
    thrd_create (&a, LateA, 0);
    thrd_join (a, 0);
    thrd_join (b, 0);
    fclose (LF);
    remove ("LATE.TXT");
    printf ("thtest: late B %c, heap %s\n", LB, LP != 0 ? "ok" : "none");
    free (LP);
}

int main (int argc, char** argv)
{
    printf ("thtest: id %u at=0x%06lx hold=0x%06lx code=0x%06lx\n", oodos_pid, (unsigned long) At, (unsigned long) Hold,
            (unsigned long) HoldAt);
    if (argc < 2) {
        puts ("thtest: no case");
        return 1;
    }
    if (strcmp (argv[1], "results") == 0) {
        Results ();
    } else if (strcmp (argv[1], "heap") == 0) {
        Heap ();
    } else if (strcmp (argv[1], "c11") == 0) {
        C11 ();
    } else if (strcmp (argv[1], "far") == 0) {
        FarCase ();
    } else if (strcmp (argv[1], "stream") == 0) {
        StreamCase ();
    } else if (strcmp (argv[1], "late") == 0) {
        Late ();
    } else {
        puts ("thtest: no such case");
        return 1;
    }
    printf ("thtest: %s done\n", argv[1]);
    return 0;
}
