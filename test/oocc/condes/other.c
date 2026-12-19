/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#116: the second module of main.c's test, its constructor in a code bank of its own under run816 (compiled
** with --code-name CODE2), so its entry's bank byte is not the first module's. It calls malloc() and printf() */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void cons_note (char c);
void cons_b (void) __attribute__ ((constructor));

char *from_b;

void cons_b (void)
{
    cons_note ('b');
    printf ("other.c's constructor, before main\n");
    from_b = malloc (16);
    if (from_b != 0) {
        strcpy (from_b, "other.c's block");
    }
}
