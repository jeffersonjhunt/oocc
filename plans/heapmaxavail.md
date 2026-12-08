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
