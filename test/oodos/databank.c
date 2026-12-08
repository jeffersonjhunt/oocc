/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: a program whose data segment is bank-aligned (plans/o816-layouts.md),
** in place of oodos's TWO.816 `-databank' check. test/oodos/run.sh links it
** by lib/oodos.cfg with `align = $10000' on RODATA, its data area's first
** segment, so that ld65 writes the data segment bank-aligned. Under OODOS its
** code and its data must be in different banks, and its first constant,
** `First' (the first thing in RODATA: this file is linked before the
** library), at its bank's start; the banks are the program's own addresses,
** not numbers fixed here, since the loader chooses them. Built by the host's
** gcc it prints the same lines (test/oodos/run.sh compares them).
*/

#include <stdio.h>

static const char First[] = "first";
int Counter = 40;

static int Twice (int N)
{
    return N * 2;
}

int main (void)
{
#ifdef __OODOS__
    unsigned long Code = (unsigned long) &Twice;
    unsigned long Data = (unsigned long) First;
    unsigned long Var = (unsigned long) &Counter;

    printf ("databank: code and data %s\n", (Code >> 16) != (Data >> 16)? "in different banks" : "in ONE bank");
    printf ("databank: the data %s\n", (Data & 0xFFFFUL) == 0? "at its bank's start" : "NOT at its bank's start");
    printf ("databank: its variables %s\n", (Var >> 16) == (Data >> 16)? "in the data's bank" : "NOT in its bank");
#else
    printf ("databank: code and data in different banks\n");
    printf ("databank: the data at its bank's start\n");
    printf ("databank: its variables in the data's bank\n");
#endif
    printf ("databank: %s %d\n", First, Twice (Counter));
    return 0;
}
