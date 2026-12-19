/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#120: the warnings for code ported from 32-bit machines, the work packet's t.c. With -W +port32 each line
** marked WARN must warn; without it, those marked "WARN default" alone (format, the comparison, and the two that
** warned before); with --warnings-as-errors as well, each WARN line is an error (test/oocc/run.sh). */
#include <stdio.h>
#include <stdint.h>
void take(int32_t v);
void e(char *f, ...) __attribute__((format(printf, 1, 2)));
int main(void)
{
    int a = 25, i;
    int32_t L = 100000L;
    unsigned u;
    i = L;                          /* 1 implicit narrowing */                      /* WARN */
    take(a * 2048);                 /* 2 arithmetic in 16 bits, then widened */     /* WARN */
    u = 0xffffffffUL / (unsigned)L; /* 3 a narrowing cast, widened again */         /* WARN */
    printf("%i\n", L);              /* 4 format */                                  /* WARN default */
    e("%i\n", L);                   /* 4 format, through the attribute */           /* WARN default */
    if (i > 180224L) return 1;      /* 5 decided by the type's range */             /* WARN default */
    i += L;                         /* 6 int op= long */                            /* WARN */
    i = 1 << 16;                    /* warns today */                               /* WARN default */
    i = 20 * 60 * 35;               /* warns today */                               /* WARN default */
    return u;
}
