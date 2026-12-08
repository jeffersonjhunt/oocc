/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, H3 (plans/rvalue-addr.md): a long bit-field past byte 0 of a struct that is no lvalue. The member's read
** checked that its offset plus its declared type's size (4, a long's) fit in the struct, so with
** struct { unsigned char c; unsigned long f : 21; }, 4 bytes, it stopped the compiler ("Check failed: Field.V.Offs +
** FieldSize <= StructSize"; UPSTREAM-BUGS.md). Natively a bit-field is checked by its bits. Checked: 20-, 21- and
** 31-bit long fields, signed and unsigned, at byte offsets 1 and 2, one past bit 0 of its byte, from a "?:" and a call
** (the 4-byte structs, carried in A and X) and from a "?:" (the larger ones, carried by their address), each compared
** with the same member of the named struct. A wrong one prints its line; all right: 42.
** Seen to fail against the compiler before the fix (main 884e97770), both models, plain and -O: each read of a field
** in byte 1 of a 4-byte struct (u21, s20, u3f's f), alone, stopped the compiler. Those at byte 2 (u12, s16), u3f's
** 3-bit a, and the larger structs' reads passed.
** expect: 42 */

#include <stdio.h>

struct u21 { unsigned char c; unsigned long f : 21; };              /* 4 bytes */
struct s20 { unsigned char c; signed long f : 20; };                /* 4 bytes */
struct u12 { unsigned char c[2]; unsigned long f : 12; };           /* 4 bytes, at byte 2 */
struct s16 { unsigned char c[2]; signed long f : 16; };             /* 4 bytes, at byte 2 */
struct u3f { unsigned char c; unsigned long a : 3; unsigned long f : 20; };  /* f past bit 0 of byte 1 */
struct u31 { unsigned char c; unsigned long f : 31; };              /* larger */
struct s31 { unsigned char c[2]; signed long f : 31; };             /* larger */

static struct u21 U21a = { 1, 0x1ABCDEL }, U21b = { 2, 5 };
static struct s20 S20a = { 3, -300000L }, S20b = { 4, 0x7FFFFL };
static struct u12 U12a = { { 5, 6 }, 0xFEDL }, U12b = { { 7, 8 }, 1 };
static struct s16 S16a = { { 9, 10 }, -32768L }, S16b = { { 11, 12 }, 32767L };
static struct u3f U3fa = { 13, 5, 0xABCDEL }, U3fb = { 14, 2, 3 };
static struct u31 U31a = { 15, 0x7EDCBA98L }, U31b = { 16, 1 };
static struct s31 S31a = { { 17, 18 }, -0x3EDCBA98L }, S31b = { { 19, 20 }, 0x3FFFFFFFL };

static volatile int one = 1, zero = 0;
static int bad;

static void chk(long got, long want, int line)
{
    if (got != want) {
        printf("line %d: %lx, expected %lx\n", line, (unsigned long) got, (unsigned long) want);
        bad = 1;
    }
}

static struct u21 fu21(void) { return U21a; }
static struct s20 fs20(void) { return S20a; }
static struct u12 fu12(void) { return U12a; }
static struct s16 fs16(void) { return S16b; }
static struct u3f fu3f(void) { return U3fa; }

int main(void)
{
    chk((one ? U21a : U21b).f, U21a.f, __LINE__);
    chk((zero ? U21a : U21b).f, U21b.f, __LINE__);
    chk(fu21().f, U21a.f, __LINE__);
    chk((one ? S20a : S20b).f, S20a.f, __LINE__);
    chk((zero ? S20a : S20b).f, S20b.f, __LINE__);
    chk(fs20().f, -300000L, __LINE__);
    chk((one ? U12a : U12b).f, U12a.f, __LINE__);
    chk(fu12().f, 0xFEDL, __LINE__);
    chk((one ? S16a : S16b).f, S16a.f, __LINE__);
    chk(fs16().f, 32767L, __LINE__);
    chk((one ? U3fa : U3fb).f, U3fa.f, __LINE__);
    chk((zero ? U3fa : U3fb).a, 2, __LINE__);
    chk(fu3f().f, 0xABCDEL, __LINE__);
    chk((one ? U31a : U31b).f, U31a.f, __LINE__);
    chk((one ? S31a : S31b).f, -0x3EDCBA98L, __LINE__);
    chk((zero ? S31a : S31b).f, 0x3FFFFFFFL, __LINE__);
    return bad? 1 : 42;
}
