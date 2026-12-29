/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: what oodos.lib's own modules share (libsrc/oodos): OODOS's errors as
** errno's, and its dates as time_t's.
*/

#ifndef OODOS_LIB_H
#define OODOS_LIB_H

int __oodos_fail (unsigned E);
/* errno for OODOS's error E (ENOENT for E_NOTFOUND ...; EIO for what C has no
** word for): -1
*/

unsigned long __oodos_time (unsigned long Fat);
/* FAT's packed date (its high word) and time, as OODOS gives an entry's, as
** seconds since 1970, the local time counted as UTC as time() counts it; 0
** for 0 (no date)
*/

unsigned long __oodos_fat (unsigned long T);
/* Seconds since 1970 as FAT's packed date and time, to 2 seconds; 0 if T is
** before 1980 or after 2107, which FAT can't hold
*/

/* (oocc#254) The threads' locked instructions and direct page (thlock.s), the
** lock and its waits (mtx.c), and the main thread's D (crt0)
*/
struct timespec;
unsigned __th_tsb (volatile void* b, unsigned mask);
unsigned __th_trb (volatile void* b, unsigned mask);
unsigned __thrd_dp (void);
void* __tss_block (void);
void __tss_setblock (void* p);
void __th_lock (volatile unsigned char* b);
unsigned __th_timedlock (volatile unsigned char* b, unsigned long End);
void __th_unlock (volatile unsigned char* b);
unsigned long __tm_ms (void);
unsigned __th_deadline (const struct timespec* ts, unsigned long* End);
extern unsigned __oodos_maind;

#endif
