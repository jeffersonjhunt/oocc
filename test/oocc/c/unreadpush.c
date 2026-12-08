/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the r0 pointer stage (plans/r0-pointer.md, found on the way): -O's UnreadPush (src/cc65/codeopt816.c)
** removes a word pushed and pulled again unread (a long pushed for an operation that reads only its low word, its
** high word pulled into X and dropped), the n,s operands above it made two less. Longs XORed, ANDed, ORed and
** added where only the low byte or word is kept (the CRC-32C step, a table indexed by (crc ^ *p++) & 0xFF) and
** where the high word is read (so the push must stay), between other locals and pushes, and stores through a
** pointer (whose pushed address is pulled and used). Each check returns its own number; all pass: 42.
** Seen to fail with -O against compilers broken in a scratch copy (plans/r0-pointer.md, progress): the n,s above
** the word left as they were (1), the word removed though an operand reads it (1), and the pull removed though
** its register is read after (7 in the small model, 6 in the large). The pass as first made counted an 8-bit PHA
** as a word, paired it with a 16-bit pull, and left the stack a byte off: the char locals' checks (8, 9) crashed
** (255) in both models with -O against that compiler, its source as committed in 70c6d858b.
** expect: 42 */

static const unsigned long tab[8] = { 0x00000000UL, 0xF26B8303UL, 0xE13B70F7UL, 0x1350F3F4UL,
                                      0xC79A971FUL, 0x35F1141CUL, 0x26A1E7E8UL, 0xD4CA64EBUL };

static unsigned long crc8(unsigned long crc, const unsigned char *p, unsigned n)
{
    crc = ~crc;
    while (n--)
        crc = (crc >> 3) ^ tab[(crc ^ *p++) & 7];
    return ~crc;
}
static unsigned lowxor(unsigned long a, unsigned long b, unsigned c) { return (unsigned) ((a ^ b) & 0xFF) + c; }
static unsigned lowadd(unsigned long a, unsigned long b, unsigned c) { return (unsigned) (a + b) + c; }
static unsigned long highxor(unsigned long a, unsigned long b) { return (a ^ b) >> 8; }
static unsigned mixed(unsigned long a, unsigned long b, unsigned long c)
{
    unsigned x = (unsigned) ((a | b) & 0xFFFF);
    unsigned y = (unsigned) (((b ^ c) >> 16) & 0xFF);
    return x - y + (unsigned) (a & c);
}
static void put(unsigned char *p, unsigned long a, unsigned long b, int i) { p[i] = (unsigned char) (a ^ b); }
/* chars given their values: each pushed with A 8 bits wide (sep #$20; pha; rep #$20), a byte, not a word, so the
** epilogue's 16-bit pull is no pair for it (the review's F1) */
static short charloc(short x) { char a = 1; char b = 2; return x + 1; }
static short charsplit(short x) { unsigned char lo = x; unsigned char hi = x >> 8; return x * 2 + 2; }

int main(void)
{
    static const unsigned char msg[] = "the r0 pointer stage";
    unsigned char buf[4];
    unsigned long c = crc8 (0, msg, sizeof msg - 1);
    unsigned long d = crc8 (0x12345678UL, msg, 5);
    if (c != 0xE79ED30EUL) return 1;
    if (d != 0xE6817D72UL) return 2;
    if (lowxor (0x12345678UL, 0x0F0F0F0FUL, 3) != 0x77 + 3) return 3;
    if (highxor (0x12345678UL, 0x0F0F0F0FUL) != 0x1D3B59UL) return 4;
    if (lowadd (0x1234FFFFUL, 0x00010002UL, 5) != 0x0001 + 5) return 5;
    put (buf, 0x11223344UL, 0x01020304UL, 2);
    if (buf[2] != 0x40) return 6;
    if (mixed (0x12340F00UL, 0x0000F00FUL, 0x00AB0F0FUL) != (unsigned) (0xFF0FU - 0xAB + 0x0F00U)) return 7;
    if (charloc (41) != 42) return 8;
    if (charsplit (20) != 42) return 9;
    return 42;
}
