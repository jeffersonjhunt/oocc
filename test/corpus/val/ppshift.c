/*
  Test of bitwise-shift in preprocessor expressions.

  Note: #if is evaluated in 64 bits, intmax_t, as C99 says. (oocc#123, code
  review CR-1: it was 32 bits; the cases at 64 below were at 32, and the
  cases of shifts by 32 that don't overflow are new.)
*/

/* Signed lhs */
#if 1 << 16 != 0x00010000
#error 1 << 16 != 0x00010000
#endif

#if 0x00010000 << -16 != 1
#error 0x00010000 << -16 != 1
#endif

#if 0x10000 >> 16 != 1
#error 0x10000 >> 16 != 1
#endif

#if 1 >> -16 != 0x10000
#error 1 >> -16 != 0x10000
#endif

#if 1 << 32 != 0x100000000
#error 1 << 32 != 0x100000000
#endif

#if 0x100000000 >> 32 != 1
#error 0x100000000 >> 32 != 1
#endif

#if 1 << 64 != 0
#error 1 << 64 != 0
#endif

#if 1 << -64 != 0
#error 1 << -64 != 0
#endif

#if 1 >> 64 != 0
#error 1 >> 64 != 0
#endif

#if 1 >> -64 != 0
#error 1 >> -64 != 0
#endif

#if -1 << 64 != 0
#error -1 << 64 != 0
#endif

#if -1 << -64 != -1
#error -1 << -64 != -1
#endif

#if -1 >> 64 != -1
#error -1 >> 64 != -1
#endif

#if -1 >> -64 != 0
#error -1 >> -64 != 0
#endif

/* NOTE: 2147483648 is an UNSIGNED integer! */
#if -1 << 2147483648 != 0
#error -1 << 2147483648 != 0
#endif

/* NOTE: -2147483648 is also an UNSIGNED integer! */
#if -1 << -2147483648 != 0
#error -1 << -2147483648 != 0
#endif

#if -1 << (-2147483647 - 1) != -1
#error -1 << (-2147483647 - 1) != -1
#endif

/* NOTE: 2147483648 is an UNSIGNED integer! */
#if -1 >> 2147483648 != -1
#error -1 >> 2147483648 != -1
#endif

/* NOTE: -2147483648 is also an UNSIGNED integer! */
#if -1 >> -2147483648 != -1
#error -1 >> -2147483648 != 0
#endif

#if -1 >> (-2147483647 - 1) != 0
#error -1 >> (-2147483647 - 1) != 0
#endif

/* Unsigned lhs */
#if 1U << 16 != 0x00010000
#error 1U << 16 != 0x00010000
#endif

#if 0x80000000U << -16 != 0x8000
#error 0x80000000U << -16 != 0x8000
#endif

#if 0x80000000U >> 16 != 0x8000
#error 0x80000000U >> 16 != 0x8000
#endif

#if 1U >> -16 != 0x10000
#error 1U >> -16 != 0x10000
#endif

#if -1U << 32 != 0xFFFFFFFF00000000
#error -1U << 32 != 0xFFFFFFFF00000000
#endif

#if -1U >> 32 != 0xFFFFFFFF
#error -1U >> 32 != 0xFFFFFFFF
#endif

#if -1U << 64 != 0
#error -1U << 64 != 0
#endif

#if -1U << -64 != 0
#error -1U << -64 != 0
#endif

#if -1U >> 64 != 0
#error -1U >> 64 != 0
#endif

#if -1U >> -64 != 0
#error -1U >> -64 != 0
#endif

int main(void)
{
    return 0;
}
