# posix_memalign's arena test, and the heap's docs (lean start review L1, L2) — plan

The owner's go: "as recommended" on 2026-12-07, answering the lean start review. L1 and L2 are fixed as a small
unit of their own, straight after the lean start merged (b8fa80071), and before the unused-variable warning. L3 is
accepted. Tier `undeployed`, class `behaviour`. One branch (`fix/memalign`), both gates (x86-64 on the build host), one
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

## Progress

**Built on `fix/memalign`** (2026-12-07), off main b8fa80071: 4e01800f2.

- **L1.** `malloc` and `posix_memalign` both ask `ArenaNeed`: the arena block that holds the bytes, or 0 if they are
  a block of its own's (`BlockSize`, then `ARENA_BYTES - sizeof (Arena) - 2`). It takes an `unsigned long`, so that
  `posix_memalign`'s `Room` past 64K isn't cut to a `size_t` (16 bits) on its way to `BlockSize`.
- **The other callers.** `ArenaOf`'s are `free` and `realloc`; both reach it only for a block whose mark isn't
  `OWN_MARK`, which `malloc` (and now `posix_memalign`) only gives in an arena. `realloc`'s paths keep a block within
  its arena (it trims, or grows into the free block after it) or move it by `malloc`. No other mismatch was found.
- **The check:** `test/oodos/lean/memalign.c`, run by `test/oodos/run.sh` (LEAN/MEMALIGN.816, 20 runs) against the
  host's build. At alignments 2, 4, 16 and 256, every Size from 4060 to 4100, and also every Size that with the
  alignment makes 4060 to 4100: in the plan's range only 2 and 4 reach the edge (Size + Align of 4073 or 4074). Each
  block is checked aligned, written and read back, and freed, then taken and freed 20 times more: OODOS's free pages
  (MEM_INFO), the program's blocks and the arenas' free bytes must then be as after the first `free`. Bank 0's low
  page ($00:0000-$00:00FF) can be read by a program, and must not change. The host's build asks for at least a
  pointer's alignment (glibc refuses 2 and 4).
- **Seen to fail** against b8fa80071's heap.c: at 2 (4071, 4072), 4 (4069, 4070), 16 (4057, 4058) and 256 (3817)
  free() didn't give the memory back, and bank 0's low page changed at the first (2, 4071).
- **L2.** doc/oodos.md: 4 KB at a time, or less in the data bank (16, 8, 4, 2 or 1 pages). heap.c's header comment is
  reflowed to its width.
- **Checks:** test/oodos/run.sh, 20 runs, COM1 the host's. test/oodos/suites.sh, all of it: test/val 281 passed,
  0 failed, 30 not run, 7 as expected failures; test/ref 54 passed, 0 failed, 7 not run. test/oocc/pdclib.sh has no
  OODOS configuration (heap.c is only in oodos.lib), so it doesn't apply.
- **The gates**, on 4e01800f2: `oocc ci PASSED: 4e01800f2 on aarch64` (local, 284 s) and `oocc ci PASSED: 4e01800f2
  on x86_64` (the x86-64 build host, 337 s).

## The review

The change is small (one function, `ArenaNeed`, through which `malloc` and `posix_memalign` now both decide), so it
was read by the owner's agent instead of a separate reviewer; the owner's answer was to fix it as a small unit with
its gates and merge. Left for the owner: `__heapmaxavail` can report a free arena block size that `malloc` then
places as a block of its own (a 4084-byte free block reports 4082, which goes to Own): no corruption, but `malloc`
may fail for a size `__heapmaxavail` said it could meet.
