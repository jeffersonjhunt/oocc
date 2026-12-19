/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#116: constructor tables. Two modules, this and other.c, each with a constructor
** (__attribute__((constructor))), in one table that crt0 runs before main(). Each constructor must have run once;
** cons_a's must have read DATA as initialised and left BSS as it set it (had the table run before crt0 copied DATA
** and cleared BSS, seed or from_a would be wrong); other.c's calls malloc() and printf() (which need the library
** ready). Built as test/oocc/run.sh builds it (CONDES_ASM), early.s and data2.s join them: early.s's constructor, of a
** higher priority (20), must have run first; and a table of far data (CONDES type 3, 4-byte entries, by a config of
** the test's own) must hold early.s's and data2.s's records, which are in code banks. test/oodos/run.sh runs main.c
** and other.c alone as an OODOS program, its output compared with the host's (gcc's constructors). */
#include <stdio.h>

void cons_note (char c);
void cons_a (void) __attribute__ ((constructor));

char cons_log[8];               /* BSS: each constructor's letter, in the order they ran */
unsigned char cons_n;
int seed = 1234;                /* DATA */
int from_a;                     /* BSS, set by cons_a from seed */
extern char *from_b;            /* other.c's: a block malloc() gave it */

void cons_note (char c)
{
    if (cons_n < sizeof cons_log - 1) {
        cons_log[cons_n++] = c;
    }
}

void cons_a (void)
{
    cons_note ('a');
    from_a = seed + 1;
}

static unsigned count (char c)
{
    unsigned i, n = 0;
    for (i = 0; i < cons_n; ++i) {
        n += (cons_log[i] == c);
    }
    return n;
}

#ifdef CONDES_ASM
/* The far data table (data.cfg's CONDES type 3) and its count, early.s's */
extern const char __far * const condes_data[];
extern const unsigned condes_data_n;
#endif

int main (void)
{
    if (count ('a') != 1 || count ('b') != 1) {
        printf ("the constructors ran %u and %u times: %s\n", count ('a'), count ('b'), cons_log);
        return 1;
    }
    if (from_a != 1235) {
        printf ("cons_a's DATA or BSS lost: %d\n", from_a);
        return 2;
    }
    if (from_b == 0) {
        printf ("other.c's constructor's malloc() failed\n");
        return 3;
    }
#ifdef CONDES_ASM
    if (cons_n != 3 || cons_log[0] != 'E') {
        printf ("early.s's constructor, priority 20, not first, once: %s\n", cons_log);
        return 4;
    }
    {
        unsigned i, seen = 0;
        for (i = 0; i < condes_data_n; ++i) {
            const char __far *p = condes_data[i];
            if (p[0] == 'r' && (p[1] == '1' || p[1] == '2') && p[2] == '\0') {
                seen |= 1u << (p[1] - '1');
            }
        }
        if (condes_data_n != 2 || seen != 3) {
            printf ("the far data table: %u entries, records seen %u\n", condes_data_n, seen);
            return 5;
        }
    }
#endif
    printf ("each constructor once; seed %d; %s\n", from_a, from_b);
    return 0;
}
