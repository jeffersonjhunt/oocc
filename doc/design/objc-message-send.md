# The Objective-C message send: a design (oocc#117)

**Status:** accepted by the owner, 2026-12-19: section 6's seven questions "as recommended". 2.0's groundwork
(oocc#4), with oocc#116 (constructor tables with 24-bit entries) and oocc#118 (constant class data in a far bank).
The runtime is oocc's own, clean-room under zlib, written from this note and from what the front end emits.
**Built** (section 7): ld65's `SELECTORS`, the messenger and the lookup (`libsrc/objc/`, `<objc/objc.h>`), the call
form as spec/abi-65816.md section 14 (2.0, not yet frozen), and section 5's kernel; and (oocc#118) section 4's
constant class data in a far bank, with the tables of classes and categories, in every config oocc ships; and
(oocc#183, 2.0's step A) protocol records and `+load` (spec/abi-65816.md section 14). The front end followed: classes (oocc#186), message expressions and `@selector`
(oocc#117's step E), categories and protocols (oocc#187); [doc/guide/cc65.md](../guide/cc65.md#objective-c-sources)
says what it reads now.

**Why.** The spike (oocc#3) measured a cached send at 717 cycles: about 240 at objc1's call site, about 390 in a
lookup in C (204 comparing 24-bit pointers), 32 in `__callr0`; it estimated about 270 with an assembly messenger and
a front end of oocc's own. This note designs the two together. Section 6's questions come before any building.

## 1. The call form

**A method is an ordinary C function** of the ABI (spec/abi-65816.md): `T m (id self, SEL _cmd, A1 a1, ...)`. An
`IMP` can be called from C through a pointer of the method's type, by `__callr0`, as any function can.

- **`id` and `Class` are 4 bytes in every model** (question 1): in MEDIUM `__far` pointers (9.10), since a class
  object lives in a far bank (section 4) and is a receiver. A MEDIUM instance from `malloc` converts with bank 0.
- **`SEL` is 16 bits in every model**: a number given by ld65 (section 2), not a pointer. 0 is no selector.

**`[recv kw1:a1 kw2:a2]`**, the method's prototype known from its interface, is a call of the messenger with that
prototype, so the arguments go where the method expects them:

```
        ...                     ; a2, then a1, pushed right to left, as for any C call
        pea     __sel_kw1_Ckw2_C ; _cmd: a link-time constant, 5 cycles
        lda     recv            ; self: A the low word, X the bank (a 4-byte first argument, ABI section 3)
        ldx     recv+2
        jsl     f:__objc_msgSend
        ply                     ; the caller removes _cmd and the arguments, keeping A and X (ABI section 6)
        ...
```

- **Registers:** `self` in A (low word) and X (bank); `_cmd` at `4,s` after the `JSL`; the method's arguments from
  `6,s`; the result the method's (ABI section 4). Y is free (the `super` entries take the class in it); `r0`-`r7`
  carry nothing in, and `r4`-`r7` are kept. The form is the same in MEDIUM and LARGE.
- **Order:** the receiver is evaluated last, as a C call's first argument is (Objective-C leaves the order open),
  so it isn't held in a temporary while the arguments are built.
- **Four entries**, by what the method's prototype puts in A:
  - `__objc_msgSend`: most sends; as above.
  - `__objc_msgSend_stk`: a struct result by a hidden address (in A and X), or a variadic method (nothing in A);
    `self` (4 bytes) at `4,s`, `_cmd` at `8,s`, the arguments above.
  - `__objc_msgSendSuper` and `__objc_msgSendSuper_stk`: `[super m]`, as the two above, with the superclass's low
    word in Y. The front end knows the superclass, so that is `ldy #<cls` (3 cycles); no `objc_super` record.
- **A `nil` receiver** returns 0 in A and X without calling anything; the `_stk` entries return A and X as they came,
  so a struct result by a hidden address is left as it was (question 6), and a variadic method's caller passes 0.

Compared with a direct C call of the method with the same arguments, the call site costs one `PEA` and one `PLY`
more (10 cycles). Compared with objc1's form, the arguments are built once and the selector is never loaded.

## 2. Selectors unique at link time

**Each module names the selectors it uses as imports, and ld65 defines them.** The front end refers to a selector
as `__sel_` followed by its name mangled into an assembler symbol (`_` written `__`, `:` written `_C`, so
`initWithX:y:` is `__sel_initWithX_Cy_C`; reversible, since `_` is followed only by `_` or `C`). Nothing exports
them. When ld65 has read every module and library, it takes each still-unresolved import with that prefix, sorted
by name, numbers them from 1, and defines each as an absolute constant, `8 × n`. It then writes the selector
table into a segment the config names, as it writes a CONDES table: an 8-byte entry per selector, indexed by the
selector itself (entry 0 unused), holding a 4-byte far pointer to the name, and the names, demangled, as strings.

`FEATURES { SELECTORS: segment = OBJC_SEL, prefix = __sel_, label = __OBJC_SELTAB__, count = __OBJC_SELCOUNT__; }`

- **Why a number, stepped by 8:** it fits A and a `PEA`, compares in 16 bits, and needs no relocation (an
  absolute value, the same wherever OODOS loads the program). Stepped by the cache entry's size, it is a cache
  index already, with no shift (section 3). It allows 8,191 selectors.
- **Why ld65:** the roadmap replaces POC's postlink by the linker's own tables. A prelink tool in cl65 (list the
  imports, write a module, assemble it, link) would do the same with an extra pass, and wouldn't see which library
  members the link pulls in. ld65 sees the final set, and a numbering by sorted name is the same on every link of
  the same objects.
- **Not chosen:** a string per module merged by ld65 (ld65 has no merging of equal data and no common symbols:
  the spike's `Duplicate external identifier`); a hash of the name as the selector (collisions only found at link
  time, and fixed by renaming a method).
- **At run time,** `sel_getName` reads the table; `sel_registerName` searches it by name (a binary search, since
  the names are sorted) and gives a name not in it a number past `__OBJC_SELCOUNT__`, from a table in the heap.
- **What it needs of ld65:** the `SELECTORS` feature (config parsing, the synthesis before the unresolved-import
  check in `exports.c`, the table's fragments); OODOS's `.816` relocates the table's far pointers already, as any
  24-bit address in a segment (`o816.c`). **Of oocc#116:** its 4-byte fragment for a far address (the table uses
  the same), and CONDES tables of far data, not only functions: a table of class records and one of categories
  (section 4), user types beside the constructors. Its crt0 that runs the constructors runs `+load` and fixes up
  categories (section 4).
- **The front end** writes the mangled names itself: they may be longer than cc65's 64-character identifiers
  (`MAX_IDENTLEN`), so they don't pass through its `ident` buffers.

## 3. The assembly messenger

**The cache:** one global, direct-mapped table in BSS, of N 8-byte entries (N a power of 2, set at link time;
question 5), cleared by crt0. An entry is: the selector (2 bytes), the class's low word (2), and the method's
address less 1, low byte first (3), and a pad byte. Its index is `(isa ^ sel) & ((N-1) << 3)`. An empty entry has
selector 0, which no send uses, so it never matches. The class's low word identifies it because every class record
is in one bank (section 4). Every access is `f:cache,x`, so the same code serves MEDIUM (cache in bank 0) and LARGE
(the data bank).

**The hit path**, cycles with 16-bit A and index and D on a page boundary:

```
__objc_msgSend:                 ; A:X = self, 4,s = _cmd
        sta     r0              ;  4
        stx     r0+2            ;  4
        ora     r0+2            ;  4  self == nil?
        beq     nil             ;  2
        lda     [r0]            ;  7  isa, its low word
        tay                     ;  2
probe:  eor     4,s             ;  5  ^ _cmd
        and     #MASK           ;  3  (N-1) << 3
        tax                     ;  2
        lda     4,s             ;  5
        cmp     f:cache,x       ;  6  the selector
        bne     miss            ;  2
        tya                     ;  2
        cmp     f:cache+2,x     ;  6  the class
        bne     miss            ;  2
        lda     f:cache+5,x     ;  6  the method - 1: its bank and high byte
        pha                     ;  4
        sep     #$20            ;  3
        lda     f:cache+4,x     ;  5  its low byte
        pha                     ;  3
        rep     #$20            ;  3
        lda     r0              ;  4  self, back in A and X
        ldx     r0+2            ;  4
        rtl                     ;  6  into the method
```

**94 cycles**, and **102 from the caller's `JSL` to the method's first instruction** (the spike sketched about 150).
`__objc_msgSendSuper` is the same, with `tya` in place of the `lda [r0]`/`tay`, joining at `probe`. The `_stk`
entries read `self` from `4,s` and `_cmd` from `8,s`, and put back the hidden address the caller left in A and X.

**No second frame:** entered by `JSL`, the messenger leaves by `RTL` into the method, pulling the address it
pushed, as `__callr0` does (ABI section 7). The method finds the caller's return address at `1,s`, `_cmd` at `4,s`,
its arguments above and `self` in A and X: what a direct `JSL` would have left; it returns to the caller by its own
`RTL`. D and DBR are never touched; Y, `r0` and the flags are scratch, as at any call.

**The miss path** (the entry doesn't match): save `self` on the stack (`PEI r0+2`, `PEI r0`), push the entry's offset
and `_cmd`, put the class in A and X (the isa's low word, or Y's for `super`, and the bank of the receiver's isa: all
classes share it), and call `__objc_lookup (Class, SEL, entry)` in C. It searches the class's categories' method
lists, then its own (section 4), then up the superclass chain in the same way; it writes the cache entry (the selector last, so that a half-written entry never matches), and returns the
method (an `IMP`, in A and X). A method not found gives `__objc_forward`, which reports the selector by name and
calls `abort`. The messenger drops `_cmd`, keeps the method in `r1`, pulls `self` into `r0`, pushes the method less
1 and leaves by `RTL`. **`+initialize`** costs the hit path nothing: the lookup runs it first, and fills no entry for
a class until it has run (the flag in its state record, section 4).

## 4. Class data constant, in a far bank (oocc#118)

With selectors made at link time, nothing the runtime does needs the class data written. For it to live in a far
bank, constant:

1. **No field is written after the link.** Selectors are ld65's constants; `isa`, the superclass, the method lists,
   the instance variables and the protocols are symbols' addresses; the name is a string beside it.
2. **What changes lives in RAM, in a state record a class has of its own**, in BSS, reached by a far pointer in
   the class record (a link-time address): the `+initialize` flag, the head of the class's category list, its
   version. A few bytes a class, in the data bank (bank 0 in MEDIUM), against the spike's 140.
3. **Every class and metaclass record is in one segment, `OBJC_CLASS`, in one bank-aligned memory area of at most
   64 KB** (about 700 classes, two records each at the spike's 42 bytes), so a class's low word names it, for the
   cache's key and hash. Bank-aligned, its 16-bit addresses are constants in an `.816`, only the bank byte relocated
   (`o816.c`). Method lists, instance variable lists, names and the selector table are in `OBJC_CONST`, in any bank,
   each object within one bank (9.3).
4. **Every pointer in it is 4 bytes, far** (`.faraddr`, then a 0), in every model, and the runtime reads it by
   long addressing (`[dp],y`, `f:`), never through DBR: in C, through `__far` pointers in MEDIUM.
5. **Categories** are constant too: each is a record naming its class and its method lists, listed in a CONDES
   table (oocc#116); crt0 links each into its class's state record before `main`, and clears the cache.
   (As built: the linking is a constructor of the runtime's, run by crt0's constructor step; the cache is BSS,
   which crt0 or OODOS's loader clears.)
6. **OODOS's `.816`** carries the class and constant segments as data segments of their own, relocated by `o816.c`
   as it relocates any segment's long fields. What `__far` on objects (the roadmap's 2.0 item 1) adds for C is a
   way to name such objects; the front end writes these records in assembly, so the messenger doesn't wait on it.

### As built (oocc#118, 2026-12-19)

- **The records** (`<objc/objc.h>`, spec/abi-65816.md section 14; oocc#183 added protocol lists at the ends of the
  class and category records, 30 bytes each now, a protocol record of 42 bytes, and `+load`): a class or metaclass,
  24 bytes in `OBJC_CLASS` as built here, as section 7's runtime already read it; its state, 10 bytes in RAM (`DATA`,
  since it names its class): the `+initialize` flag, the class, and the head of its category list, 0 until crt0's
  constructor step links it. A category, 24 bytes as built here, in `OBJC_CONST`: its class, its name, its instance
  methods and their count, its class methods and their count, and a far pointer to its state, 4 bytes in BSS (the
  next category of its class). Method lists, names, both tables and the selector table are in `OBJC_CONST` and
  `OBJC_SEL`.
- **Two CONDES tables**, of 4-byte entries, in `OBJC_CONST`: the classes (`.CONDES name, 5`: `__OBJC_CLASSTAB__`,
  `__OBJC_CLASSCOUNT__`) and the categories (`.CONDES name, 6`: `__OBJC_CATTAB__`, `__OBJC_CATCOUNT__`). Types 3
  and 4 are left to programs. The table of classes is read where it lies, with no work at startup: nothing needs
  every class before `main` until `+load` is built, so a program pays for it only when it looks a class up
  (`objc_getClass`, `libsrc/objc/getclass.c`). (Since oocc#183, `+load` walks it once before `main`:
  `libsrc/objc/load.c`.) The table of categories is walked once, before `main`, as this
  section says: `libsrc/objc/cattab.s` marks `_objc_link` (lookup.c) a constructor of priority 32, the highest, so
  it runs before any constructor of C's (7), and each category is put at the head of its class's list. It is linked
  whenever the messenger is (lookup.c calls it), and costs a program with no categories a call and a loop of none.
- **The order a send searches** at each class, up the chain: its categories' methods (instance methods for a class,
  class methods for a metaclass, which shares its class's state), then its own. So a category's method replaces the
  class's of the same selector, as in Objective-C; two categories of one class that both have one are searched in
  the reverse of their order in the table (by name), which a program shouldn't rely on.
- **The configs**: run816's and the OO-2's put `OBJC_CLASS`, `OBJC_CONST` and `OBJC_SEL` in the image's bank beside
  the library's code (run816.cfg and both OO-2 configs bank 2, run816-large.cfg bank 3), a bank-aligned area, so
  every class record is in one bank. OODOS's (`oodos.cfg`, `oodos-bank.cfg`) give them a memory area, `OBJC`, and so
  a `.816` segment, of their own, `OBJC_CLASS` first with `align = $10000`; a program with Objective-C has one
  segment fewer for code. Each has `SELECTORS` and the two `CONDES` lines (doc/guide/ld65.md).

## 5. Measurement plan

**A kernel, `util/bench/kernels/msgsend.c`, in bench.py's `KERNELS`**, run in MEDIUM and LARGE once the messenger
is built and before the front end is. It is C: two classes (a root and a subclass), their records and method lists
written as the runtime's header lays them out, and sends made through prototypes of `__objc_msgSend` that match
each method, so cc65 emits section 1's call form itself; the selectors ld65's, set into the method lists at the start
(LARGE can't make a 16-bit constant of an address in a static initializer). Built on the host (`BENCH_HOST`), the same file links a lookup in C in place of the messenger, and must print
what it prints in run816, as every kernel's check does. Its loops, 1,000 times each, in functions of their own:

- a cached send; a class method; a `nil` receiver (`super` needs Y, which C can't set: test/oocc/objc/subclass.s
  does it);
- a miss each time (its entry cleared before each send, against a control that clears another entry), the method
  found at entry 1 and one class up;
- the same method called directly, and through a pointer (`__callr0`), and an empty loop.

**The figures** are each loop function's inclusive cycles from run816's profile, less the empty loop's, divided by
1,000 (the profile counts the methods, entered by `RTL`, under their caller, as the spike found). They are reported
on oocc#117, beside the spike's 717 and 165, the estimate of 270 and this note's hand count (102 from the `JSL` to
the method; about 210 a send in the spike's loop, from its 165 through a pointer), and the messenger's size; never
pinned in a test. The ledger keeps the kernel's whole-program figures. Once the front end is built, a `.m` twin of
the kernel measures the call form as the compiler emits it.

## 6. Open questions for the owner

1. **`id` and `Class` 4 bytes (far) in MEDIUM too?** Recommended: yes. Class objects are in a far bank and are
   receivers; one call form and one messenger serve both models. It costs 2 bytes per `id` in MEDIUM.
2. **`SEL` a 16-bit number stepped by 8, made by ld65** (section 2), not a pointer to its name? Recommended: yes.
   It saves the 24-bit compare the spike measured, needs no relocation and indexes the cache directly.
3. **A `SELECTORS` feature in ld65** rather than a prelink pass in cl65? Recommended: ld65. It sees the final set
   of modules and keeps the link one step, as the roadmap's CONDES choice does.
4. **Every class record in one bank** (at most 64 KB, about 700 classes), so a class is keyed by 16 bits?
   Recommended: yes. More classes than that would need a 24-bit compare (about 12 cycles more a send).
5. **One global cache, 128 entries of 8 bytes (1 KB of BSS), its size set at link time**, rather than a cache per
   class? Recommended: global. A cache per class needs RAM for each class, which oocc#118 is there to save; a
   program with many classes in use raises the size in its config.
6. **A `nil` receiver of a struct-result method** leaves the result unwritten (the messenger doesn't know its
   size)? Recommended: yes, documented as undefined; the front end could zero it, at a cost on every such send.
7. **The call form becomes a section of spec/abi-65816.md** when it is built, frozen with 2.0? Recommended: yes,
   as a new section; nothing in the present sections changes.

## 7. Built, and measured (2026-12-19)

- **ld65:** `src/ld65/selectors.c`, the `SELECTORS` feature in `run816.cfg` and `run816-large.cfg` (doc/guide/ld65.md).
  The OO-2's and OODOS's configs don't have it yet. Tests: `test/asm/selectors/`.
- **The runtime:** `libsrc/objc/` in every library of both models: `msgsend.s` (242 bytes), `cache.s` (the cache,
  1,024 bytes of BSS, and `_objc_flush`), `selname.s` (`sel_getName`) and `lookup.c` (`_objc_lookup`,
  `_objc_forward`: 741 bytes in MEDIUM, 859 in LARGE). A class's state record holds its `+initialize` flag and its
  class; a metaclass shares its class's. Tests: `test/oocc/c/objc.c` with `objc.s` (run.sh links an assembly source
  beside a test; test/oocc/objc/ since oocc#118).
- **Measured** by the kernel with `-O`, cycles a call above the empty loop, MEDIUM and LARGE alike but for the miss:

  | | MEDIUM | LARGE |
  |---|---|---|
  | a direct C call of the method | 84 | 84 |
  | through a pointer (`__callr0`) | 134 | 134 |
  | **a send, cached** | **179** | **179** |
  | a class method, cached | 182 | 182 |
  | a send to nil | 94 | 94 |
  | a miss, the method at entry 1 (less the control) | about 900 | about 1,060 |
  | a miss, one class up | about 1,050 | about 1,210 |

  A cached send costs 95 cycles more than a direct call, the hand count's 94 and one: 1.3 times a call through a
  pointer, against the spike's 717 (4.3 times). The spike's loop, whose call through a pointer took 165, would show
  about 210 a send (165 and the 45 a send costs over a call through a pointer), under the estimate of 270. A miss is the C lookup's, once a class
  and selector.
- **oocc#118, built** (section 4, "As built"): the records constant in `OBJC_CLASS` and `OBJC_CONST`, the tables of
  classes and categories, categories and `objc_getClass` (`cattab.s`, `classtab.s`, `getclass.c`; `lookup.c` 1,277
  bytes in MEDIUM, 1,395 in LARGE, with `_objc_link` and the categories' search). Every config oocc ships has the
  `SELECTORS` and `CONDES` lines. Tests: `test/oocc/objc/` (three classes and a category across two modules, against
  the host's build with a runtime in C), in run816 in both models, plain and `-O`, and as `OBJC.816` under OODOS
  (test/oodos/run.sh).
- **Measured again**, the kernel with `-O`, cycles a call above the empty loop (the miss less its control): a cached
  send **179** in both models, as before; a miss, the method at entry 1, about 1,000 in MEDIUM and 1,160 in LARGE
  (about 900 and 1,060 before), and one class up about 1,220 and 1,380 (1,050 and 1,210): the state record's category
  list is read at each class. With test/oocc/objc's classes (a loop of its own, by hand, less a control that clears
  another entry), MEDIUM then LARGE:

  | A miss | MEDIUM | LARGE |
  |---|---|---|
  | a class with no categories, its method 1 | about 1,000 | about 1,160 |
  | the category's method 1 | about 1,340 | about 1,500 |
  | Base's own method 1, after its category's 2 | about 1,560 | about 1,720 |
  | from Sub, past its 3, to Base's category's method 1 | about 1,650 | about 1,810 |
  | from Sub, past its 3 and the category's 2, to Base's method 3 | about 1,950 | about 2,110 |

- **The bytes a class costs.** A class of m methods (instance and class) and a name of L characters: its two
  records (48), its methods (6 m) and its name (L + 1) were in `RODATA`, in the data bank (in MEDIUM its image in bank
  2 as well), and its state (6) in `DATA`: Base, with 6 methods, 89 and 6, 95 bytes of the data bank. Now the same 89
  and its entry in the table of classes (4) are in the far bank, 93 bytes, and only its state, 10 bytes, is in the
  data bank. A category of k methods: its record (24), 6 k and its name in the far bank, its entry in the table of
  categories (4) too, and 4 bytes of BSS. The runtime adds the constructor table's entry (4 bytes of `RODATA`) and
  `cattab.s`'s 11 bytes of code.
