/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(e1): malloc(), free(), calloc() and realloc() (libsrc/stdlib/heap.c): blocks don't overlap,
** a freed block is used again, free neighbours are joined and the top of the heap given back (the heap holds as
** many blocks after everything is freed as it did at first, and then one block nearly as large as all of them),
** an impossible request gives NULL and ENOMEM, and realloc keeps the contents. expect: 42 */
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#define CHUNK   1000
#define MAXN    80

static char* p[MAXN];

/* How many CHUNK-byte blocks fit; each filled with its index, and its first and last bytes checked once all
** are filled (an overlap overwrites one or the other)
*/
static int fill(void)
{
    int n, i;
    for (n = 0; n < MAXN && (p[n] = malloc(CHUNK)) != 0; ++n) {
        memset(p[n], n, CHUNK);
    }
    for (i = 0; i < n; ++i) {
        if (p[i][0] != (char) i || p[i][CHUNK - 1] != (char) i) {
            return -1;
        }
    }
    return n;
}

int main(void)
{
    int n, m, i;
    char* a;
    char* b;
    char* c;
    char* big;

    /* reuse and joining */
    a = malloc(100);
    b = malloc(100);
    c = malloc(100);
    if (a == 0 || b == 0 || c == 0) return 1;
    if (b < a + 100 || c < b + 100) return 2;
    free(b);
    if (malloc(100) != b) return 3;                     /* first fit: b again */
    free(a);
    free(b);
    if ((big = malloc(150)) != a) return 4;            /* a and b joined */
    free(big);
    free(c);                                            /* all three back to the top */

    /* fill, empty in a mixed order, fill again */
    n = fill();
    if (n <= 10 || n == MAXN) return 5;
    errno = 0;
    if (malloc(CHUNK) != 0 || errno != ENOMEM) return 6;
    for (i = 0; i < n; i += 2) free(p[i]);
    for (i = 1; i < n; i += 2) free(p[i]);
    m = fill();
    if (m != n) return 7;
    for (i = n - 1; i >= 0; --i) free(p[i]);
    big = malloc((n - 1) * CHUNK);
    if (big == 0) return 8;
    free(big);

    /* impossible requests */
    errno = 0;
    if (malloc(0xFFF8u) != 0 || errno != ENOMEM) return 9;
    if (calloc(0x1000u, 0x20u) != 0) return 10;        /* 0x20000 bytes: the product overflows */
    if (calloc(0x100u, 0x100u) != 0) return 10;        /* 0x10000 bytes: just over, from two factors of 256 */

    /* calloc clears; realloc keeps */
    a = malloc(64);
    memset(a, 0x55, 64);
    free(a);
    a = calloc(8, 8);
    for (i = 0; i < 64; ++i) if (a[i] != 0) return 11;
    strcpy(a, "kept");
    a = realloc(a, 2000);
    if (a == 0 || strcmp(a, "kept") != 0) return 12;
    a = realloc(a, 10);
    if (a == 0 || strcmp(a, "kept") != 0) return 13;
    if (realloc(a, 0) != 0) return 14;
    if (realloc(0, 0) != 0) return 15;
    return 42;
}
