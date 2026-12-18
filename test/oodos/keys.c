/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* KEYS.816 (oocc issue 88): a line read from the console, which OODOS fills from the USB card's keyboard, and said
** back. test/oodos/profile.sh gives it the line by oodosrun -k, a key script typed on the USB keyboard. */
#include <stdio.h>

int main (void)
{
    char line[80];

    if (fgets (line, sizeof line, stdin) == NULL) {
        printf ("keys: no line\n");
        return 1;
    }
    printf ("keys: %s", line);
    return 0;
}
