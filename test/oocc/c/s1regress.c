/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(c): the regressions S1 found in other compilers (BRIEF.md): 32-bit ~ and negation; masking a 32-bit
** value to a byte; unsigned 32-bit constant compares at and above 0x80000000; a loop mixing int with uint16_t
** when int is 16 bits. Each check returns its own number; all pass: 42. expect: 42 */
typedef unsigned short uint16_t;
typedef unsigned long uint32_t;

uint32_t x = 0x12345678UL;
uint32_t hi = 0x80000000UL, above = 0xC0000001UL, below = 0x7FFFFFFFUL;
long sl = 0x00010000L;
uint16_t n = 5;

static unsigned char low_byte(uint32_t v) { return (unsigned char) (v & 0xFF); }

int main(void)
{
    int i, count;
    if (~x != 0xEDCBA987UL) return 1;
    if (-sl != -65536L || (uint32_t) -sl != 0xFFFF0000UL) return 2;
    if (~0UL - x != 0xEDCBA987UL) return 3;
    if (low_byte(x) != 0x78 || (x & 0xFF) != 0x78 || (unsigned char) (x >> 24) != 0x12) return 4;
    if ((x & 0xFF00) != 0x5600) return 5;
    if (!(hi >= 0x80000000UL) || !(above > 0x80000000UL) || below >= 0x80000000UL) return 6;
    if (!(hi == 0x80000000UL) || !(above >= 0xC0000001UL) || above > 0xC0000001UL) return 7;
    if (!(below < 0x80000000UL) || hi < 0x80000000UL) return 8;
    /* int against uint16_t: with a 16-bit int the int is converted to unsigned */
    i = -1;
    if (i < n) return 9;
    count = 0;
    for (i = 0; i < n; ++i) ++count;
    if (count != 5) return 10;
    count = 0;
    for (i = n - 1; i >= 0; --i) ++count;
    if (count != 5 || i != -1) return 11;
    return 42;
}
