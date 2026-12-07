# A `?:` as a store's address, array members of struct rvalues, and the rest of N4's review (H1-H6) — plan

The owner's go: "as recommended" on 2026-12-07 to the struct-rvalue review. That unit merged (884e97770). H1-H6
are a unit of their own, before the lean start. Tier `undeployed`, class `behaviour`. One branch
(`fix/rvalue-addr`), both gates (x86-64 on ren), one adversarial review.

All of them except H5 are upstream bugs, also on the 6502. They are fixed natively. The 6502 targets keep upstream's
behaviour until the review after oocc 1.0. The goal for 1.0 is no known bugs in the native compiler.

## H1 (high): a `?:` used only as an address is never loaded

```c
*(one ? &a : &b) = 5;            /* stores through one's value: gcc 5 0, oocc 0 0 */
(one ? &s1 : &s2)->y = 9;
(one ? pa : pb)[1] = 7;
++*(one ? &a : &b);
```

- An expression statement is parsed with `E_NEED_NONE`, because its value is thrown away (stmt.c:742). The flag
  is passed down through `*`, `->`, `[]`, `.`, `++`/`--` and an assignment's left side, until it reaches the
  `?:`. hieQuest then doesn't load the arms. But the operator above the `?:` still uses the `?:`'s value as an
  address.
- `for`'s first and third clauses are parsed the same way (stmt.c:568 and 598), so
  `for (...; ...; *(c ? &a : &b) += 1)` has the bug too.
- Used as a value, it's right: `r = (*(c ? &b : &a) = 5)`.
- **The fix, natively (question 1):** a `?:` loads its arms unless it is the whole expression: an expression
  statement or a `for` clause. Any operator above it means its value is used.
- **The search:** besides hieQuest, check every other place that looks at `E_NEED_NONE`, to see whether it can
  drop a value an outer operator uses: `&&`, `||` and the comma.
- **Checks:** each form above, in a statement, a `for` clause, nested inside another `?:`, and with a struct
  rvalue (`*(one ? s1 : s2).p = 2`, `(one ? s1 : s2).self->y = 3`). Both models, plain and `-O`, against gcc. Each
  is seen to fail on main.

## H2 (high): an array member of a small struct rvalue

```c
struct a4 { unsigned char arr[4]; } A = {{1,2,3,4}}, B;
(one ? A : B).arr[2]             /* gcc 3, oocc 0 (small) or 29 (large) */
union { unsigned long l; unsigned char b[4]; } mk(unsigned long);
mk(0x11223344UL).b[0]            /* gcc 0x44, oocc 0 */
```

- A 1-, 2- or 4-byte struct or union is carried in A/X. An array member of one is indexed as if that value were
  an address.
- **The fix, natively:** an array member of a carried struct puts the struct in a temporary on the stack. Its
  address is then the base, as for any other array.
  - In the large model the stack is in bank 0, so that base needs bank 0, not the data bank: spec 9.3's rule for
    the address of a local.
  - The temporary lives until the end of the full expression.
- **Checks:** a `char[4]` and an `int[2]` member, from a `?:` and from a call, indexed by a constant and by a
  variable, read and passed as a pointer to a function that reads it. Both models, plain and `-O`, against gcc.

## H3 (medium): a `long` bit-field past byte 0 of a 4-byte struct stops the compiler

- `struct s { unsigned char c; unsigned long f : 21; }` is 4 bytes. `(one ? A : B).f` fails the check
  `Field.V.Offs + FieldSize <= StructSize`: offset 1 plus a 4-byte `long` is past 4.
- **The fix:** for a bit-field, the check compares its bits, `BitOffs + Width <= StructSize * 8`, and not the size
  of its declared type. The extraction is checked so it reads only bytes inside the struct.
- **Checks:** that struct, and 20-bit and 31-bit `long` fields at byte offsets 1 and 2, against gcc.

## H4 (low): `(c ? s1 : s2) = t` crashes after its error

- **The fix:** after the "Assignment to rvalue" error, the struct copy is skipped, as the `&` path now does.
- **Check:** in `test/oocc/err`, with one error and no internal error.

## H5 (low, from N4): `sizeof` of a bit-field from a struct rvalue

- **The fix:** `sizeof((one ? B : C).bf)` is refused again ("Cannot apply sizeof to bit-field"). `sizeof` checks
  the member's declared type before the conversion.
- **Check:** in `test/oocc/err`.

## H6 (low): `&` of an array member of a struct rvalue, and a plain comma as an lvalue

- **The fix:** `&(c ? s1 : s2).arr` and `&(x, s1).arr` are refused, as the owner's answer 2 on N4 already says for
  `&` of such a member. `(c, x) = 5`, `(c, x)++` and `&(c, x)` are refused too: a comma's result is never an lvalue
  (C 6.5.17).
- **Check:** `test/oocc/err` cases, with must-compile counterparts that read the same expressions.

## For oodos (through the owner, now)

The pin abff4c2a2, and every oocc before it, has H1 and H2. Until this unit merges, code built with oocc should
avoid:

- a `?:` as a store's address in a statement of its own (`*(c ? &a : &b) = x;`, `(c ? p : q)->m = x;`);
- indexing an array member of a 1-, 2- or 4-byte struct or union that a function or a `?:` returned.

vbcc builds aren't affected.

## Questions for the owner

1. **How far H1's fix reaches.**
   - **Recommended:** a `?:` loads its arms unless it is the whole of an expression statement or a `for` clause.
     That is simple and certain: anything that uses its value gets a loaded value. The only cost is in rare forms
     like `(c ? a : b), x;`, which are dead code anyway.
   - The alternative is to set "value needed" at each operator that takes an address. That's slightly smaller code
     in those rare forms, but it needs one change at each of six places, and one missed is the same bug.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-07)

"as recommended"

1. A `?:` loads its arms unless it is the whole of an expression statement or of a `for` clause.
