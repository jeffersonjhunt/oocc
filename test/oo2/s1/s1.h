/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* From oodos's test/s1 at a797e0e (oocc#159), which oodos has since removed; oocc's S1 trial (test/oo2/s1.sh) runs
 * it on oocc's own runner, test/oo2/oo2run.cpp. */
/* s1.h: stage S1's trial programs (hw/future/s1-toolchain.md) and what they need of the machine.
 *
 * The programs are built for the 65C816 by each compiler, loaded into RAM by the harness (oo2run.cpp) and called by
 * the OO-2 ROM monitor's C command. Each compiler's crt0.s gives them a direct page and a stack of their own in
 * bank 0, calls main, and returns to the monitor. The two routines below are assembly in each compiler's own
 * assembler (D9): C calls them, and they call back into C (s1_callback), so each direction of the ABI is used.
 *
 * The same sources build on the host (host_ref.c), where s1_putc is putchar and s1_mark does nothing. */
#ifndef S1_H
#define S1_H

#include <stdint.h>

/* A character to COM1 (and the screen), by the ROM's BIOS_PUTC. */
void s1_putc(int c);
/* A marker: an RTL at a fixed address (the image's start + 4), where oodos's harness stopped and read the cycle
 * count and A (the id); oo2run doesn't stop there. Costs a JSL and an RTL. */
void s1_mark(unsigned id);
/* The assembly routine of D9's check: returns a + b + c through a call back into C, s1_callback(a + b) + c. */
uint32_t s1_asm_sum(uint32_t a, uint16_t b, uint16_t c);
uint32_t s1_callback(uint32_t x);

/* print.c */
void s1_puts(const char *s);
void s1_putu(uint32_t v);
void s1_puthex(uint32_t v, unsigned digits);
void s1_putint(long v);
void s1_nl(void);

/* The trial's results line: a name, a value, a newline. */
void s1_say(const char *what, long v);

/* The markers' ids (oodos's harness reported the cycles between each pair). */
#define S1_MARK_START   1       /* main begun */
#define S1_MARK_INS_IN  2       /* an oofs_create about to run */
#define S1_MARK_INS_OUT 3       /* and returned */
#define S1_MARK_LK_IN   4       /* an oofs_lookup about to run */
#define S1_MARK_LK_OUT  5
#define S1_MARK_MKFS_IN 6
#define S1_MARK_MKFS_OUT 7
#define S1_MARK_END     9       /* main about to return */

#endif
