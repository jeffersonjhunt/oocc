# `_heapmaxavail` on OODOS reports only what malloc can give — plan

The owner's go: "as recommended" on 2026-12-07, after the posix_memalign fix merged (761be085b). This is a tiny
unit of its own, built in parallel with the unused-variable warning. Tier `undeployed`, class `behaviour`. One
branch (`fix/heapmaxavail`), both gates (x86-64 on ren). The owner's agent reads the diff instead of a separate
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
  size of the largest block that may be allocated from the heap using malloc" — cc65's takes the largest free block
  or the heap's untouched top, less the 2-byte header: a request malloc can meet. `_heapmemavail`: "the total number
  of bytes available on the heap", its free blocks' whole sizes (headers included) and the untouched top; its doc
  says malloc may still fail for less, since the bytes needn't be in one block. It is a total, not a request.
- **The fix** (libsrc/native816/oodos/heap.c). `_heapmaxavail` is now the largest Size whose `ArenaNeed` is not 0 and
  fits a free arena block: each free block is capped at `ARENA_MAX` (ArenaNeed's limit, `ARENA_BYTES - sizeof
  (Arena) - 2`, now named and used by both), less the header. It no longer adds a block of its own from OODOS's
  longest free run (MEM_INFO's `largest1`): that is memory malloc has yet to ask OODOS for, so `malloc` of it grew
  the program's blocks and could fail (by reading, not run: a longest run of 1 page outside the data bank reported
  249, which `malloc` would put in a new 16-page arena). With no arena yet, or none with a free block, it reports 0.
  `_heapmemavail` is unchanged, the arenas' free bytes with headers, as cc65's; its comment now says it is a total
  and counts none of OODOS's memory. No other size is reported (`_heapblocksize` and `_heapadd` aren't in
  oodos.lib).
- **The check**: test/oodos/lean/heapmax.c, HEAPMAX.816 in test/oodos/run.sh's list (21 runs). Its first step,
  `malloc (4000)` then `free`, leaves one 16-page arena whose free block is 4,084 bytes (it says so if not); then 48
  steps of `malloc` (1 to 5,000 bytes, some blocks of their own) and `free`, and all freed at the end. After each,
  `malloc (_heapmaxavail ())` must not grow MEM_INFO's `blocks`, and `malloc` of a byte more must (it is the
  largest). The host's build prints the same line.
- **Seen to fail**: against the old heap.c, `_heapmaxavail` was 65,529 (OODOS's run) and every step asked OODOS for a
  block; with only the OODOS part taken out, step 0 reported 4,082 and `malloc` of it asked OODOS for a block (the
  4,084-byte case), as did steps 4 and 6 on. With the fix less 2 bytes, step 0's "a byte more" was met from the free
  blocks: not the largest.
- **Results** (cff7463d5): test/oodos/run.sh, 21 runs, COM1 the host's; the full test/oodos/suites.sh, test/val 281
  passed, 0 failed, 30 not run (listed), 7 run as expected failures, test/ref 54 passed, 0 failed, 7 not run (listed).
  Gates: ci/check.sh on aarch64 PASSED (4m38s); ci/remote.sh on ren, x86_64, PASSED (5m41s).
