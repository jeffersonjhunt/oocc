/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: the freestanding library (lib/oocc-free-<model>.lib; plans/oodos-kernel-asks.md, ask 1) under run816,
** in an image with no crt0: entry.s sets D to a page of its own and DBR to the data bank (bank 3 in LARGE; 0 in
** MEDIUM, where it always is), and calls test_main(). Every routine in the library is called and its result checked:
**   - memcpy, memmove, memset, memcmp, memchr and string.h's str* between the data bank, the stack (bank 0) and
**     banks 4 to 7, each source and destination in different banks, objects at a bank's start and ending at its
**     second-last byte (spec/abi-65816.md 9.3: no C object includes a bank's last byte);
**   - memmove overlapping both ways in one bank, memcmp's, strcmp's, strncmp's and strcoll's signs with bytes
**     past 127 (compared as unsigned char);
**   - the runtime helpers: multiply, divide and modulo in 16 and 32 bits, signed and not, and __callr0 (a call
**     through a pointer).
** test_main() gives 0, or the first failed check's number (also written to run816's output).
**
** In MEDIUM every pointer is into bank 0, so "banks 4 to 7" are four 8 KB windows of bank 0 (AT, below; the image's
** config, free-medium.cfg, keeps them free). A bank's offsets used here are below $1800 or from $F800 up, its
** start and its end, so that each fits its window: the window's last byte is its bank's last.
**
** Built with -D IRQTEST, it is the interrupt test instead (spec/abi-65816.md 9.7: memcpy, memmove and memset are
** safe to call from an interrupt handler that interrupted another call to them). run816 --irq --irq-every raises
** IRQs while a long memcpy (BIG bytes: 40,000 in LARGE, 7,744 in MEDIUM's windows) runs from bank 4 to bank 5;
** entry.s's handler calls test_irq(), which calls memcpy, memmove (overlapping) and memset in banks 6 and 7 and
** checks them. test_main() checks the long copy, that each interrupt's checks held, and that at least one
** interrupt came in the middle of a move (entry.s says which did: in LARGE the interrupted PB is 0, a mem* stub
** running on the stack; in MEDIUM, whose block moves are in the library's code, the interrupted PC is memcpy's).
*/

#include <string.h>

/* OOCLib's (Annex K), which cc65's string.h, the one included here, doesn't declare */
size_t strnlen_s (const char* s, size_t maxsize);
void out (char c);
void irq_on (void);
void irq_off (void);

#ifdef __OOCC_LARGE__
#define AT(a)   ((char*) (a##L))
#else
/* MEDIUM: bank b's offset o at WINDOWS + (b - 4) * 8 KB + (o & $1FFF): o below $1800 as it is, o from $F800 up in
** the window's last 2 KB (free-medium.cfg: $4000-$BFFF)
*/
#define WINDOWS 0x4000u
#define AT(a)   ((char*) (WINDOWS + ((unsigned) ((a##L) >> 16) - 4u) * 0x2000u + ((unsigned) (a##L) & 0x1FFFu)))
#endif

static unsigned Check;

static void say (const char* s)
{
    while (*s) {
        out (*s++);
    }
}

static void saynum (unsigned n)
{
    char b[6];
    unsigned i = 0;
    do {
        b[i++] = (char) ('0' + n % 10);
        n /= 10;
    } while (n);
    while (i) {
        out (b[--i]);
    }
}

/* CHECK(c): the next check; on its failure, say so and give its number, held below 250 (entry.s's guards' codes) */
#define CHECK(c)    do { ++Check; if (!(c)) { say ("free: check "); saynum (Check); say (" failed\n"); \
                                              return Check < 250 ? Check : 249; } } while (0)

/* Every byte of [p, p+n) is v */
static int all (const char* p, unsigned n, unsigned char v)
{
    while (n--) {
        if ((unsigned char) *p++ != v) {
            return 0;
        }
    }
    return 1;
}

/* A pattern: byte i of n is (i * 7 + seed) & 0xFF, through 0x80-0xFF too */
static void pattern (char* p, unsigned n, unsigned char seed)
{
    unsigned i;
    for (i = 0; i < n; ++i) {
        p[i] = (char) (i * 7u + seed);
    }
}
static int is_pattern (const char* p, unsigned n, unsigned char seed)
{
    unsigned i;
    for (i = 0; i < n; ++i) {
        if ((unsigned char) p[i] != (unsigned char) (i * 7u + seed)) {
            return 0;
        }
    }
    return 1;
}

#ifndef IRQTEST

static int sign (int v)
{
    return v < 0 ? -1 : v > 0;
}

static char Stat[64];                   /* in the data bank, bank 3 */
static const char Hello[] = "hello, world";
static int (*Fp) (int);
static int twice (int x) { return 2 * x; }

/* The runtime helpers' operands, volatile so that nothing is folded */
static volatile int Si, Sj;
static volatile unsigned Ui, Uj;
static volatile long Sl, Sm;
static volatile unsigned long Ul, Um;

unsigned test_main (void)
{
    char Local[32];                     /* on the stack, bank 0 */
    char* A = AT (0x040000);            /* a bank's start */
    char* EndB = AT (0x05FFFE);         /* a bank's second-last byte, the last a C object may have */
    char* r;
    unsigned n;

    /* memcpy: bank 4 to bank 5, ending at bank 5's second-last byte, and back from its end to bank 4's start */
    pattern (AT (0x041500), 300, 1);
    r = memcpy (EndB - 299, AT (0x041500), 300);
    CHECK (r == EndB - 299);
    CHECK (is_pattern (EndB - 299, 300, 1));
    CHECK (*AT (0x05FFFF) == 0 && *(EndB - 300) == 0);
    r = memcpy (A, EndB - 299, 300);
    CHECK (r == A && is_pattern (A, 300, 1) && *AT (0x04012C) == 0);
    /* a source ending at a bank's second-last byte, into the data bank and the stack */
    pattern (AT (0x06FFFE) - 63, 64, 9);
    CHECK (memcpy (Stat, AT (0x06FFFE) - 63, 64) == Stat && is_pattern (Stat, 64, 9));
    CHECK (memcpy (Local, Stat + 32, 32) == Local && is_pattern (Local, 32, 9 + 32 * 7));
    CHECK (memcpy (AT (0x070010), Local, 32) == AT (0x070010) && is_pattern (AT (0x070010), 32, 9 + 32 * 7));
    /* a byte, and none */
    CHECK (memcpy (AT (0x070100), Hello, 1) == AT (0x070100) && *AT (0x070100) == 'h' && *AT (0x070101) == 0);
    CHECK (memcpy (AT (0x070200), Hello, 0) == AT (0x070200) && *AT (0x070200) == 0);

    /* memmove: between banks; in one bank overlapping up (destination above) and down, to the bank's second-last
    ** byte; the same place; none
    */
    pattern (AT (0x041400), 200, 3);
    CHECK (memmove (AT (0x061400), AT (0x041400), 200) == AT (0x061400) && is_pattern (AT (0x061400), 200, 3));
    pattern (AT (0x06FF00), 200, 5);                            /* $06FF00-$06FFC7 */
    CHECK (memmove (AT (0x06FF37), AT (0x06FF00), 200) == AT (0x06FF37));   /* to $06FFFE, over itself */
    CHECK (is_pattern (AT (0x06FF37), 200, 5) && is_pattern (AT (0x06FF00), 0x37, 5));
    CHECK (*AT (0x06FFFF) == 0);
    pattern (AT (0x060137), 200, 11);
    CHECK (memmove (AT (0x060100), AT (0x060137), 200) == AT (0x060100));   /* down, over itself */
    CHECK (is_pattern (AT (0x060100), 200, 11) && *AT (0x0600FF) == 0);
    CHECK (is_pattern (AT (0x0601C8), 0x37, (unsigned char) (11 + 0x91 * 7)));
    CHECK (memmove (AT (0x060100), AT (0x060100), 50) == AT (0x060100) && is_pattern (AT (0x060100), 50, 11));
    CHECK (memmove (AT (0x070300), AT (0x060100), 0) == AT (0x070300) && *AT (0x070300) == 0);
    /* the same 16-bit address in two banks: not an overlap */
    pattern (AT (0x040800), 100, 13);
    pattern (AT (0x050800), 100, 17);
    CHECK (memmove (AT (0x050810), AT (0x040800), 100) == AT (0x050810) && is_pattern (AT (0x050810), 100, 13));
    CHECK (is_pattern (AT (0x050800), 16, 17) && is_pattern (AT (0x040800), 100, 13));

    /* memset: to bank 5's second-last byte, c's low byte; one byte; two; none */
    r = memset (EndB - 999, 0x1A7, 1000);
    CHECK (r == EndB - 999 && all (EndB - 999, 1000, 0xA7));
    CHECK (*AT (0x05FFFF) == 0 && *(EndB - 1000) != (char) 0xA7);
    CHECK (memset (AT (0x070400), 'x', 1) == AT (0x070400) && *AT (0x070400) == 'x' && *AT (0x070401) == 0);
    CHECK (memset (AT (0x070500), 'y', 2) == AT (0x070500) && all (AT (0x070500), 2, 'y') && *AT (0x070502) == 0);
    CHECK (memset (AT (0x070600), 'z', 0) == AT (0x070600) && *AT (0x070600) == 0);
    CHECK (memset (Local, 0, sizeof Local) == Local && all (Local, sizeof Local, 0));
    CHECK (memset (Stat, 0xEE, 10) == Stat && all (Stat, 10, 0xEE));

    /* memcmp: equal across banks, and the sign of the first difference as unsigned char */
    pattern (AT (0x040000), 300, 21);
    pattern (AT (0x05FFFE) - 299, 300, 21);
    CHECK (memcmp (AT (0x040000), AT (0x05FFFE) - 299, 300) == 0);
    *(AT (0x05FFFE)) = (char) 0x80;
    *(AT (0x040000) + 299) = 0x7F;
    CHECK (sign (memcmp (AT (0x040000), AT (0x05FFFE) - 299, 300)) < 0);
    CHECK (sign (memcmp (AT (0x05FFFE) - 299, AT (0x040000), 300)) > 0);
    CHECK (memcmp (AT (0x040000), AT (0x05FFFE) - 299, 299) == 0);
    CHECK (memcmp (Hello, AT (0x040000), 0) == 0);
    memcpy (Local, Hello, sizeof Hello);
    CHECK (memcmp (Local, Hello, sizeof Hello) == 0 && sign (memcmp (Local, Hello + 1, 2)) > 0);

    /* memchr: in another bank, a byte past 127, not there, n bytes only */
    pattern (AT (0x05FFFE) - 99, 100, 0);
    CHECK ((char*) memchr (AT (0x05FFFE) - 99, 0x18C, 100) == AT (0x05FFFE) - 99 + 20);     /* 20 * 7 = 0x8C */
    CHECK (memchr (AT (0x05FFFE) - 99, 0x8C, 20) == 0);
    CHECK ((char*) memchr (Hello, 'w', sizeof Hello) == Hello + 7);
    CHECK (memchr (Hello, 'w', 0) == 0);

    /* strlen: a string at a bank's start, one ending at its second-last byte (its 0 there) */
    memset (AT (0x070700), 0, 1);
    CHECK (strlen (AT (0x070700)) == 0);
    memset (AT (0x05FFFE) - 200, 'q', 200);
    *AT (0x05FFFE) = 0;
    CHECK (strlen (AT (0x05FFFE) - 200) == 200);
    CHECK (strlen (Hello) == 12);

    /* strnlen_s: a null pointer, a string in another bank ending at its second-last byte, cut at maxsize */
    CHECK (strnlen_s (0, 5) == 0);
    CHECK (strnlen_s (AT (0x05FFFE) - 200, 500) == 200 && strnlen_s (AT (0x05FFFE) - 200, 200) == 200);
    CHECK (strnlen_s (AT (0x05FFFE) - 200, 150) == 150 && strnlen_s (AT (0x070700), 3) == 0);
    CHECK (strnlen_s (Hello, 0) == 0 && strnlen_s (Hello, 12) == 12 && strnlen_s (Hello, 13) == 12);

    /* strcpy and strncpy: between banks; strncpy pads with 0, and leaves no 0 when the source is longer */
    CHECK (strcpy (AT (0x041000), Hello) == AT (0x041000) && memcmp (AT (0x041000), Hello, 13) == 0);
    CHECK (strcpy (Local, AT (0x041000)) == Local && strcmp (Local, Hello) == 0);
    memset (AT (0x061000), '#', 20);
    CHECK (strncpy (AT (0x061000), "abc", 8) == AT (0x061000));
    CHECK (memcmp (AT (0x061000), "abc\0\0\0\0\0##", 10) == 0);
    CHECK (strncpy (AT (0x061100), Hello, 5) == AT (0x061100) && memcmp (AT (0x061100), "hello", 5) == 0);
    CHECK (*AT (0x061105) == 0 && *AT (0x061104) == 'o');

    /* strcat and strncat: onto a string in another bank, ending at the bank's second-last byte */
    memset (AT (0x05FFFE) - 20, 0, 21);
    strcpy (AT (0x05FFFE) - 20, "ab");
    CHECK (strcat (AT (0x05FFFE) - 20, Hello) == AT (0x05FFFE) - 20);
    CHECK (strcmp (AT (0x05FFFE) - 20, "abhello, world") == 0);
    CHECK (strncat (AT (0x05FFFE) - 20, "XYZW", 3) == AT (0x05FFFE) - 20);
    CHECK (strcmp (AT (0x05FFFE) - 20, "abhello, worldXYZ") == 0 && strlen (AT (0x05FFFE) - 20) == 17);
    CHECK (strncat (AT (0x05FFFE) - 20, "!", 9) == AT (0x05FFFE) - 20 && strlen (AT (0x05FFFE) - 20) == 18);

    /* strcmp, strncmp, strcoll: the signs, bytes past 127 above the rest */
    strcpy (AT (0x041200), "abc\xff");
    strcpy (AT (0x061200), "abc\x01");
    CHECK (strcmp (AT (0x041200), AT (0x041200)) == 0);
    CHECK (sign (strcmp (AT (0x041200), AT (0x061200))) > 0);
    CHECK (sign (strcmp (AT (0x061200), AT (0x041200))) < 0);
    CHECK (sign (strcmp ("ab", AT (0x041200))) < 0 && sign (strcmp (AT (0x041200), "ab")) > 0);
    CHECK (strncmp (AT (0x041200), AT (0x061200), 3) == 0);
    CHECK (sign (strncmp (AT (0x041200), AT (0x061200), 4)) > 0);
    CHECK (sign (strncmp (AT (0x061200), AT (0x041200), 9)) < 0);
    CHECK (strncmp (AT (0x061200), "zz", 0) == 0);
    CHECK (strcoll (Hello, Hello) == 0 && sign (strcoll (AT (0x061200), AT (0x041200))) < 0);
    CHECK (sign (strcoll (AT (0x041200), AT (0x061200))) > 0);

    /* strxfrm: copies (the C locale), gives the length; with too little room, writes no more than n */
    memset (AT (0x061300), '#', 20);
    CHECK (strxfrm (AT (0x061300), Hello, 20) == 12 && strcmp (AT (0x061300), Hello) == 0);
    memset (AT (0x061380), '#', 20);
    CHECK (strxfrm (AT (0x061380), Hello, 4) == 12 && *AT (0x061384) == '#');

    /* strchr, strrchr: a byte past 127, the terminator, not there */
    strcpy (AT (0x05FFFE) - 10, "a\xe9" "bca\xe9" "b");
    r = AT (0x05FFFE) - 10;
    CHECK (strchr (r, 0xE9) == r + 1 && strrchr (r, 0xE9) == r + 5);
    CHECK (strchr (r, 'b') == r + 2 && strrchr (r, 'b') == r + 6);
    CHECK (strchr (r, 0) == r + 7 && strrchr (r, 0) == r + 7);
    CHECK (strchr (r, 'z') == 0 && strrchr (r, 'z') == 0);

    /* strspn, strcspn, strpbrk, strstr: the string in one bank, the set in another */
    strcpy (AT (0x041300), "aabbc-xyz\xf0");
    strcpy (AT (0x071200), "ba");
    CHECK (strspn (AT (0x041300), AT (0x071200)) == 4 && strspn (AT (0x041300), "") == 0);
    CHECK (strcspn (AT (0x041300), "-") == 5 && strcspn (AT (0x041300), "\xf0") == 9);
    CHECK (strcspn (AT (0x041300), "Q") == 10);
    CHECK (strpbrk (AT (0x041300), "zc") == AT (0x041300) + 4 && strpbrk (AT (0x041300), "Q") == 0);
    CHECK (strpbrk (AT (0x041300), "\xf0") == AT (0x041300) + 9);
    strcpy (AT (0x071300), "c-x");
    CHECK (strstr (AT (0x041300), AT (0x071300)) == AT (0x041300) + 4);
    CHECK (strstr (AT (0x041300), "xz") == 0 && strstr (AT (0x041300), "") == AT (0x041300));

    /* The runtime helpers */
    Si = -300; Sj = 7; Ui = 60000u; Uj = 7;
    CHECK (Si * Sj == -2100 && Ui * Uj == (unsigned) (60000ul * 7));
    CHECK (Si / Sj == -42 && Si % Sj == -6 && -Si / Sj == 42 && Si / -Sj == 42 && Si % -Sj == -6);
    CHECK (Ui / Uj == 8571 && Ui % Uj == 3);
    Sl = -3000000L; Sm = 7; Ul = 4000000000ul; Um = 70000ul;
    CHECK (Sl * Sm == -21000000L && Ul * Um == 4000000000ul * 70000ul);
    CHECK (Sl / Sm == -428571L && Sl % Sm == -3 && Sl / -Sm == 428571L && -Sl % Sm == 3);
    CHECK (Ul / Um == 57142ul && Ul % Um == 60000ul);
    Fp = twice;
    CHECK (Fp (21) == 42);

    n = Check;
    say ("free: ");
    saynum (n);
    say (" checks passed\n");
    return 0;
}

void test_irq (unsigned inmove)
{
    (void) inmove;
}

#else   /* IRQTEST */

#ifdef __OOCC_LARGE__
#define BIG 40000u
#else
#define BIG 7744u                       /* in bank 4's window, from its $0100; 64 past a multiple of 256 */
#endif

static unsigned Irqs;                   /* interrupts taken */
static unsigned Mid;                    /* of them, in the middle of a move (entry.s says which) */
static unsigned Bad;                    /* the handler's checks that failed */
static const char Ref[80] = {           /* what the handler moves: bytes past 127 among them */
    0x00, 0xFF, 0x01, 0xFE, 0x7F, 0x80, 0x55, 0xAA, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x90,
    0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0, 0x0F, 0x1F, 0x2F, 0x3F, 0x4F, 0x5F, 0x6F, 0x7F, 0x8F, 0x9F,
    0x11, 0x22, 0x33, 0x44, 0x66, 0x77, 0x88, 0x99, 0xBB, 0xCC, 0xDD, 0xEE, 0x12, 0x34, 0x56, 0x78,
    0x9A, 0xBC, 0xDE, 0xF1, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF, 0x02, 0x03, 0x04, 0x05, 0x06,
    0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0xFD, 0xFC, 0xFB, 0xFA, 0xF9, 0xF8, 0xF7, 0xF6
};

/* Each interrupt: memcpy from the data bank to bank 7's end; memcpy to bank 6, then memmove over itself up and back
** down; memset in bank 7; each checked by memcmp against Ref, or byte by byte
*/
void test_irq (unsigned inmove)
{
    unsigned char seed = (unsigned char) (Irqs * 3u + 1u);
    ++Irqs;
    if (inmove) {
        ++Mid;
    }
    if (memcpy (AT (0x07FFFE) - 63, Ref, 64) != AT (0x07FFFE) - 63 || memcmp (AT (0x07FFFE) - 63, Ref, 64) != 0) {
        ++Bad;
    }
    if (memcpy (AT (0x061500), Ref, 80) != AT (0x061500)) {
        ++Bad;
    }
    if (memmove (AT (0x061510), AT (0x061500), 64) != AT (0x061510) || memcmp (AT (0x061510), Ref, 64) != 0 ||
        memcmp (AT (0x061500), Ref, 16) != 0) {
        ++Bad;
    }
    if (memmove (AT (0x061500), AT (0x061510), 64) != AT (0x061500) || memcmp (AT (0x061500), Ref, 64) != 0) {
        ++Bad;
    }
    if (memset (AT (0x071400), seed, 40) != AT (0x071400) || !all (AT (0x071400), 40, seed) ||
        *AT (0x071428) != 0) {
        ++Bad;
    }
}

unsigned test_main (void)
{
    char* r;
    unsigned n;

    /* The source: a 256-byte pattern, doubled by memcpy to BIG bytes, before interrupts are on */
    pattern (AT (0x040100), 256, 77);
    for (n = 256; n < BIG; n += n <= BIG - n ? n : BIG - n) {
        memcpy (AT (0x040100) + n, AT (0x040100), n <= BIG - n ? n : BIG - n);
    }
    irq_on ();
    r = memcpy (AT (0x050100), AT (0x040100), BIG);
    irq_off ();
    CHECK (r == AT (0x050100));
    CHECK (memcmp (AT (0x050100), AT (0x040100), BIG) == 0);
    CHECK (is_pattern (AT (0x050100), 256, 77) && is_pattern (AT (0x050100) + (BIG - 64), 64, 77));
    CHECK (*AT (0x0500FF) == 0 && *(AT (0x050100) + BIG) == 0);
    CHECK (Irqs > 0);
    CHECK (Mid > 0);
    CHECK (Bad == 0);
    say ("free irq: ");
    saynum (Irqs);
    say (" interrupts, ");
    saynum (Mid);
    say (" in a move, their checks passed\n");
    return 0;
}

#endif
