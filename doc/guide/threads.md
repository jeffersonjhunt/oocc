# Threads: C11's `<threads.h>` on OODOS

From oocc 1.15, a program built with `cl65 -t oodos` can run threads by C11's `<threads.h>`, on OODOS 2.17 or later
(its threads calls, `TH_START` to `TH_WAKE`, group `$04`'s interface 5). The design is the oocs wiki's "OODOS threads
and OOGS jobs", section 6 (oocc issue 254).

A thread shares everything the program has: its code, its globals, its blocks from `malloc`, its files, its current
folder and its console. It has its own stack and direct page. OODOS puts it on whichever CPU is less busy, so on the
dual-816 card two threads really run at once. A fault, Break, a kill or `exit()` in any thread ends the whole
program. A program has 8 threads at most, the main one counted.

```c
#include <stdio.h>
#include <threads.h>

static mtx_t lock;
static long total;

static int add (void* arg)
{
    unsigned i;

    for (i = 0; i < 1000; ++i) {
        mtx_lock (&lock);
        ++total;
        mtx_unlock (&lock);
    }
    return 0;
}

int main (void)
{
    thrd_t t[3];
    int i;

    mtx_init (&lock, mtx_plain);
    for (i = 0; i < 3; ++i)
        thrd_create (&t[i], add, 0);
    for (i = 0; i < 3; ++i)
        thrd_join (t[i], 0);
    printf ("%ld\n", total);        /* 3000 */
    return 0;
}
```

`<threads.h>` is OODOS's only: on run816 and the OO-2's monitor there are no threads, `__STDC_NO_THREADS__` is
defined there, and including `<threads.h>` is an error. With `-t oodos` the compiler no longer defines it.

## What each call does

Every call is built; none is a stub. OODOS is called only to start, end, join, sleep and wake: a lock that is free, or
a `call_once` already done, costs no system call.

| C11 | How |
|---|---|
| `thrd_t` | `unsigned`, the thread's OODOS ID (the main thread's is the program's) |
| `thrd_create(&t, fn, arg)` | `TH_START`, at the library's entry, which calls `fn(arg)`, runs the thread's `tss_` destructors and returns `fn`'s `int`. The thread's stack is 2 KB, from bank 0's pool. `thrd_nomem` for `E_NOMEM`, `thrd_error` for anything else (`E_FULL`: 8 threads; `E_NOFUNC`: an OODOS before 2.17) |
| `thrd_join(t, &res)` | `TH_JOIN`: `res` the start's `int`. `thrd_error` for a thread that isn't joinable (detached, joined already, the caller itself) |
| `thrd_detach(t)` | `TH_JOIN` with `TJF_DETACH`: OODOS frees it after its end |
| `thrd_exit(res)` | in a thread: its destructors, its `tss_` block freed, then `TH_EXIT`. In the main thread: its destructors, then it waits until no other thread is alive (`TH_JOIN` 0, which collects only detached threads, so a thread blocked joining another still gets its code), then `exit(EXIT_SUCCESS)`, which flushes the streams |
| `thrd_current()` | the ID, asked of OODOS (`TH_SELF`) once and kept in the thread's direct page |
| `thrd_equal(a, b)` | `a == b` |
| `thrd_yield()` | `PROC_YIELD` |
| `thrd_sleep(&d, &rem)` | `TM_SLEEP`, the time rounded up to milliseconds; 0, and `rem` 0: nothing cuts a sleep short on OODOS. -2 for a bad time |
| `mtx_init(&m, type)` | `mtx_plain`, `mtx_timed`, and either with `mtx_recursive`. `mtx_destroy` has nothing to free |
| `mtx_lock`, `mtx_unlock` | the lock's byte taken by the card's locked `TSB`; if it is held, the thread sleeps in `TH_WAIT` until a `TH_WAKE` from the unlock. A recursive mutex counts its holder's takes |
| `mtx_trylock` | one take: `thrd_busy` if it is held |
| `mtx_timedlock(&m, &ts)` | see "Deadlines", below: `thrd_timedout` |
| `cnd_wait(&c, &m)` | the waiter counted, the condition's sequence read, `m` dropped, `TH_WAIT` while the sequence is unchanged, `m` taken again. Waits may end spuriously, as C11 allows: test the condition in a loop |
| `cnd_timedwait` | the same with a deadline: `thrd_timedout` |
| `cnd_signal`, `cnd_broadcast` | the sequence raised; if a thread waits, `TH_WAKE` of 1, or of all |
| `call_once(&flag, fn)` | the first caller claims the flag (a locked `TSB`) and runs `fn`; the others sleep until it is done. `ONCE_FLAG_INIT` is `{0}` |
| `tss_create(&k, dtor)` | one of 16 keys (`TSS_KEYS`); `thrd_error` when all are taken |
| `tss_get`, `tss_set` | the thread's own values, in a block made by `calloc` at its first `tss_set` (`thrd_nomem` if it can't be). A key deleted and made again reads `NULL` in every thread until it is set again |
| `tss_delete(k)` | the key freed; no destructor runs (C11's rule) |
| `TSS_DTOR_ITERATIONS` | 4: the destructors run when a thread returns or calls `thrd_exit`, not when the program's end ends it; then its block is freed |

The types: `thrd_t` 2 bytes, `mtx_t` 8, `cnd_t` 6, `once_flag` 1, `tss_t` a key of 16. The library keeps nothing
outside them for a mutex or a condition, so they may be anywhere in the program's memory, a local on a thread's stack
too.

**Deadlines.** `mtx_timedlock` and `cnd_timedwait` take a `TIME_UTC` time (`timespec_get`, new in 1.15: OODOS's
clock, `OS_TIME_GET`, read as `time()` reads it, with its milliseconds). The time is read once, at the call, and the
deadline becomes a point on OODOS's millisecond count (`TM_MS`), which never jumps: a clock set or corrected during
the wait doesn't change it. A deadline before 2000, the clock's first year (`{0, 0}` among them), has passed whatever
the time, and the clock isn't read for it. With no clock (`E_NOTIME`), any deadline counts as passed: the call tries
once, and returns `thrd_timedout` if it would have to wait.

**Not here:** `_Thread_local`, which oocc's compiler doesn't have (it stays an error: use `tss_`), and POSIX
threads, which aren't planned.

## The library with threads

The library's state that threads share is locked: the heap (`malloc`, `free`, `calloc`, `realloc`,
`posix_memalign`, `__heapmemavail`, `__heapmaxavail`), each stream (its own recursive lock, so a `printf` line comes
out whole), the list of streams (`fopen`, `fclose`, `freopen`, `fflush(NULL)`, `remove`, `rename`), `atexit`'s and
`at_quick_exit`'s tables, and the OO-AP card (`<ooap.h>`: each call takes the card's lock, so two threads' calls
never mix on the card; a direct-mode question, `ooap_ask`, is one call, and a program's own code that drives the
direct registers takes the same lock, `ooap_lock` and `ooap_unlock`, around each question). A lock is taken only
once a second thread has existed (from the first `thrd_create`). Each lock point tests a flag that `thrd_create`
sets, and only once it is set makes a short call that goes on through a pointer `thrd_create` sets, so `thrd_create`
is what links the locks' code: a program that starts no thread links none of it, and from 1.16 pays a load and a
branch at each, not a call (in 1.15 it paid the call too).

What a library call returns in its thread's direct page is the thread's own: `errno`, and `oodos_a` and `oodos_x`
(`<oodos.h>`'s), which read the calling thread's last OODOS call's A and X. The words `_oodos_a` and `_oodos_x` that
objects built before 1.15 read by symbol are still written, but only by the main thread's calls: **an object built
before 1.15 that reads `oodos_a` or `oodos_x` may be called from the main thread only.** Rebuilt, it reads its own
thread's.

`mktime` and `strftime` keep their locals on the stack from 1.15, and may be called from any thread.

### Still one thread at a time

These keep state of their own, and are not locked: call them from one thread at a time (one thread only, or under a
mutex of the program's own).

- `strtok` (use `strtok_s`, which takes its place as an argument), `rand` and `srand` (one sequence for the program).
- `localtime`, `gmtime`, `asctime` and `ctime`, which return a buffer of their own.
- `tmpnam` and `tmpfile`.
- `getenv`'s result, a buffer the next `getenv` reuses; `setenv` and `unsetenv` beside it.
- `setlocale` and the locale's data, `signal`'s table, and `set_constraint_handler_s`'s handler.
- The console's input by `read()` on descriptor 0 (stdin's stream is locked; a descriptor isn't).
- The sixel encoder, `<sixel.h>`'s calls.
- The OO-AP's format and `ooap_errcode` (`<ooap.h>`): they are the program's, not each thread's, and are read after
  the card's lock is dropped. A program whose threads use the OO-AP calls it, and reads `ooap_errcode`, under a
  mutex of its own.
- Objective-C: messages from one thread only (the method cache and `+initialize` aren't safe on two CPUs yet).

## What the locks cost

Measured once for 1.15, on one CPU of the OO-2 (kit oo2/0.15) at OODOS 2.17's beta (oocc issue 254), in the
machine's cycles, each over 100 calls in a row, three rounds, with the console drained before each:

| | 1.14 (no locks) | 1.15, no thread started | 1.15, after a thread (the locks taken, no one waiting) |
|---|---|---|---|
| `malloc(40)` and its `free` | 1,499 a pair | 1,793 to 1,799 | 3,566 to 3,572 |
| `printf("ab\n")` to the console | 6,854 to 6,858 a line | 7,011 | 8,154 to 8,162 |

A program that starts no thread links none of the locks' code. These are 1.15's figures: in 1.15 a lock point was a
short call whether or not a thread had started, and since 1.16 it is a load and a branch until the first
`thrd_create` (oocc issue 264), so the middle column is no longer what a program pays; it was not measured again
here. These are the emulated machine's cycles, the same on any host. They are reported, not pinned: no test checks
them.
