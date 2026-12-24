/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#173: under --int-enums, an enum with a constant outside int's range can't be int: it keeps the type the
** default gives it, and warns, on each line marked WARN. test/oocc/run.sh compiles this with --int-enums, requiring
** those warnings and no other message, and without it, requiring no message at all. */
enum fits {f0 = -32767 - 1, f1 = 32767};
enum uwide {u0, u1 = 40000U};                   /* WARN */
enum lwide {l1 = 5, l0 = -40000L};              /* WARN */
enum ulong {g0, g1 = 0x10000UL};                /* WARN */
#pragma int-enums (push, off)
enum quiet {q0, q1 = 40000U};
#pragma int-enums (pop)
_Static_assert (sizeof (enum uwide) == 2, "uwide keeps unsigned int");
_Static_assert (sizeof (enum lwide) == 4, "lwide keeps long");
_Static_assert (sizeof (enum ulong) == 4, "ulong keeps unsigned long");
_Static_assert ((enum uwide) 0 - 1 > 0, "uwide is unsigned");
int x;
