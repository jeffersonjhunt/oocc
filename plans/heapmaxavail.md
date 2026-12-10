# `_heapmaxavail` on OODOS reports only what malloc can give — plan

The owner's go: "as recommended" on 2026-12-07, after the posix_memalign fix merged (761be085b). This is a tiny
unit of its own, built in parallel with the unused-variable warning. Tier `undeployed`, class `behaviour`. One
branch (`fix/heapmaxavail`), both gates (x86-64 on the build host). The owner's agent reads the diff instead of a separate
review, as for posix_memalign.

## The bug

- `_heapmaxavail` (libsrc/native816/oodos/heap.c) reports the largest free arena block's usable size.
- `malloc` decides by `ArenaNeed`, which adds the 2-byte header, rounds, and sends anything past
  `ARENA_BYTES - sizeof (Arena) - 2` to a block of its own.
- So `_heapmaxavail` can report a size the arenas can't hold. A 4,084-byte free block reports 4,082, and
  `malloc (4082)` then asks OODOS for a block of its own. If OODOS has no memory left, malloc fails for a size the
  heap said was available.
- Nothing is corrupted.

## The fix

`_heapmaxavail` reports the largest Size for which `ArenaNeed (Size)` is non-zero and fits a free block. Also check
`_heapmemavail` and any other size the heap reports against the same rule, and say what each is meant to report:
cc65's documented meaning is "the largest block malloc can satisfy without asking for more".

## Check

An OODOS program checks that, after a range of allocations and frees, `malloc (_heapmaxavail ())` succeeds without
the program's OODOS block count growing. It must be seen to fail against today's heap.c.

## The owner's answers (2026-12-07)

"as recommended": fix it now, as a tiny unit of its own.

## The corrected fact and the owner's answer (2026-12-07)

The plan's paraphrase of cc65's doc, "the largest block malloc can satisfy without asking for more", was wrong.
doc/funcref.sgml says `_heapmaxavail` returns "the size of the largest block that may be allocated from the heap
using malloc". Under OODOS, malloc may ask OODOS for memory (a new arena, or a block of its own), so the two differ.
The first fix (cff7463d5) followed the paraphrase and reported only the arenas' free blocks.

The owner's answer: "as recommended": keep cc65's meaning and fix only the bug. `_heapmaxavail` reports the largest
Size malloc can deliver now, the largest of:

- a Size whose `ArenaNeed` is not 0 and that fits a free block of an arena malloc has;
- a Size up to `ARENA_MAX - HDR` that a new arena would hold, if OODOS can give one as `NewArena` takes it (the data
  bank's 16, 8, 4, 2 or 1 pages while they hold it, else 16 pages anywhere);
- a Size past the arena limit, which malloc gives a block of its own, if OODOS's longest free run within a bank
  (MEM_INFO) holds it with Own's header, within Own's limits.

A Size malloc would send where it can't be held (the old 4,084-byte case) is never reported.

## Progress

- **What each reports** (doc/funcref.sgml; libsrc/common/_heapmaxavail.s, _heapmemavail.s). `_heapmaxavail`: "the
  size of the largest block that may be allocated from the heap using malloc"; cc65's takes the largest free block
  or the heap's untouched top, less the 2-byte header. `_heapmemavail`: "the total number of bytes available on the
  heap", its free blocks' whole sizes (headers included) and the untouched top; its doc says malloc may still fail
  for less. It is a total, not a request: ours, the arenas' free bytes with headers, is unchanged (its comment now
  says so). oodos.lib reports no other size (`_heapblocksize` and `_heapadd` aren't in it).
- **The first fix** (cff7463d5) followed the plan's wrong paraphrase: the arenas' free blocks only, capped at
  `ARENA_MAX`. Both gates passed on it, but it was not cc65's meaning (above).
- **The fix, by the owner's answer** (119b95053, libsrc/native816/oodos/heap.c). `_heapmaxavail` is the largest of:
  - an arena's free block, capped at `ARENA_MAX` (ArenaNeed's limit, now named), less the header;
  - a new arena: NewArena's choice of pages is `ArenaPages` now, and `_heapmaxavail` calls it as malloc would, for
    `ARENA_MAX` (16 pages, in the data bank or anywhere) and if that fails for the smallest block (the data bank's
    step-down), gives the pages back, and counts `ArenaRoom (pages) - HDR`;
  - a block of its own: MEM_INFO's `largest1` pages less Own's header and last byte, only if `ArenaNeed` sends that
    Size to a block of its own (a run of 15 pages gave 3,833, which malloc puts in an arena).
- **The boundary.** An arena Size is even, and a byte more needs a block 2 bytes larger, which no free block, new
  arena or (below 4,081) own block can give; 4,080 plus one is 4,081, a block of its own of 16 pages, which the Own
  term would have reported (4,089) had OODOS a run of 16; and an own Size fills the run to its last byte, so a byte
  more needs a page more. So at every check malloc of a byte more must fail, with no exception.
- **The check**: test/oodos/lean/heapmax.c, HEAPMAX.816 in test/oodos/run.sh's list (21 runs). At each check,
  `_heapmaxavail` must keep no OODOS block, malloc of a byte more must fail, then malloc of it must succeed. Checked
  after `malloc (4000)` and `free` (one 16-page arena, its free block 4,084 bytes: the program says so if not), 48
  steps of malloc (1 to 5,000 bytes) and free, all freed; then with all of OODOS's memory taken by MEM_ALLOC (4,080
  expected: the 4,084-byte block), the arenas filled (0), up to 8 of the data bank's pages given back (a stepped-down
  arena's), a free run of 16 pages (4,089, a block of its own) and of 15.
- **Seen to fail**: with main's heap.c (761be085b), "OODOS's memory taken, _heapmaxavail 4082: malloc of it failed",
  and so on through the 15-page run; with cff7463d5's, "malloc of a byte more succeeded: not the largest" (4,080
  then 4,081 as a block of its own), and 0 and 240 where 240 and 4,089 were expected; with the Own term not limited
  to Sizes ArenaNeed sends there, 1,785 at the data bank's pages and 3,833 at the 15-page run, malloc of each
  failing.
- **Results** (119b95053): test/oodos/run.sh, 21 runs, COM1 the host's; the full test/oodos/suites.sh, test/val 281
  passed, 0 failed, 30 not run (listed), 7 run as expected failures, test/ref 54 passed, 0 failed, 7 not run (listed).
  Gates: ci/check.sh on aarch64 PASSED (4m30s); ci/remote.sh on the x86-64 build host, PASSED (5m37s).
