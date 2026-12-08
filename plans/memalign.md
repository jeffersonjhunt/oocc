# posix_memalign's arena test, and the heap's docs (lean start review L1, L2) — plan

The owner's go: "as recommended" on 2026-12-07, answering the lean start review. L1 and L2 are fixed as a small
unit of their own, straight after the lean start merged (b8fa80071), and before the unused-variable warning. L3 is
accepted. Tier `undeployed`, class `behaviour`. One branch (`fix/memalign`), both gates (x86-64 on ren), one
narrow review.

## L1: posix_memalign treats a block of its own as an arena block

- `posix_memalign` (libsrc/native816/oodos/heap.c) asks `malloc` for `Room = Size + Align + HDR + MIN_BLOCK`
  bytes in an arena when `Room <= ARENA_BYTES - sizeof (Arena) - 2`.
- But `malloc` makes that decision on `BlockSize (Room)`, which adds the header and rounds up. For a Room of 4081
  or 4082, `BlockSize` is 4084, past the limit, so `malloc` returns a block of its own.
- `ArenaOf (Raw)` is then 0. `Trim` overwrites the block's OWN_MARK and `Release (0, ...)` writes through a null
  Arena: `$00:0004`, in OODOS's bank 0. The later `free` leaks the block.
- The review's repro: under OODOS, `posix_memalign (&a, 2, 4072)` gives `((unsigned*) a)[-1]` = 4074, not 1.
- The cause is confirmed in the code (heap.c:402-420 against 241). main has the bug too. It is oocc's own code,
  not upstream's.
- **The fix:** `posix_memalign` makes its decision on the same test as `malloc`: `BlockSize (Room) == 0`, or
  `BlockSize (Room) > ARENA_BYTES - sizeof (Arena) - 2`, sends the request to `Own`.
- **Checks:** an OODOS program calls `posix_memalign` at every Size from about 4060 to 4100, with alignments 2, 4,
  16 and 256. For each block it checks that:
  - the alignment is right;
  - the whole block can be written;
  - `free` gives the memory back (a second allocation of the same size succeeds many times over);
  - nothing in bank 0's low page changed.

  It must be seen to fail against today's heap.c.

## L2: the heap's docs

- doc/oodos.md says malloc takes memory "4 KB at a time". Since the lean start, it steps down to 8, 4, 2 or 1
  pages in the data bank when 4 KB isn't free there.
- heap.c's header comment has a sentence far past the line width.

## The owner's answers (2026-12-07)

"as recommended": fix L1 and L2 as above; accept L3 (the large-model exception for bss-name-decl).
