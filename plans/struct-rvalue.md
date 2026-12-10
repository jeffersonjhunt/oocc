# Struct rvalues: a byte member read as 16 bits, and stores through a non-lvalue (N4) — plan

The owner's go: "as recommended" on 2026-12-07 to the upstream fixes' second review. Its finding N4 is fixed as a
unit of its own, straight after that unit merged (abff4c2a2), and before the lean start. Tier `undeployed`, class
`behaviour`. One branch (`fix/struct-rvalue`), both gates (x86-64 on the build host), one adversarial review.

Both bugs are upstream's, and the 6502 targets have them too. They are fixed natively. The 6502 targets keep
upstream's behaviour until the review after oocc 1.0. The goal for 1.0 is no known bugs in the native compiler.

## (a) A byte member of a small struct rvalue is read as 16 bits

```c
struct s2 { unsigned char a, b; } G1 = { 0x18, 0x6c }, G2;
(one ? G1 : G2).a        /* 0x6c18, not 0x18 */
struct s4c { unsigned char a, b, c, d; } K1 = { 1, 2, 3, 4 }, K2;
(one ? K1 : K2).a        /* 0x201, not 1; .b 0x302; .c 0x403; .d 4 */
```

- A struct of 1, 2 or 4 bytes is carried as a basic type: in A, or in A and X. A member of that struct is taken by
  shifting the value down to the member's offset. That shift leaves the higher bytes in place, so a `char` member
  comes back with its neighbour in the high byte.
- `rk().a`, a member of a function's struct result, is the same. An `int` member is right.
- The review's probe is /tmp/claude-1000/s/128337959258/scratchpad/rv3/p/s24.c. gcc prints
  `18 6c | 1111 2222 | 1 2 3 4`, and run816 prints `6c18 6c | 1111 2222 | 201 302 403 4` (both models; main the
  same).
- **The fix, natively:** after the shift, extend or truncate the value to the member's type, zero- or sign-extending
  a `char` as its signedness says. This applies to every member type narrower than the carried value: `char`,
  `signed char`, `int` from a 4-byte struct, and a bit-field, whose mask is checked.

## (b) A member of a struct rvalue is accepted as an lvalue

```c
struct s6 { long x; int y; } s1, s2;
(c ? s1 : s2).y = 5;     /* accepted; stores through the stack slot as if it were a pointer */
(c ? s1 : s2).y++;       /* the same */
```

- C requires a diagnostic here (6.5.16: the left operand must be a modifiable lvalue; 6.5.2.3: a member of a
  non-lvalue is not an lvalue).
- For a 4-byte struct, cc65 already refuses it ("Assignment to rvalue"). For larger structs it accepts it, because
  the arms aren't loaded when the result isn't needed.
- **The fix, natively:** a member of a struct rvalue is an rvalue. An assignment, compound assignment, `++`, `--` or
  `&` on it is refused with cc65's existing messages.

## Checks

- `test/oocc/c`, both models, plain and `-O`, each seen to fail against main abff4c2a2.
- **(a):**
  - struct rvalues of 1, 2, 3, 4, 5 and 8 bytes, from a `?:`, from a function's result, and from an assignment's
    value `(s = t).a`;
  - every member of each, of the types `unsigned char`, `signed char` with a negative value, `int`, and a
    bit-field;
  - each compared with the same member read from the named struct.
- **(b):** `test/oocc/err` cases, each of which must fail to compile:
  - `=`, `+=`, `++`, `--` and `&` on a member of a `?:`, a function result and an assignment's value;
  - 4- and 6-byte structs.

  A member *read* of the same expressions must still compile.
- The 6502's output must stay byte-identical. Native output may change only where (a) applies.

## Not this unit

- Step 3's follow-ups F3 and F4.
- The 6502 side.

## Questions for the owner

1. **Which rvalues are covered.** The review found the bugs in a `?:`'s result and a function's result.
   - **Recommended:** fix every struct rvalue the same way: a `?:`, a function's result, an assignment's value,
     and a comma's result. They share the code, and a fix for two of them would leave the same bug in the others.
2. **The diagnostic for (b).** **Recommended:** an error, as cc65 already gives for a 4-byte struct ("Assignment
   to rvalue"), not a warning. C requires a diagnostic, and the code it accepts today stores to the wrong place.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-07)

"as recommended"

1. Every struct rvalue is covered the same way: a `?:`'s result, a function's result, an assignment's value and a
   comma's result.
2. A store through a member of a struct rvalue (`=`, compound assignment, `++`, `--`), and `&` of one, is an error,
   with cc65's existing messages ("Assignment to rvalue", "Illegal address"), not a warning.

## The review and the owner's answer (2026-12-07)

Both gates passed at 6eebf5c61. The adversarial review found no regression in the branch's wrong code. It found
three upstream bugs in the same code, all of which main and the fork point have, and four lesser points. H1-H3 were
reproduced on the branch.

- **H1 (high):** a `?:` used only as a store's address in an expression statement is never loaded, so
  `*(one ? &a : &b) = 5;` stores through the condition's value (gcc `5 0`, oocc `0 0`).
- **H2 (high):** an array member of a 1-, 2- or 4-byte struct or union rvalue is indexed with the struct's value
  as its address.
- **H3 (medium):** a `long` bit-field past byte 0 of a carried 4-byte struct fails StructRef's size check.
- **H4 (low):** `(c ? s1 : s2) = t` hits an internal error after its correct error.
- **H5 (low, this branch):** `sizeof` of a bit-field of a carried struct is no longer refused.
- **H6 (low):** `&` of an array member of a struct rvalue, `(c, x) = 5` and `&(c, x)` are still accepted.
- **H7 (info):** a redundant `and #$00FF` in structval.c.

The owner: "as recommended". This branch merges as it is. H1-H6 are a unit of their own, straight after the merge
and before the lean start. H7 is left. oodos is told through the owner that the pin abff4c2a2 has H1 and H2.
