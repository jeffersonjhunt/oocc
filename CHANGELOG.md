# Changelog

oocc's releases, newest first. Until its release, each change's entry is a fragment in
[changelog.d/](changelog.d/README.md), one file a change; the release gathers them here under its heading.

## 1.17.0 (2026-12-31, tag `oocc-1.17.0`)

Since 1.16.0: `-muldiv`, a flag of cc65's and cl65's, off by default, that does each multiply, divide and modulo on
the NorthBridge's multiply and divide unit (chipset revision 7, ooe-6502 kit oo2/0.17), with results the software
helpers' bit for bit and a start-up check that ends a program with a message on an older chipset; `<ooap.h>`'s C
wrappers for the OO-AP's vector memory, overlays, jobs and direct mode, over OODOS 2.18's group `$15` interface 2,
with `ooap_lock` and `ooap_unlock` for a program's own register code; and the emulator's pin at kit oo2/0.17, for
run816's `--chipset 7`. `__OOCC__` and ca65's `.VERSION` are `0x011100`. A program built without `-muldiv` is as it
was. On the benchmark set, from 1.16.0's ledger to 1.17.0's: every run816 program the same, in cycles, bytes and
output; under OODOS, LD65.816 1.33% slower, as it reads a larger `oodos.lib` (the OO-AP's jobs module and
`-muldiv`'s failure message), COPY.816 0.27% and OOFS.BIN 0.22% slower on a volume whose `include/` is larger
(`ooap.h`), CC65.816 0.76% larger by `-muldiv`'s code generation, and CA65.816, CC65.816 and DIR.816 within 0.03%.

- **`-muldiv`: the NorthBridge's multiply and divide unit** (oocc#293; the oocs wiki's "NorthBridge multiply and
  divide", decision 8). A flag of cc65's and cl65's, off by default: each multiply, divide and modulo of 16, 32 and 64
  bits, signed and unsigned, is the unit's stores and loads at `$F8D100`, written in place of a helper's call, with
  interrupts off on its CPU from the first store to the last load (`php`, `sei` ... `plp`). Signs, and C's own cases
  (a divisor of 0, the most negative value divided by -1), stay in software, so every result is the software
  helpers' bit for bit. `lib/muldiv.lib`, which `cl65 -muldiv` links before the target's library, holds the helpers'
  versions on the unit, the same registers in and out, for what still calls one (the library's own code, assembly),
  and a start-up check: on a chipset before revision 7 the program says "this program needs the NorthBridge
  multiplier: chipset revision 7 or later" and ends with status 1, before `main()`; a freestanding image calls
  `oocc_muldiv_check()` itself. `__OOCC_MULDIV__` is defined. run816 takes `--chipset 6` or `7`: the OO-2's north
  bridge too, revision 7's with the unit (ooe-6502 kit oo2/0.17's).
- **`<ooap.h>`: the OO-AP's jobs and direct mode** (oocc#294, step 14 of the oocs wiki's "OO-AP array processor
  design"). C wrappers of OODOS 2.18's group `$15` interface 2, for the program holding the card: vector memory
  (`ooap_alloc`, `ooap_free`, `ooap_write`, `ooap_read`, `ooap_fload`), overlays (`ooap_ucload`, `ooap_ucfload`),
  jobs waited for or polled (`ooap_job`, `ooap_batch`, `OOAP_WAIT`, `OOAP_NOWAIT`, `OOAP_POLL`), direct-mode
  programs (`ooap_prog`, `ooap_progfree`), and the direct registers (`ooap_direct`; `ooap_ask`, one question: DIN's
  writes, a DOP or DRUN, BUSY's wait and DWIN's reads, in the order and width the card's host contract 0.4 asks).
  Each takes the card's lock, now `ooap_lock` and `ooap_unlock` too, for a program's own code that drives the
  registers; doc/oodos.md gives that code as assembly to copy. `<oodos.h>` names `E_NOJOB`. `util/run816/ooap.pin`
  says host 0.4. A module of its own, `ooapjob.o`, so a program that only does arithmetic doesn't link it.
- **The emulator pin to ooe-6502 997c2c14** (oocc#297): `util/run816/ooe-6502.pin` at ooe-6502 main 997c2c14, which
  has kit oo2/0.17 (the north bridge's revision 7 multiply and divide unit, with BIOS 0.17); its test API is
  0.16.0, as before. The cards' kits stay as they were.

## 1.16.0 (2026-12-30, tag `oocc-1.16.0`)

Since 1.15.0: `NSString`, `NSMutableString` and `@"..."` literals in every model's library, with `nil` where a
string is needed an abort that says so (**Objective-C is still a preview until oocc 2.0**); lock points that cost a load
and a branch, and no call, until a program's first thread; CC65.816's read-only data in a bank of its own, by the new
`cc65 --far-rodata`, with a check in the OODOS tools build that it is read the long way; the OODOS tools find headers,
libraries and link configs in `SYSTEM:/System/Library` by default; and OO-AP 0.7's headers. **`__OOCC__` and ca65's
`.VERSION` change layout:** a byte each from 1.16.0 (`0x011000`), so the value is a `long`; `#if` and `.if`
comparisons mean what they did, and a program that keeps it in an `int`, prints it with `%x` or places it with `.word`
must use a `long`, `%lx` or `.dword`. The tests run on the OODOS 2.17 card, the profiler counts a call an interrupt
lands in, and `oodosrun -k` needs `-t`. On the benchmark set, from 1.15.0's ledger to 1.16.0's, all at `-O`: every
run816 program 4 cycles more (the 4 a desk and the runner differ by today), with the same bytes and output; under
OODOS, with no thread started, the lock points make CA65.816 2.15%, CC65.816 0.66% and DIR.816 8.48% faster;
COPY.816 1.80%, LD65.816 0.94% and OOFS.BIN 2.21% slower, partly on a volume whose `include/` is larger (OO-AP 0.7's
headers and `NSString.h`); CC65.816 0.64% larger, by the string classes and the far read-only data. Programs give the
same results as before, but where they relied on `__OOCC__` fitting an `int`.

- **`NSString`, `NSMutableString` and `@"..."` literals** (oocc#189, the 2.0 plan's step H). Every model's library
  has `NSString` (`length`, `characterAtIndex:`, `isEqualToString:`, `isEqual:`, `hash`, `UTF8String`,
  `stringWithUTF8String:`, `initWithUTF8String:`, `compare:`, `hasPrefix:`, `hasSuffix:`, `substringFromIndex:`,
  `substringToIndex:`), `NSMutableString` (`appendString:`) and `NSConstantString`, in `<Foundation/NSString.h>`.
  A string is bytes: `length` counts bytes, not UTF-16 units, and `UTF8String` is a C string of the model's
  pointer. `NSObject`'s `-description` and `+description` give the class's name, with no address. `@"..."` is a
  constant `NSString *`, its record in `OBJC_CONST` (ABI section 14), equal literals in a file one object, and a
  constant in a static initializer. New tests `objc/strings.m` (against its host twin `strings.c`, whose values are
  the C library's, in both models, plain and -O, and as OODOS's `OBJC.816`) and `test/oocc/err/objc_string.m`;
  `err/objc_at.m` no longer refuses `@"..."`.
- **The OODOS card moves to 2.17** (oocc#241): `test/oodos/card.pin` names OODOS 2.17's card (128 MB, kit
  `oo2/0.16`) and `test/oodos/card-src.pin` the `oodos-2.17` tag, so the OODOS suites run on the current kernel.
  Tests only. `oodosrun` frees the last boot's machine and its copy of the card before it boots again, so each job
  holds the card and one copy, not two.
- **Lock points cost a load and a branch until the first thread** (oocc#264): `_OOCLIB_LOCK` and `_OOCLIB_UNLOCK`
  test `__thrd_live` in line and call `__thrd_take` or `__thrd_drop` only once a second thread has existed, so a
  program that starts no thread makes no call at a stream's, the heap's or the OO-AP's lock. After the first
  `thrd_create` every lock point locks as before.
- **CC65.816's read-only data is outside its data bank** (oocc#265). The compiler built to run on OODOS had 45 bytes
  of its 64 KB data bank left: its messages, tables and string literals now go in a segment of their own,
  `FARRODATA`, in a bank of their own, and the data bank holds the library's read-only data, the data and the BSS,
  with 51,570 bytes free. New cc65 option `--far-rodata` (LARGE only): a file's read-only data in `FARRODATA`, every
  literal, `const` object, `extern const` and compound literal reached by long addressing (ABI section 9.3).
  `src/oodos-tools.sh` compiles CC65.816 with it and links it with `src/oodos-tools.cfg`, `lib/oodos.cfg` with that
  memory area more, both data areas bank-aligned. A file compiled without it is unchanged; so are CA65.816 and
  LD65.816. New test `test/oodos/farrodata.c` (FARRO.816 in the OODOS run suite, against its host build).
- **`NSString`'s follow-ups** (oocc#267, pull request 266's review). `nil` where a string is needed (to
  `-appendString:`, `-compare:`, `-hasPrefix:` or `-hasSuffix:`, or as `+stringWithUTF8String:`'s or
  `-initWithUTF8String:`'s C string) writes `objc: nil string` to stderr and calls `abort()`. `-isEqual:` walks its
  argument's classes with the runtime's C calls, so an object of another root class is `NO`, not an abort for want
  of `-isKindOfClass:`. ABI section 14 and `<Foundation/NSString.h>` say that `@""`'s bytes are a one-byte `"\0"`
  (an empty string the library makes has 0), and that a literal's bytes are in `DATA` with `--writable-strings`.
  `objc/strings.m`'s check 200 reads the byte after `@"a\0b"`'s `'\0'`, check 189 compares a string with an object
  of another root class, and the new `objc/literal_modules` reads a literal of a second module of the program.
- **`oodosrun -k` needs `-t`** (oocc#271, the owner, 2026-12-30): `-k` without `-t` is a bad argument (usage, exit
  2, before the machine boots), as the keys went to nobody since OODOS 2.13; doc/guide/profile.md's example shows
  `-t` with `-k`, and says a program that takes the keyboard can be driven by a script but not profiled. The host
  runner's path conversion no longer has a fixed 1024-byte buffer. Tests only otherwise.
- **`NSString`'s nil check on a full heap** (oocc#273, pull request 272's review). `+stringWithUTF8String:` given a
  `NULL` C string writes `objc: nil string` and calls `abort()` with the heap full too, not only when `+alloc` has
  room. `<Foundation/NSString.h>`'s top comment says, as the guide does, that `-isEqualToString:` and `-isEqual:`
  are `NO` for `nil`.
- **The OODOS tools build checks CC65.816 reads its moved data the long way** (oocc#275). After compiling CC65.816,
  `src/oodos-tools.sh` scans its assembly and fails, naming the file, line and label, if an instruction, `.word` or
  `.addr` reaches a label in `FARRODATA` (its own, an alias, or one imported from the module that exports it) other
  than long (`f:`) or as an immediate: such a reference would read the data bank instead, with no error, only on
  OODOS. Its output is named `oodos_tools_far_rodata_refs_long`.
- **The OODOS tools find `SYSTEM:/System/Library` by default** (oocc#276, for oodos#291's card in OODOS 2.18).
  CC65.816, CA65.816 and LD65.816 look for headers in `SYSTEM:/System/Library/include`, macro packages in
  `.../asminc`, libraries in `.../lib` and link configs in `.../cfg`, after `-I`, `-L`, `--cfg-path` and the
  `OOCC_` variables and before their own folder; the host tools are unchanged. `make oodos-library` writes that tree
  as `oodos/Library/` (the headers, `oodos.lib`, `oodos.cfg` and `oodos-bank.cfg`) for oodos's card rule.
  doc/oodos.md says how to build a program on the OO-2 in three steps. New test `test/oodos/lib.sh`
  (`oodos_tools_find_the_library`), in the `oodos-env` step; `oodosrun` gains `-g` and `-s`, to take the card's
  `SYSTEM.OOF` out and boot with a changed one.
- **`oodosrun -p` counts a call an interrupt lands in** (oocc#278). When an interrupt came between a `JSR` or `JSL`
  and its callee's first instruction, and OODOS switched to another process there, the profile's call went to the
  OODOS code that switched back, not to the callee, which lost one call (and its inclusive cycles). The callee is now
  the address the interrupt pushed. `test/oodos/profile.sh` failed by it on `main` since oocc#264: `n816_mul16`
  called 2,400 times at one load address and 2,399 at the other.
- **OO-AP 0.7** (oocc#289): `util/run816/ooap.pin` moves to ooap-0.7 and `include/ooap/` is vendored from it (host
  contract 0.4). `<ooap.h>`'s scalar names are unchanged, so the library and its programs are as they were. The
  emulator's pin moves to ooe-6502 33b4fa33, which has the 0.7 card, so `test/oodos/ooap.sh` runs ooap-0.7's vectors
  on the card they were made for.
- **`__OOCC__` and `.VERSION` are a byte each, and a `long`, from 1.16.0** (oocc#291, the owner, 2026-12-30): the
  number is major × 0x10000 + minor × 0x100 + patch, so 1.16.0 is `0x011000` (69632) and 2.0.0 will be `0x020000`.
  The old layout, four bits each for the major and minor (`0x1F00` for 1.15.0), fitted a 16-bit `int` but had no room
  for a minor of 16. Released versions keep their numbers and every later one is larger, so `#if __OOCC__ >= 0x1E00`
  and ca65's `.if .VERSION >= ...` mean what they did; what changes is a program that keeps the value in an `int`,
  prints it with `%x` or `%d`, or places it with `.word`: use a `long`, `%lx` or `%ld`, and `.dword`. The compiler's
  and the assembler's guides say so (doc/guide/cc65.md, *The version number*, and doc/guide/ca65.md, `.VERSION`).

## 1.15.0 (2026-12-29, tag `oocc-1.15.0`)

Since 1.14.0: C11's threads for `-t oodos` on OODOS 2.17 (`<threads.h>`, `timespec_get`), with a library that threads
may share: the heap, the streams, `atexit`'s tables and the OO-AP locked once a second thread has existed, and `errno`
each thread's. Objective-C from source: `.m` files and `#import`, classes, categories and protocols, message expressions
and `@selector`, `NSObject` and autorelease pools, `@autoreleasepool` blocks and `instancetype`. **Objective-C is a
preview until oocc 2.0** (the 2.0 plan's steps C to G and the follow-ups oocc#247, #248 and #249): what it compiles and
the records it writes may still change before 2.0. Fixes: a compound literal in a function has automatic storage; a
later union member's initializer replaces the whole union; a designator may name an anonymous member's; `printf`'s
`%#o`; the format check's `hh` and `%n`; no internal error after a struct copied from a value that is no struct;
CC65.816 at `-O` in time on large functions. The threads tests run on the OO-2's two CPUs, and the gate on the fleet's
runner. On the benchmark set, from 1.14.0's ledger to 1.15.0's, all at `-O`: every program 72 bytes (MEDIUM) or 96
(LARGE) larger and 174 cycles slower, by `%#o`'s rule and each stream's lock; under OODOS, with no thread started, each
lock point a call and a test (`malloc` and `free` 294 cycles more a pair, `fputc` 50 more a call, `fgetc` and `getc` 20
to 21 more a byte read, about 10%), so CA65.816 4.4% and CC65.816 3.5% slower; CC65.816 8.6% larger, by the Objective-C
front end; LD65.816 12.9% slower, on an `oodos.lib` 10.4% larger. Programs give the same results as before but where
they relied on what changed: `__STDC_NO_THREADS__` is no longer defined for `-t oodos`; `oodos_a` and `oodos_x` are
macros now, and objects built before 1.15 that read `_oodos_a` or `_oodos_x` still link but read the main thread's last
result; a union's initializer whose later member is smaller no longer keeps the earlier member's other bytes; and a
recursive call that evaluates a compound literal has its own object.

- **Objective-C message expressions, `[receiver sel: arg ...]`, and `@selector`** (oocc#117, the 2.0 plan's step E).
  A send is a C call to the runtime's messenger by the method's prototype: the receiver evaluated first, then the
  arguments left to right, each once (a `nil` receiver's too); a struct or `long long` result, or a variadic method,
  by the `_stk` entry; `[super m]` by the `Super` entries, the superclass's record in Y (its metaclass's from a class
  method); a class by its name as the receiver; a 1-, 2- or 4-byte struct argument in its slot, as a C call's. An
  `id` receiver is typed by the selector's first declaration (warned of if another disagrees; object pointers
  agree), a class-typed one by its `@interface` (warned of if it lacks the method), and a selector no method
  declares is warned of and sent as a call without a prototype. Selectors that begin with the same keywords must
  give those arguments the same types (the guide). `@selector (m)` is ld65's selector constant. A nil send gives 0
  in every form: a caller of `__objc_msgSend_stk` with a hidden result passes its size in Y, and the messenger zeroes
  it for a nil self (ABI section 14). In an initializer's braces a `[` begins a message or a designator by the token
  after it (the guide's "Messages in an initializer"); a message after a comma where braces are elided is an error
  unless written in parentheses. ABI section 14 states the order, the selector's symbol, `super`'s Y and the
  prototype's rules. `test/oocc/objc`'s sends are message expressions (the hand-written send and super stubs are
  gone); new tests `objc/send_order`, `objc/send_id`, `objc/selector_expr`, `objc/init_bracket` and
  `test/oocc/err/objc_send.m`; the kernel `util/bench/kernels/msgsend.m` measures a send.
- **Objective-C sources: `.m` files, the `@` tokens and `#import`** (oocc#185, the 2.0 plan's step C). A `.m` file,
  or any file with `--objc`, is read as Objective-C: `__OBJC__` is 1, and `@` and the names after it are Objective-C's
  tokens. Each `@` construct is refused for now, one error on its first line and the construct skipped whole, until
  the steps that build them; C files are unchanged. cl65 compiles a `.m` file as it does a `.c` one. `#import`, in C
  too, reads a file once. `test/oocc/objc/plain_m.m`, `import_once.m`, `objc_macro.m`, `test/oocc/err/objc_at.m`.
- **Objective-C classes from source: `@class`, `@interface` and `@implementation`** (oocc#186, the 2.0 plan's step D).
  A `.m` file declares a class, its superclass, the protocols it adopts, its instance variables and its methods, and
  defines the methods as C functions, `self`, `_cmd` and the instance variables by name (an override needs only its
  superclass's declaration); `Name *` is a far pointer in every model, converting to and from `id` and `Class`, and
  to a superclass's, without a cast (dropping `const` is warned of). At the file's end the
  compiler writes each class's records as the ABI's section 14 lays them out, under the names it adds there
  (`__OBJC_CLASS_Name`, `__OBJC_META_Name`, `__i_Name_sel`, `__c_Name_sel`), and imports the runtime's constructor,
  which links categories and sends `+load`. A class declared or implemented twice, a superclass with no
  `@interface`, a method no `@interface` declares, and one defined with other types than its declaration's are
  errors; a declared method never defined is warned of. `test/oocc/objc`'s classes are now
  `base.m` and `asub.m` (Sub renamed ASub, and Counter and Tally added, with instance variables), checked against
  their host twins and, by `records.c`, against the records written by hand before; `test/oocc/err/objc_class.m`.
- **Objective-C categories and protocols from source** (oocc#187, the 2.0 plan's step F). `@interface Name (Cat)
  <P, ...>` and `@implementation Name (Cat)`, whose record the front end writes (`__OBJC_CATEGORY_Name_Cat`,
  exported, in ld65's table of categories), its methods `_i_Name_Cat_sel` and `_c_Name_Cat_sel` in C; `@protocol P
  <Q, ...> ... @end`, with `@optional` and `@required`, and `@protocol P;`, each module writing its own copy of each
  protocol it uses; protocols adopted by classes and categories, their methods defined without being declared again
  and a required one left undefined warned of; `@protocol (P)`, the module's copy's address; and `id<P>` and
  `Name<P> *`, whose sends take their prototypes from the protocols too, one that none has warned of. The category
  and protocol records `test/oocc/objc` wrote by hand are the front end's now, and compared with the old ones.
- **NSObject and memory: the root class, retain and release, and autorelease pools** (oocc#188, the 2.0 plan's step
  G). Every model's library has `NSObject` and `NSAutoreleasePool`, by OpenStep's names (`<Foundation/Foundation.h>`,
  `<Foundation/NSObject.h>`), written for oocc from what those interfaces mean: `+alloc`, `+new`, `-init`,
  `-dealloc`, `-retain`, `-release`, `-autorelease`, `-retainCount`, `-class`, `-superclass`, `-isKindOfClass:`,
  `-isMemberOfClass:`, `-respondsToSelector:`, `-conformsToProtocol:` (the superclasses' too),
  `-performSelector:` and `withObject:`, `-isEqual:`, `-hash` and `-doesNotRecognizeSelector:`, which names the
  selector and aborts; and the protocol `NSObject`. A pool drains the pools inside it, then releases its objects.
  The records' layout is `__objc_abi_3`: a root's metaclass's superclass is the root, so a class answers the root's
  instance methods and a send to it is typed by them; records written for `__objc_abi_2` no longer link. A class's
  `@implementation` with instance variables skips them whole, braces inside them too. `-description` comes with
  `NSString`; `@autoreleasepool` (oocc#248) and `instancetype` (oocc#249) later.
- **CC65.816 compiles compare-rev12.c and compare-rev31.c at `-O` in time** (oocc#212): AWidths, which the -O passes
  ask where A is 8 bits wide, searched the whole function for every branch's target, so the cost grew with the
  cube of the function's size and CC65.816 on the OO-2 ran past `test/oodos/cc.sh`'s limit of 40,000 million cycles.
  It now looks only inside the 8-bit stretches. The code made is unchanged. `test/oodos/cc.sh` sizes each batch's
  volume by what it holds, the tree, the two programs and twice the largest batch's output, as the guess of three
  times the tree had outgrown the card's free space.
- **A compound literal in a function has automatic storage** (oocc#213), as C99 has it: each call of the function
  has its own object. It was one static object, set again at each evaluation (oocc#122's D1), so a recursive call,
  or an interrupt handler, that evaluated the same literal changed the object an outer call still held. Its object
  is now in the function's frame of temporaries, a place of its own for the whole call, wherever in an expression
  the literal is (an argument after others pushed too). The guide's note of the difference is gone.
  `test/oocc/c/cliteral_recursive.c`, `test/oocc/c/cliteral_far.c`.
- **`printf`'s `#` on `o`** (oocc#218): `%#.0o` of 0 printed nothing, and `%#.5o` of 8 printed `000010`, a `0` before
  the precision's zeros; `#` now raises the precision so that the first digit is 0, as C says: `0` and `00010`, for
  `o`, `lo` and `llo`. `test/oocc/c/llprintf.c`.
- **The format warning's `hh`** (oocc#219): `%hhd`, `%hhu` and `%hhx` warned on every argument, a `char` too, as the
  check wanted a 1-byte argument after its promotion to `int`; now a `char`, a `short` or an `int` is right, promoted
  and converted back as C says, and only a wider integer (`long`, `long long`) or what isn't an integer warns.
  `test/oocc/err/hhfmt.c`.
- **A designator may name a member of an anonymous struct or union** (oocc#221): `.b` in `struct s { int a; union {
  int b; char c; }; } x = { .b = 1 };` was refused, "has no member named"; it now names `b`, through anonymous
  members nested in each other too, and the elements after it go on in the anonymous member, as in C11 and gcc.
- **A later union member's initializer replaces the whole union** (oocc#232): `{ .i = 0x1234, .c = 5 }` gave the
  union's `i` 0x1205, the earlier member's other bytes kept; it is 5 now, as C11 6.7.9 says and gcc does, by a union
  named (`.u.c`) and by an anonymous one, nested too, static and automatic. Test: a new section of
  `test/oocc/c/desig.c`.
- **The format check reads `%n`'s pointer** (oocc#233): printf's and scanf's `%n`, and its sizes (`%hhn`, `%hn`,
  `%ln`, `%lln`, `%jn`, `%zn`, `%tn`), warn unless given a pointer to the type that size writes (`signed char`,
  `short`, `int`, `long`, `long long`; `intmax_t`, `size_t` and `ptrdiff_t` as oocc defines them), as gcc does. A
  `%lln` given an `int *` wrote 8 bytes into a 2-byte object without a word. Test: `test/oocc/err/nfmt.c`.
- **CHANGELOG entries as fragments** (oocc#237): each change's entry is a file of its own in `changelog.d/`, named
  for its issue, so two branches never edit the same lines of CHANGELOG.md; the release gathers them under its
  heading with `tools/changelog.sh VERSION DATE` (doc/release/PROCEDURE.md), and the gate fails a branch that adds an
  entry to CHANGELOG.md itself. `test/changelog/check.sh`.
- **A struct copied from a value that is no struct is refused without stopping the compiler** (oocc#244): `p = g ();`
  with `int g (void)`, `p = a + b;` and `h (a + 1)` for a `struct` parameter gave their error and then "Internal
  compiler error: Unknown address type", for a struct copied by its address (3 bytes, or more than 4, or one not yet
  complete); the compile now goes on after the error, with no other message.
- **`@protocol (P)` initializes a static or file-scope variable** (oocc#247): `static Protocol *p = @protocol (P);`
  gave "Constant expression expected"; in an initializer the expression is now a constant, the address of the
  module's copy of P's record, written as a far pointer's is (`.faraddr` and a zero byte), in both models.
- **`@autoreleasepool { ... }` blocks** (oocc#248, a follow-up of the 2.0 plan's step G). The block pushes a pool on
  entry and drains it on every way out: its end, `return` (the value made before the drain, and kept), `break` and
  `continue` to a loop or `switch` outside it, and `goto` to a label outside it (a goto forward by a word its label
  defines, as cc65's stack adjustment is). Nested blocks drain the inner first; a way out of several drains them
  all. A jump into a block, by a `goto` or a `case` or `default` label, is refused. The runtime's entries are
  `__objc_pool_push` and `__objc_pool_pop` (ABI section 14). New tests `objc/arpool.m` (against its host twin
  `arpool.c`, in both models, plain and -O, and as OODOS's `OBJC.816`) and `test/oocc/err/arpool-into.m`;
  `err/objc_at.m` no longer refuses `@autoreleasepool`.
- **`instancetype`** (oocc#249, a follow-up of the 2.0 plan's step G): a method's result type, the receiver's class
  at a send (the class named, a receiver typed `Foo *`'s class, the method's class for `super`; `id` through an `id`
  or a `Class`). `NSObject`'s `+alloc`, `+new` and `-init` are declared with it, so `[[Foo alloc] init]` is `Foo *`
  and a send through it is checked by `Foo`'s `@interface`, a warning if it lacks the method. The code is the same
  as with `id`. Named anywhere but a method's result, alone, it is an error; it is the compiler's typedef of `id`,
  so `typedef id instancetype;` is taken silently. **`?:` of two object pointers** now follows Objective-C's rule,
  as clang's: `id` (or `nil`, or a `Class`) on either side gives `id`, a class and its subclass give the
  superclass, and two unrelated classes give `id` with a warning; before, two object pointers of different types
  were an error (`x ? [Foo new] : nil`, `x ? foo : bar` with `Foo *foo` and `id bar`), as C's pointers are. New
  tests `test/oocc/err/instancetype-send.m`, `test/oocc/err/instancetype-compiles.m` (no message at all) and
  `test/oocc/err/instancetype-place.m`.
- **C11's threads on OODOS 2.17, and a library that threads may share** (oocc#254, step O1 of the oocs wiki's "OODOS
  threads and OOGS jobs"): `<threads.h>` for `cl65 -t oodos`, every call built over OODOS's `TH_START` to `TH_WAKE`
  (`thrd_`, `mtx_` with timed and recursive mutexes, `cnd_`, `call_once`, `tss_`), and `timespec_get`;
  `__STDC_NO_THREADS__` is no longer defined for `-t oodos`. The heap, each stream and the list of streams,
  `atexit`'s tables and the OO-AP are locked once a second thread has existed (a program that starts no thread links
  none of the locks' code), and `mktime` and `strftime` keep their locals on the stack. `errno` and `oodos_a`/`oodos_x` are each thread's, in its direct page (`$2A`-`$35`, the
  convention's next version: spec/abi-65816.md section 5); `oodos_a` and `oodos_x` are macros over `__oodos_a()` and
  `__oodos_x()`. Objects built before 1.15 that read `_oodos_a` or `_oodos_x` still link and read the main thread's
  last result, and may be called from the main thread only. What is still one thread at a time (`strtok`,
  `localtime`, the sixel encoder, Objective-C and the rest) is in the guide's new page, doc/guide/threads.md. A
  thread's stack is 2 KB. New tests in `test/oodos/threads.sh`, on OODOS 2.17's beta card on one CPU:
  `call_results_and_errno_are_each_threads`, `malloc_waits_for_the_heap` and `c11_threads_calls`. The oodos pin is
  oodos 404f8dc1.
- **The threads tests on two CPUs** (oocc#255): the ooe-6502 pin is raised to e63dc46f, which has kit oo2/0.16
  (the dual-816 card's), its two CPUs interleaved cycle by cycle, and the lock by bytes. `test/oodos/threads.sh` runs
  its five tests on that kit with CPU 1 on, checks at each boot that CPU 1 is running, and says how often each CPU
  was seen in the test program's code. The gate's workflow is the sdlc gate scaffold 3.
- **The gate runs on the fleet's Actions runner** (oocc#256): the gate of record is a run of `ci/check.sh` there, in
  oocc's own builder image (`tools/builder/`, `.gitea/workflows/gate.yaml`: the sdlc gate scaffold's). A job's clone
  has no history, so the steps are named by whoever starts the run: `ci/check.sh NAME...` runs the quick steps and
  the named ones, refuses a name the map does not know, and leaves the CHANGELOG check to `ci/check.sh changed` at a
  desk. With no `origin`, `ci/check.sh` finds the sibling repositories on the job's own server. `ci/ilp32.sh` builds
  its 32-bit-long cc65 with `OOCC_ILP32_CC` where that is set, as in the image, and in a linux/386 container
  otherwise, so a job with no Docker runs every step.

## 1.14.0 (2026-12-26, tag `oocc-1.14.0`)

Since 1.13.0: C99's `long long`, signed and unsigned, with every operator, its constants, the preprocessor's 64-bit
`#if`, and the library's 64-bit parts (`<stdint.h>`'s types, `strtoll` and its kin, `lldiv`, `printf`'s and
`scanf`'s `ll`), linked only by a program that uses them; `intmax_t` is now 64 bits. `-W +port32` warns of 32-bit
arithmetic that becomes a `long long`. C99's designated initializers and compound literals. `ldiv`, beside `div` and
`lldiv`. Under OODOS, output to a file that takes no more says so (`write`'s count, `printf`'s negative result,
`ferror`), and stdio's error paths are sound: no write past a stream's buffer after a failed flush, no bytes written
twice by a cut-short `fwrite`, and `fclose` closes the stream whatever its flush did. Objective-C's missed send is
fast again, and `raise()`'s messages end their line. On the benchmark set, from 1.13.0's ledger to 1.14.0's, all at
`-O`: every program 379 bytes (MEDIUM) or 649 (LARGE) larger, 85 and 147 of them `long long`'s in `printf` and the
rest stdio's error checks (oocc#225), and those that print 1.2% to 2.4% slower by those checks; `msgsend` 12.1%
(MEDIUM) and 11.3% (LARGE) faster (oocc#209); CC65.816 10.8% larger and 4.75% slower, by its 64-bit constants and
its new code; LD65.816 6.4% slower, on an `oodos.lib` 9% larger. Programs give the same results as before but where
they relied on what changed: an object built against 1.13 that uses `intmax_t` or `uintmax_t`, or calls `imaxabs`,
`strtoimax` or `strtoumax`, must be rebuilt; `<limits.h>`'s `LLONG_MIN`, `LLONG_MAX` and `ULLONG_MAX` are now
`long long`'s; under `--standard c99` an unsuffixed decimal constant from 2^31 to 2^32-1 is a `long long`; and
`write` to a full redirected output gives its short count, not the whole.

- **stdio's error paths** (oocc#225). After a flush failed and `clearerr`, the next `fputc`, `puts`, `printf` or
  `fwrite` wrote past the stream's buffer; now it flushes first and fails if it can't (and `printf` stops at a
  conversion whose output failed). A line-buffered `fwrite` cut short wrote some bytes twice once room came; and
  `fclose` left a stream open when its flush failed and ignored a failing close: it now closes the stream either way
  and gives `EOF`. `test/oodos/stdio_errors.c`.
- **`ldiv`** (oocc#210), its 8-byte `ldiv_t` returned by value, by the hidden address, beside `div` and `lldiv`: all
  three truncate toward zero, as C99 has it, and are modules of their own, so a program that doesn't call them links
  nothing new. `test/oocc/c/divs.c`, compared with the host's gcc build under run816 and under OODOS, and
  `test/oocc/c/noll.c`'s maps.
- **Output redirected to a file that takes no more reports it** (oocc#200). Under OODOS, `stdout`, `stderr` and
  `write()` to 1 and 2 said every byte was written when a redirected output's file was full or its card gone. Now
  `write` gives the bytes OODOS took, or -1, with `errno` OODOS's error (`ENOSPC` for a full volume), and `printf`
  goes negative, `fputs` and `fflush` give `EOF`, and `ferror` is set. `test/oodos/short_stdout.c`.
- **`long long`, C99's 64-bit integer** (oocc#123, oocc#216). The type, signed and unsigned, with every operator,
  conversion and constant: inline but for `*`, `/` and `%`, which call the runtime's 64-bit helpers
  (`libsrc/rt816ll.s`) unless the right operand is a constant power of two; arguments in 8-byte slots, results by a
  hidden address, and `rq`, the direct page's `$22-$29`, a 64-bit accumulator (spec/abi-65816.md). The
  preprocessor's `#if` arithmetic is 64 bits, as C99's `intmax_t`. Under `--standard c99`, an unsuffixed decimal
  constant from 2^31 to 2^32-1 is a `long long`, as C99 has it; the default mode keeps it `unsigned long` with its
  warning. The library: `<stdint.h>`'s 64-bit types and `INT64_C`/`UINT64_C`, `<limits.h>`'s `LLONG_MIN`,
  `LLONG_MAX` and `ULLONG_MAX` (they were `long`'s values), `strtoll`, `strtoull`, `atoll`, `llabs` and `lldiv`, and
  `printf`'s and `scanf`'s `ll`. `intmax_t` and `uintmax_t` are now 64 bits, so `%jd`, `PRIdMAX`, `imaxabs`,
  `imaxdiv` (new), `strtoimax` and `strtoumax` are too: an object built against 1.13 that calls those three must be
  rebuilt, their results now by the hidden address, and so must one that uses `intmax_t` or `uintmax_t` otherwise:
  that passes one to `printf` or `scanf` (`%jd`, `PRIdMAX`, `SCNdMAX`) or keeps one in a struct it shares, as its
  `intmax_t` was 4 bytes. The 64-bit conversions are modules of their own, linked when a
  program passes a `long long` (`printf`'s) or a pointer to one (`scanf`'s) to a variadic or unprototyped function:
  1.7 KB and 1.2 KB in MEDIUM, 2.2 KB and 1.4 KB in LARGE, with the runtime's helpers, 0.5 KB, in a program that
  links `printf` or `scanf` already (one without stdio links it too: 6.7 KB and 10.9 KB in MEDIUM, measured; see
  doc/guide/cc65.md); and when a literal format with `ll` or `j` is given to the `printf` or `scanf` families or a
  function with the `format` attribute, whatever its arguments' types. A program that passes neither links nothing
  new, and its `%lld` is printed as it stands. The library's headers declare their 64-bit parts in every mode, and
  `--standard c89`'s `long long` warning isn't given in them, as gcc keeps quiet in a system header: a C89 program
  includes them under `--warnings-as-errors`. `%d`, `%ld`, `strtol`, `atoi` and `atol` are
  unchanged, byte for byte; `printf`'s own module, which every program that prints links, is 5 bytes larger in
  MEDIUM and 13 smaller in LARGE, and `scanf`'s 136 and 202 smaller (the hook's test in, the `j` cases out, to the
  64-bit modules). The
  format warning checks `ll` and `j`. doc/guide/cc65.md and ooclib.md; `test/oocc/c/llprintf.c` and `llscan.c`,
  compared with the host's gcc build under run816, on the OO-2 and under OODOS, `test/oocc/c/noll.c`'s map,
  `test/oocc/err/llfmt.c`, and the differential suite's `llong` programs.
- **`-W +port32` for `long long`** (oocc#211). Arithmetic done in 16 or 32 bits whose result becomes a `long long`
  warns (`long long t = a_long * b_long`; write `(long long) a_long * b_long`), as does a `long long` stored,
  passed, returned or compound-assigned into a narrower integer where bits may be lost (not into a `_Bool`), and
  one cast to an `int` and widened again. doc/guide/cc65.md; `test/oocc/err/port32ll.c`.
- **C99's designated initializers and compound literals** (oocc#122). An initializer's element may name what it sets:
  `struct p a = { .y = 2, .x = 1 };`, `int b[4] = { [2] = 5 };`, in any order and through several steps (`{
  [1].to.y = 9 }`), in static and automatic objects alike; an array of unknown size takes its count from the highest
  index given (`int u[] = { [9] = 1 }` has 10 elements), and a later element replaces an earlier one for the same
  place. `(type) { list }` is a compound literal, an object of that type and an lvalue: `f (&(struct p){ 1, 2 })`,
  `int *q = (int[]){ 4, 5 };`, `sizeof (int[]){ 1, 2, 3 }`. Both were refused ("Expression expected"). Both are
  C99's: `--standard c89` refuses them, `c99` and the default take them. One difference from C, in
  doc/guide/cc65.md: a compound literal in a function is one static object, set again each time it is evaluated,
  not an automatic one (a recursive call or an interrupt evaluating the same literal shares it; and a static local
  may hold its address). Where C leaves the choice open: an element computed in a function and replaced by a later
  one isn't evaluated, as in gcc, and naming another member of a union keeps the rest of the earlier member's
  bytes. A designator can't yet name a member of an anonymous struct or union (oocc#221). A designator that names no
  element or member, an index past an array's end or below 0, or one that makes an array larger than 64 KB, is an
  error. An initializer is now held until its end and then written out in order: every program without designators
  compiles to the same output as before. `test/oocc/c/desig.c`, `test/oocc/c/complit.c`, `test/oocc/err/desig.c`,
  `test/oocc/err/desigc89.c`, `test/oocc/err/initfloat.c`, `test/oodos/desig.c`.
- **Objective-C's missed send is faster again** (oocc#209). A send that misses the cache searches the class's
  methods directly, not through `class_getInstanceMethod`: `msgsend` 12.1% (MEDIUM) and 11.3% (LARGE) fewer cycles
  than 1.13.0, near 1.12.0's again, for 46 bytes.
- **abort() and signals under OODOS** (oocc#196): `raise()`'s default messages end with a newline; what `abort()` and
  signal handlers do on OODOS is in doc/oodos.md, and `test/oodos/abort.c` tests them under OODOS and in run816.

## 1.13.0 (2026-12-25, tag `oocc-1.13.0`)

Since 1.12.0: C99's `_Bool`, a store made 0 or 1, with `<stdbool.h>`'s `bool` it; `--int-enums` and `#pragma
int-enums`, for code laid out as 16-bit DOS compilers lay out enums, and `-W +port32`'s warning of a wider value
stored into a one-byte enum; a negative enum constant before implied ones no longer stops the compiler, and CC65.816
compiles a function of many branches at `-O` in time. Under OODOS, POSIX's file calls (`open`, `read`, `write`,
`lseek`, `close`, `unlink`, `mkdir`, `rmdir`) on stdio's descriptors, with `fileno`; `read` and `write` give an
`ssize_t`, 32 bits; a large `fread` or `fwrite` moves by DMA, about 11 times faster for 64 KB; a `"+"` stream's
first operation may be either, output may follow input at the end of the file, and `ftell` on an append stream
counts from the file's end. Objective-C's runtime records protocols, sends `+load` before `main()`, and gives its
object API (2.0's steps A and B, previews, not yet frozen). On the benchmark set, from 1.12.0's ledger to 1.13.0's,
all at `-O`: every program 66 bytes (MEDIUM) or 92 (LARGE) larger and those that print up to 1.5% slower, by
`prepwrite`'s new test (oocc#203); `msgsend` 14% to 15% slower, its missed sends by the object API's method search
(oocc#184); CC65.816 0.8% larger and 0.7% slower, by its new code; LD65.816 6.3% slower, on an `oodos.lib` 8%
larger. Programs give the same results as before but where they relied on what changed: a `_Bool` store's low byte,
`fwrite`'s count for a size of 0, a `"+"` stream's refused first operation, an append stream's `ftell`, `read`'s and
`write`'s count past 32,767 as a negative one, or Objective-C records written by hand for 1.12.0's runtime.

- **A `"+"` stream's first operation, and `ftell` on an append stream** (oocc#203). `fopen` and `freopen` left a
  `"+"` stream's direction set by its mode, so `"r+"` refused a write and `"w+"` and `"a+"` a read until an `fseek`,
  with `EBADF` and the error indicator: now the first read or write sets it, as after an `fseek`. Output may also
  follow input without an `fseek` when the input met the end of the file, as C allows (not with an `ungetc` byte
  pending). And an append stream counted its position from 0, while each write goes at the end: after 10 bytes
  appended to a file of 1,000, `ftell` gave 10, and `fsetpos` from `fgetpos` went to the wrong place. Now, after a
  write, `ftell` and `fgetpos` count from the file's end: on an append stream they ask the system where the handle
  is (one seek, in those two calls only). doc/oodos.md; `test/oodos/streams.c` and fopen's OOCLib driver.
- **A large `fread` or `fwrite` moves by DMA** (oocc#177). A request at least as large as the stream's buffer (2 KB)
  takes `ungetc`'s byte and what the buffer holds (or writes what it holds), then goes straight to `FS_READ` or
  `FS_WRITE` on the caller's memory, which OODOS moves by DMA, instead of being copied through the buffer by the
  CPU. Each call is at most a bank's piece, split where the caller's buffer crosses a bank. Smaller requests keep
  the buffer, but one whose bytes cross a bank goes straight too (through the buffer its tail wrapped to the bank's
  start); `fwrite` copies into the buffer a run at a time, not a byte at a time; the console's streams are as they
  were, a request on them within one bank. A call moves at most 65,535 bytes. `fwrite` with a size or count of 0 now
  gives 0, as C says (it gave the count). doc/oodos.md; `test/oodos/streams.c` (mixed small and large requests,
  `fseek`, `ftell` and `ungetc` between them, update and append streams, 65,535 bytes at once, a buffer across a
  bank, records of 512 across one) and fread's OOCLib driver.
- **`-W +port32` warns when a wider value is stored into a one-byte enum** (oocc#175, DOOM's requirement C5). An enum
  is a byte where its values fit, an `int` on a 32-bit machine, and such a store keeps the low byte: an `int`, an
  `unsigned` or a wider enum assigned (`=` and the compound assignments but shifts), initialised, passed or returned
  into one, or a constant out of its range, as a `long` into one already warned. A value that fits doesn't: a
  constant in range, a comparison, `!`, `&&`, `||`, `i & 3`, a `?:` whose arms fit, a cast. It is by width, not sign.
  `--int-enums` makes it silent. A `boolean` byte has no rule of its own: `typedef _Bool boolean` (oocc#176) makes
  each store 0 or 1. doc/guide/cc65.md; `test/oocc/err/port32byte.c` and `port32byteok.c`.
- **`read` and `write` give an `ssize_t`, 32 bits, for counts past 32,767** (oocc#178). `<sys/types.h>` and
  `<unistd.h>` define `ssize_t`, a `long` (`size_t` stays a 16-bit `unsigned`), and `read` and `write` return it:
  a count up to 65,535, the most one call moves, comes back as itself, not negative as the `int` they returned
  gave it, and an error is still -1, in all 32 bits. A program that keeps the result in an `int` still compiles, and
  cuts a count past 32,767 back to a negative one as before: keep it in an `ssize_t`. `<limits.h>` has `SSIZE_MAX`,
  the type's limit. doc/oodos.md;
  `test/oodos/files.c` (65,535 bytes written and read whole, a short count at the end).
- **C99's `_Bool`, and `<stdbool.h>`'s `bool` is it** (oocc#176). `_Bool` is a type of the compiler's own, one
  byte, and a value stored in it by assignment, initialisation, argument, return or cast is made 0 or 1, the value
  compared with 0, from integers of every width, pointers (all 24 bits of a far one) and enums: `bool b = 256;` and
  `b = 0x10000L` are true. With cc65's `typedef unsigned char _Bool`, gone from `<stdbool.h>`, a store kept the low
  byte, and `bool b = 256;` was false. `++` makes it 1 and `--` flips it; `b += x`, `b <<= n` and the rest work in
  the promoted type, the result made 0 or 1; a `_Bool` bit-field is one bit, stored the same way. A value already 0
  or 1 (a comparison's, `!`, `&&`, `||`, another `_Bool`'s) is stored with no test, in less code than into an
  `unsigned char`. A pointer converts to `_Bool` without a cast and without the warning a narrower integer gets.
  `_Bool` is its own type: a `bool *` is not an `unsigned char *`, and the two don't match in a redeclaration. An
  old-style (K&R) definition's `_Bool` parameter isn't converted on entry when called with no prototype in scope:
  give it one. `--standard c89` has no `_Bool`; there `<stdbool.h>` keeps the `unsigned char` typedef, so `bool`
  still compiles. `c99` and the default have it. Nothing in the library or its headers used the typedef.
  doc/guide/cc65.md; `test/oocc/c/bool.c`.
- **POSIX's file calls, built for OODOS, on one set of descriptors with stdio** (oocc#174). `oodos.lib` builds
  `open` (`O_RDONLY`, `O_WRONLY`, `O_RDWR`, `O_CREAT`, `O_EXCL`, `O_TRUNC`, `O_APPEND`; the mode argument taken and
  not used), `read`, `write`, `lseek`, `close`, `unlink`, `mkdir` and `rmdir`, over OODOS's file calls, each setting
  `errno` from OODOS's error by the table doc/oodos.md gives (`EBADF` for a descriptor not open, or not open for
  that). The descriptors are stdio's, as they were: 0 to 2 the console, a file's its OODOS handle plus 2, so
  `read(0, ...)` reads the console as `stdin` does, `write(1, ...)` goes where `stdout` goes, and `fileno()`, new in
  `<stdio.h>` (cc65's mode) in every library, gives a stream's descriptor for `read` and `write`. Each call is a
  module of its own, and `close` and `unlink`, in one module with `isascii` and the byte swaps before, are a module
  each in every library: a program with its own `close` now links beside the library's `remove`, which One Off
  Doom's port couldn't (its requirement C6). A program that carries its own of any of these calls still links, and
  stdio's numbering is unchanged. `test/oodos/files.c`, and `test/oodos/lean/`'s `ownclose.c`, `writeonly.c` and
  `readfile.c`, whose maps run.sh checks.
- **CC65.816 compiles a function of many branches at -O in time** (oocc#181). PromoteSlots weighs each use of a stack
  slot by the loops it is in, and found the loops by looking up every branch's target, from every insn, by a search
  of the whole function: its cost grew with the cube of the function's size. A test function of about 140 lines and
  many checks (One Off Doom's file calls' test) took CC65.816 on the OO-2 past 40,000 million cycles, cc.sh's limit
  for a run, and the host's cc65 2,000 million instructions. Each target is now found once: the same function takes
  CC65.816 about 3,600 million cycles and the host's cc65 160 million instructions. The code made is the same
  (ci/identity.sh: SAME). `test/oodos/branches.c`, which test/oodos/cc.sh compiles with CC65.816 on the OO-2
  at `-t oodos -O`, whatever its place in the list.
- **`--int-enums` and `#pragma int-enums`: every enum type `int`** (oocc#173). By default an enum whose constants
  fit in a byte is one byte, as in cc65; code written for a 16-bit DOS compiler (Borland's, Microsoft's) expects two,
  and reads and writes its structs and files by `sizeof`. Under the option every enum type is `int`, two bytes and
  signed: `struct { boolean b; int x; activetype a; }` is 6 bytes, as there, not 4. An enum with a constant outside
  `int`'s range keeps its type and warns. cl65 passes the option on. No public header of the library, `os.h` or
  OOGS's puts an enum type in its interface, so a program compiled with it links with them unchanged. The default is
  unchanged: the same output for every program. doc/guide/cc65.md, "Enums"; `test/oocc/c/intenums.c`,
  `test/oocc/err/intenums.c`.
- **A negative enum constant followed by an implied one no longer stops the compiler** (oocc#180). `enum {a = -2,
  b, c};` or `enum {E_X = -3, E_Y, E_Z};` gave "Internal compiler error: Unexpected failure with GetEnumeratorType"
  on a 64-bit host, from upstream cc65 (only -1 worked); now `b` is -1 and `c` 0. Programs that compiled before are
  unchanged. UPSTREAM-BUGS.md; `test/oocc/c/negenums.c`.
- **Objective-C's runtime records protocols, and sends `+load` before `main()`** (oocc#183; 2.0's step A, a preview, not
  yet frozen). A class or metaclass record and a category record grow from 24 bytes to 30: at their end, a list of the
  protocols the class adopts or the category adds, and its count. A protocol record is new, 42 bytes in `OBJC_CONST`:
  its name, the protocols it adopts, its required and optional instance and class methods as lists of selectors, its
  size and its flags. The runtime exports `__objc_abi_2`, which every module that writes records must import
  (`.forceimport`), so records written for another layout fail to link. Before `main()` and C's constructors, the
  runtime's constructor sends `+load` to each class that has one of its own, a superclass before its subclasses, then to
  each category that has one. Records written by hand for an earlier release's runtime must add the six bytes (0 and 0
  for none) and the import; a program with no `+load` runs as before. spec/abi-65816.md section 14, `<objc/objc.h>`;
  `test/oocc/objc`.
- **Objective-C's runtime: its object API** (oocc#184; 2.0's step B, a preview, not yet frozen). `<objc/objc.h>` gives
  `class_createInstance` and `object_dispose` (objects from the heap, zeroed, `isa` set), `object_getClass`,
  `class_getSuperclass`, `class_getName`, `class_getInstanceMethod`, `class_respondsToSelector`,
  `class_getMethodImplementation`, `class_conformsToProtocol` (a class's own protocols and its categories', and those
  they adopt, not a superclass's, as Apple's and GNU's runtimes; two protocol records the same by address, or else by
  name), `protocol_conformsToProtocol`, `protocol_getName`, `sel_registerName` and `sel_getUid` (ld65's selectors found
  by name, others made at run time and numbered on from them), and `objc_msg_lookup`, a send from C for
  `performSelector:`; and `BOOL`, `YES`, `NO` and `Method`. Each is a library member of its own, or with its kin, so a
  program links only what it calls. A method an object lacks is now sent to its class's `doesNotRecognizeSelector:`, if
  it has one, before the runtime says so and aborts as before; a send of one by a `_stk` entry (a struct result, a
  variadic method), which read the wrong `self` and ran away, now does the same. `sel_getName` gives 0 for a number that
  is no selector. spec/abi-65816.md section 14; `test/oocc/objc/api.c`, `abort.c`.
- **oocc adopts the sdlc setup phase, through its hub** (oocc#204). AGENTS.md's settings name oocs as the hub whose
  rules oocc follows, the skill they were written for and that the work is coordinated, with `ci/check.sh changed`
  as the gate and what it takes today; the owner accepted the setup on 2026-12-25. No change to how oocc is built or
  tested, or to what it makes.

## 1.12.0 (2026-12-23, tag `oocc-1.12.0`)

Since 1.11.0: `-O2`, which unrolls counted loops by two, with `-O1`, `-Os` (for now `-O`'s code) and `#pragma
optimize`'s levels; under `-O`, a far pointer stepped in place no longer reads a word it doesn't use; and, for
programs under OODOS 2.14, `argv[0]` as the program's full path, `getenv`, `setenv` and `unsetenv`, `spawnvp` looking
for a program in `PATH` alone, as OODOS's shell does from 2.15, and CA65.816 and LD65.816 finding their folders
without `-I` or full paths. The bench's figures are now the same in any folder, and the test pins follow oodos's and
ooe-6502's `main`, with the S1 trial on oocc's own runner. On the benchmark set, from 1.11.0's ledger to 1.12.0's,
all at `-O`: every LARGE program 27 bytes smaller and up to 0.2% faster; CC65.816 3.7% larger and 0.5% slower, by
the compiler's new code for `-O2`; CA65.816 and LD65.816 about 1.2 KB smaller, as they no longer link `realpath`;
LD65.816 0.6% slower, on a larger `oodos.lib`. `-O2` against `-O`, in one tree: the `column` kernel 2.6% (MEDIUM) and
2.9% (LARGE) faster for about 180 bytes, none slower. Programs give the same results as before; a program that read
`argv[0]` as `""` or relied on `spawnvp`'s fixed places sees OODOS 2.14's path and `PATH` instead.

- **`-O`: a far pointer stepped in place reads no word it doesn't use** (oocc#164). `++*pp;` or `--p->pos;` as a
  statement, on a far pointer reached through another (every pointer in LARGE, `__far` ones in MEDIUM), read the
  pointer's high word after the step for a value nothing used: `ldy #n / lda [rN],y`, 5 bytes and 10 cycles. It goes
  now, but where the pointer is volatile. On the benchmark set, every LARGE program 27 bytes smaller (the library's
  `strtol`, which `printf` links), `hanoi` 0.2% and `pr1220` 0.1% faster, the OODOS tools as fast or faster but for
  CA65.816 (212 cycles more in 760 million), none bigger but CC65.816, whose own code grew by the step.
  `test/oocc/c/farstep.c`.
- **The pins move to oodos's and ooe-6502's `main`; s1 on oocc's own runner** (oocc#159, oocc#162). oodos removed
  `tools/mk816.py` and `test/s1`, so `test/oodos/ld65.sh`'s cross-check against mk816's links is retired (OODOS's own
  loader, in the OODOS suites, and `banks.py` check ld65's `.816` files), and `test/oo2/s1.sh` runs the S1 trial,
  whose sources are now in `test/oo2/s1/` under oocc's own header, on oocc's `oo2run` (which gains `--zero` and
  `--dump`), holding its COM1 lines and RAM device to the host's build byte for byte, in both models. The oodos pin
  moves to 40c7d0a, ooe-6502's to 2e82c77, and the four card pins name kit `oo2/0.15`. Tests only: the tools and
  libraries are unchanged.
- **The libraries no longer name the folder they were built in** (oocc#166). Each object named `longbranch.mac` by
  the tree's full path, so `make lib` in two folders gave different libraries, and the bench's LD65.816 cycles moved
  with the tree's folder. Now each names it `../asminc/longbranch.mac`, and one commit's libraries are the same bytes
  in any folder (with `SOURCE_DATE_EPOCH` set). The code is unchanged. doc/guide/profile.md, "Like for like".
- **`-O2`, `-O1` and `-Os`, and `#pragma optimize`'s levels** (oocc#127). `-O2` does all `-O` does and unrolls counted
  loops by two: `for` loops counting with `<`, `>` or `!=` by one, and `while (n--)`, the body made twice and tested
  once a pair, the count's parity choosing the copy to start in. A `while (n--)` whose body never names n halves n
  once, so the pair has one `n--`. A loop with its own `break` or `continue`, a `goto`, a label, inline assembly, a
  store to its counter or bound, a `signed char` counter compared as unsigned with `<` or `>`, or a body over 160
  bytes (times `--codesize` over 100) is left as it was; where the counter's or bound's address is taken, each body
  keeps its test. `-O1` is `-O`; `-Os` makes `-O`'s code for now; the last level given counts. `#pragma optimize`
  takes `0`, `1`, `2` or `s` besides `on` and `off`, and `on` is the command line's level. `--opt-off Unroll` turns
  the unrolling off. `-O`'s code is unchanged. On the benchmark set, `-O2` against `-O`: the `column` kernel 2.6%
  (MEDIUM) and 2.9% (LARGE) faster for about 180 bytes, `msgsend` 2% faster for 860, the OODOS tools up to 0.4% faster
  for up to 3.5 KB, none slower. doc/guide/cc65.md, "Optimizing". `test/oocc/c/unroll.c`.
- **`spawnvp` looks for a program in `PATH` alone, as OODOS's shell does from OODOS 2.15** (oocc#163, step 2 of
  oodos#214). A name with `:` or `/` still runs as the path it is. Any other is looked for in `PATH`'s entries
  (`getenv`), in order: split at `;`, the spaces at either end of each dropped, an empty one passed over; a relative
  entry (`.`, `BIN`, `../BIN`, `/BIN`) read from the current folder at each search; in each, the name as it is, then
  with `.816`, then with `.APP`. An entry too long for a path of OODOS's 511 characters is passed over whole, never
  cut short. The fixed places, the current folder and then `SYSTEM:/System/Commands`, are gone: with `PATH` unset
  or empty a bare name is `ENOENT`, and so it is on an OODOS before 2.14, which has no environment. doc/oodos.md;
  `test/oodos/env.sh`'s `ENV.816 spawnvp`.
- **A program's own path, and an environment, under OODOS 2.14** (oocc#158, step 3 of oodos#40). `argv[0]` is now
  the program's file as a full path, `NAME:/a/b/PROG.816` (a bundle's `COMMAND.816`), however it was run, from
  OODOS 2.14's `PROC_PATH`; on an older OODOS it is still `""`. `getenv` reads the program's environment, which
  OODOS 2.14 copies from its caller at each load: once, into a heap copy of its exact size (at most 4,097 bytes), and
  its pointers stay valid until the program sets a variable. `setenv` and `unsetenv` (POSIX's, in `<stdlib.h>`) set
  or remove the program's own variables, which the programs it runs get a copy of. Names are found without case, as
  OODOS compares them. **CA65.816 and LD65.816 find their folders** as the host's tools do: the `OOCC_*`
  variables first, then beside their own program, so in the host's layout (`OOCC/BIN/CA65.816` beside
  `OOCC/ASMINC`, `OOCC/CFG` and `OOCC/LIB`) they need no `-I`, `-C` or paths; a folder named `BIN` means its
  parent, any other folder is searched itself. Their messages keep the host's names (`ca65:`). `<oodos.h>` gains
  `PROC_PATH`, `PROC_ENVGET`, `PROC_ENVSET`, `PROC_ENVLIST`, their blocks and the environment's limits.
  doc/oodos.md, "The command line", "The environment" and "ca65 and ld65 on the OO-2". `test/oodos/env.sh` runs on
  OODOS 2.14's card, a pin of its own (`test/oodos/env-card.pin`, kit `oo2/0.13`), while the other suites stay on
  `card.pin`'s, where `argv[0]` stays `""`.

## 1.11.0 (2026-12-22, tag `oocc-1.11.0`)

Since 1.10.0: `--opt-off` as a documented option; dead loads of a long's unused half gone under `-O`, with every read
of a volatile object kept, and a volatile object read whole through a narrowing cast; and, for programs under OODOS
2.14, the OO-AP math card from C (`<ooap.h>`) and sixel images (`<sixel.h>`). As a preview of oocc 2.0, not frozen and
open to change before 2.0: constant class data in a far bank and categories, whose new lines **a linker config of your
own that links the Objective-C runtime must add** (doc/guide/ld65.md, FEATURES). On the benchmark set, from 1.10.0's
ledger to 1.11.0's: every corpus program 54 bytes smaller in MEDIUM and 90 in LARGE, and up to 1.0% faster; CC65.816
0.3% faster (0.1% larger), CA65.816 as before; Objective-C's `msgsend` kernel 5% slower (a cached send is unchanged; a
miss does more). LD65.816, DIR, COPY and OOFS.BIN take more cycles on more input: `oodos.lib` and the tree's
`include/` they read gained the OO-AP's and the sixel library's files. Programs give the same results as before,
except that a volatile object read through a narrowing cast is now read whole. `-O2` and `-Os` (oocc#127) are in 1.12,
not this release.

- **MEDIUM's dead low-word load after a shift gone** (oocc#156): under `-O`, `(unsigned)(*p >> 16)` through a near
  pointer read the high word into X (`ldx a:$0002,y`), then the low word into A (`lda a:$0000,y`), and then replaced
  A (`txa`). The low word's load goes now, as oocc#152's far form did; a volatile long's stays.
  `test/oocc/c/deadload.c`.

- **Two more dead loads of a long's half gone** (oocc#152): under `-O`, in MEDIUM, `*p & 0xFF` on a long read its
  high word into X (`ldx a:$0002,y`, straight before the low word's load) and then replaced X; and through a far
  pointer (every pointer in LARGE), `(unsigned)(*p >> 16)` read the low word into A (`lda [r0]`, after the high
  word's `lda [r0],y / tax`) and then replaced A. Both loads go now; the object is still read by its other half's
  load. A volatile object's reads all stay: the compiler now marks the loads of a volatile read through a near
  pointer too, as it did through a far one. `test/oocc/c/deadload.c`.

- **A volatile object read through a narrowing cast is read whole** (oocc#151): `(int)*p` or `(char)*p` on a
  `volatile long *p` read only the low word, with or without `-O`, in both models, as the cast narrowed the read
  before the load. C counts the read as an access to the whole object, and a device register may latch or clear when
  its high word is read. A volatile object is now read whole, then narrowed; a non-volatile one is still read only in
  the part the cast keeps. `test/oocc/c/volcast.c`.

- **A far long's unused high word no longer read** (oocc#148): under `-O`, a long read through a far pointer (every
  pointer in LARGE, a `__far` one in MEDIUM) whose high word is dropped, `p->l & 0xFF`, loaded the high word into A
  and replaced it at once by the low word's load. That load goes now (`ldy #n / lda [rN],y` straight before
  `lda [rN]` through the same pointer). A volatile object's reads all stay: the compiler marks the loads of a
  volatile read through a far pointer, and the optimizer never removes a marked load. On the benchmark set, against
  main: LARGE's programs 0.01% to 0.78% fewer cycles and about 70 bytes smaller (the library's `printf` and `scanf`
  code), CC65.816 0.30% faster, `msgsend` 0.6% faster in both models. `test/oocc/c/farword.c`.

- **`--opt-off`** (oocc#128): `cc65 --opt-off Name[,...]` (or `--opt-off=Name,...`) turns those optimizer steps
  off, as `OOCC_OPT_OFF=Name,...` does, for finding which step a wrong result comes from or what a step is worth;
  cl65 passes it to the compiler. The variable stays. doc/guide/cc65.md, "Optimizing". `test/oocc/run.sh` checks
  that both forms, in cc65 and cl65, give what `OOCC_OPT_OFF=Inline` gives.

- **Sixel images from C** (oocc#143): `<sixel.h>`, in `oodos.lib`, writes a sixel image, which OODOS 2.14's
  terminals draw. `sixel_write` takes an indexed image (a byte a pixel) and a palette of up to 256 RGB colours and
  writes the string, `ESC P` ... `ESC \`, to any stream: `stdout` shows it on the screen, a file keeps it. Bands of
  six rows, each colour in a band as one run, repeats as `!`, the colours as registers in percent. An image larger
  than a bank goes in pieces of rows (`sixel_begin`, `sixel_rows`, `sixel_end`). A median-cut quantizer
  (`sixel_quant_*`) makes a palette and the indices from RGB444 or RGB888 pixels, in pieces too. Our own code, with no
  floating point; a program links it only if it uses it (about 2.6 KB, and 5.8 KB more for the quantizer).
  doc/oodos.md, "Sixel images". `test/oodos/sixel.sh` writes six images on the emulated OO-2, which libsixel's
  `sixel2png` decodes on the host to the same pixels, and shows one on the main screen's terminal, whose layer 1 has
  every pixel of it (oodosrun's new `-t`, a line typed on terminal 0, and `-L`, layer 1 read from the video card). Its
  card is a pin of its own, `test/oodos/sixel-card.pin`, OODOS 2.14 beta build 91 with kit `oo2/0.13`.

- **The OO-AP from C** (oocc#140, CF1 of the OO-AP plan): `<ooap.h>`, in `oodos.lib`, gives a program under OODOS
  2.14 or later the OO-2's math card through OODOS's group `$15`: `ooap_open`, `ooap_require` and `ooap_close`, and
  the card's scalar operations on 32-bit values held as plain bits (`uint32_t`, IEEE single, or MBF32, INT32 or
  FIXED by `ooap_format`): add, subtract, multiply, divide, compare, square root, floor and truncate; sin, cos, tan,
  atan, atan2, exp and log; conversions between any of the card's formats; and numbers as text and back
  (`ooap_ftoa`, `ooap_atof`). No compiler float is needed. A program that needs the card and can't have it says
  "OO-AP in use" when another program holds it, or "OO-AP required" when there is none, and exits with 1
  (`ooap_require`). The library drives the card's registers itself, with no system call per operation: about 340
  cycles an add, a multiply or a divide on the emulated card, the call included. The card's names come from ooap's
  own header, vendored in `include/ooap/` from ooap at `util/run816/ooap.pin` (ooap-0.5). doc/oodos.md, "The
  OO-AP". `test/oodos/ooap.sh` runs ooap's test vectors for C's mode through the library on the emulated OO-2 with
  the card fitted (oodosrun's new `-a`), bit for bit, and the two refusals. Its card is a pin of its own,
  `test/oodos/ooap-card.pin` (`ci/fetch-card.sh --pin`), an OODOS 2.14 beta card with group `$15`; when 2.14 is
  published, `card.pin` moves to it for every suite and `ooap-card.pin` goes. `util/run816/ooe-6502.pin` moves to
  ooe-6502 `c68362f`, for the test API's OO-AP switch (0.14.0), kit `oo2/0.13` and exact typing.

- **2.0's groundwork: constant class data in a far bank, with tables of classes and categories** (oocc#118,
  doc/design/objc-message-send.md section 4). **A preview of oocc 2.0, not frozen**, as 1.10.0's message send was.
  Nothing changes for a C program. Class and metaclass records go in `OBJC_CLASS`, every one in one bank, and their
  method lists, names and categories in `OBJC_CONST`: constant, read where they lie, out of the data bank. A
  category (`struct objc_category`) adds instance and class methods to a class, and replaces the class's own of the
  same selector, the subclasses' sends included; `objc_getClass` finds a class by name. ld65 lists every class and
  category a module marks (`.CONDES name, 5` and `6`) in two tables of far pointers; before `main()` a constructor of
  the runtime's links each category into its class's state record, which grows from 6 bytes to 10 (a hand-written
  1.10 state record needs the 4 more, 0). Every config oocc ships for a crt0 (run816's, the OO-2's and OODOS's) now
  has `SELECTORS`, the two tables and the three segments; under OODOS they are a `.816` segment of their own,
  `OBJC`, bank-aligned, so a program with Objective-C has one segment fewer for code. **A config of your own that links
  the Objective-C runtime needs the new lines** (doc/guide/ld65.md, FEATURES). A cached send is unchanged, 179
  cycles; a miss costs more (doc/design/objc-message-send.md section 7). spec/abi-65816.md section 14 gives the
  records' layout. test/oocc/objc (three classes and a category across two modules; it replaces
  test/oocc/c/objc.c), run in run816 in MEDIUM and LARGE, plain and `-O`, and as an OODOS program, against the
  host's build.
- **Typed text comes out as written** (ooe-6502#73): `ooe-6502.pin` moves to c68362f, whose test API types text
  exactly as written on every kit, so `oodosrun -k`'s `type` lines no longer come out with their letters' case
  swapped. test/oodos/profile.sh's key script already types the text it means.
- **TRADEMARKS.md** names OOGS and OOGUI among One Off Endeavors' trademarks (oocs#33).

## 1.10.0 (2026-12-19, tag `oocc-1.10.0`)

Since 1.9.0: `-O` inlines small static functions; constructors, which every crt0 now runs before `main()`, with ld65's
`CONDES` taking 24-bit entries (**a linker config of your own that links one of oocc's crt0s must add the `CONDES`
line below**); and, as a preview of oocc 2.0, not frozen and open to change before 2.0, ld65's `SELECTORS` feature
and the Objective-C runtime's message send (`<objc/objc.h>`, `libsrc/objc/`). On the benchmark set, from 1.9.0's
ledger to 1.10.0's: CC65.816 1.3% faster (0.8% larger), CA65.816 1.3% faster, LD65.816 0.4% slower and 2.0%
larger (ld65's `SELECTORS` code); DIR, COPY and OOFS.BIN as before on the same files; every program 30 bytes
larger and 9 cycles longer at its start (crt0's constructor call). Programs give the same results as before. `-O2`
and `-Os` (oocc#127) and `--opt-off` (oocc#128) are in 1.11, not this release.

- **Constructor tables** (oocc#116; 2.0's groundwork): `__attribute__ ((constructor))` on a C function has crt0 call
  it before `main()`, once the library is ready, in every model and under OODOS; assembly's `.CONSTRUCTOR name, n`
  too, higher priorities first. ld65's `CONDES` takes `entrysize = 4`: entries of a 24-bit address in 4 bytes, as a
  function pointer or far data pointer is stored, so a table holds functions and far data in any bank, and is
  relocated in a `.816`; 2 stays the default, and a 2-byte table links as before. A range error in a table's entry
  now names the line its symbol is defined on (it failed an internal check). Each crt0 is 30 bytes larger, and a
  program with no constructors spends a few cycles more at its start. spec/abi-65816.md section 13;
  test/oocc/condes, run in run816 in MEDIUM and LARGE and as an OODOS program.
  **A config of your own that links one of oocc's crt0s must add the constructor table's line**, or the link fails,
  "Unresolved external `__CONSTRUCTOR_TABLE__`":

  ```
  FEATURES {
      CONDES: type = constructor, label = __CONSTRUCTOR_TABLE__, count = __CONSTRUCTOR_COUNT__,
              segment = RODATA, order = decreasing, entrysize = 4;
  }
  ```

  Every config oocc ships has it (doc/guide/ld65.md, FEATURES). A freestanding image, with no crt0, needs nothing.
- **`-O` inlines small static functions** (oocc#126): a call to a static function of the same file whose code, less
  its RTL, is 16 bytes or fewer and straight (no branch, call, inline assembly, stack use or static local: an
  accessor such as `SB_GetIndex`, `SB_GetLen` or `CollCount`) is replaced by that code, and the steps after it work
  across it. A copy nothing calls any more, and whose address isn't taken, is left out. `OOCC_OPT_OFF=Inline` turns
  it off, and then the output is main's. CC65.816 compiling yacc.c 1.32% faster (937.1M to 924.7M cycles; 786,000
  of its 1.19M calls to the five accessors oocc#101 measured made inline) and 0.76% larger (+4,533 bytes); CA65.816
  1.3%, LD65.816 0.6%, DIR 0.3%, COPY and OOFS.BIN 0.1% faster; the corpus programs unchanged but MEDIUM's malloc
  (0.03% slower, 3 bytes larger, from the library). `SB_AtUnchecked` (an argument on the stack) and `GetUnqualRawTypeCode` (19 bytes) are left to oocc#127.
  test/oocc/c/inline.c.
- **2.0's groundwork: the Objective-C message send** (oocc#117, doc/design/objc-message-send.md, the owner's answers
  of 2026-12-19). **A preview of oocc 2.0, not frozen:** `SELECTORS`, `<objc/objc.h>` and `libsrc/objc/` may change
  before 2.0. Nothing changes for a C program. ld65 has a `SELECTORS` feature: Objective-C selectors, imported
  as `__sel_<name>` and defined by no module, made unique at link time as 16-bit numbers, with a table of their
  names (doc/guide/ld65.md); run816's two configs have it. The runtime's messenger, in assembly (`libsrc/objc/`,
  `<objc/objc.h>`), probes a 1 KB method cache and leaves by `RTL` into the method, with a lookup in C on a miss
  that sends `+initialize` first. The call form is spec/abi-65816.md section 14, 2.0's and not yet frozen. A cached
  send costs 179 cycles in util/bench's new msgsend kernel, 95 more than a direct call and 45 more than a call
  through a pointer (the spike's was 717). test/asm/selectors, test/oocc/c/objc.c.

## 1.9.0 (2026-12-19, tag `oocc-1.9.0`)

Since 1.7.0 (1.8 was closed without a release, and its work is here): faster code, from 1.6's profiler run on EDIT
and Basic's IDE (the P6 fixes: string routines in assembly, printf and fread without a divide, a cheaper 8-bit
multiply and divide) and on two loops from DOOM (new `-O` steps, more of a loop's values kept in r4-r7, a 16 x 16 ->
32 multiply). On the benchmark set, from 1.7.0's ledger to 1.9.0's: LD65.816 7.6% faster, CC65.816 6.3%, OOFS.BIN
4.0%, the shell's DIR 3.9%, CA65.816 3.0%, COPY 2.8%, and the MEDIUM and LARGE programs 0.7% to 12.7%, nearly all
3% to 6% smaller (CC65.816 2.9% larger); DOOM's column loop 205 cycles a pixel to about 106. `-W +port32` warns of
code written for a 32-bit `int`, and `format` (on by default) of a `printf` or `scanf` format that doesn't fit its
arguments. The tools follow `SOURCE_DATE_EPOCH`. Programs give the same results as before.

- **The 32-bit divide's word steps four to a pass** (oocc#101): `rt816.s`'s `udivw`, which divides a 32-bit value by
  a divisor of 1 to $FFFF a word at a time (printf's digits, divided by 10), counted and branched after every one of
  its 16 steps. Four steps to a pass save about 60 of a call's 79 cycles of counting for 54 bytes: the corpus
  0.5% to 3.5% faster (cf, hanoi and pr1220 3.4% to 3.5% in MEDIUM), CC65.816 0.3%; every program that divides a
  long 54 bytes larger.
- **PromoteSlots weighs loops by their kind** (oocc#101): `-O` kept a loop's words in r4-r7 as if every loop ran 16
  times, and counted each branch back to a loop (its `continue`s) as one more loop within it (256 a use). A counted
  loop (a word stepped by a constant and tested before the loop's branch: a decrement to zero, an index against a
  bound) is still weighed 16 a use; a loop that stops on data (a pointer walked, a character or a call's result
  tested: OOCLib's `strtox_main`, `malloc`'s free list, which often run once or twice a call) 4; the branches back
  to one target are one loop. MEDIUM's corpus 0.0% to 3.5% faster (cf, 8q and hanoi 0.5% to 0.9%: what oocc#114's
  weighing cost them) and 0.3% to 0.9% smaller; column's loop as before; LD65.816 1.6% and CA65.816 0.4% faster;
  CC65.816 0.06%, COPY, DIR and OOFS.BIN 0.1% to 0.2% slower. test/oocc/c/loopkind.c.
- **A far pointer argument used from A and X again** (oocc#101): since oocc#110 let X be dead at a function's
  return, `-O`'s FarPointer step rewrote a function given a far pointer and returning a word (cc65's `SB_GetIndex`,
  `SB_GetLen`, `CollCount`) to push the pointer and read it back from the stack, 28 cycles and 8 bytes a call more.
  FarPointer now leaves a pointer X still holds alone. LARGE and OODOS only: CC65.816 4.6% faster (it was 1.3%
  slower after oocc#124), CA65.816 2.5%, LD65.816 1.9%, the corpus in LARGE 0.0% to 0.4%; 0.1% to 0.5% smaller.
  test/oocc/c/farptrarg.c.
- **Warnings for code ported from 32-bit machines** (oocc#120): code written for a 32-bit `int` is correct C under
  oocc and means something else. `-W +port32` (off by default) warns of a 32-bit value made a 16-bit `int`,
  `unsigned` or enum where bits may be lost, of `*`, `<<`, `+` or `-` done in 16 bits and then widened to 32, of a
  32-bit value cast to a 16-bit `int` and then widened again, and of `int op= long`. On by default: `format`, a
  `printf` or `scanf` format that doesn't fit its arguments (`%i` given a `long`), for the C library's and conio's
  families and any function with `__attribute__ ((format (printf, N, M)))`, which is now accepted (it was "Illegal
  attribute"); and `const-comparison` now also warns of a 16-bit value compared with a constant out of its range
  (`if (i > 180224L)`). `--warnings-as-errors` covers them all. On One Off Doom's game code, `-W +port32` warns at
  every bug its 16-bit audit found (`I_Error`'s formats once it carries the attribute), and after the fixes only
  where the audit's reviewed list says the value fits.
  [doc/guide/cc65.md](doc/guide/cc65.md#warnings--w).
- **The profiler counts the block-move stubs as the program's** (oocc#93): in LARGE, `memcpy`, `memmove` and `memset`
  run a stub they build on the program's stack. oodosrun's `-p` counted it as OODOS's, and `report --os-labels`
  named it after the nearest OODOS label (`mg_p`). The harness now counts code on the program's own stack as the
  program's and writes a `stack` line, and ooprof lists it as `(block-move stubs on the stack)`. Nothing runs faster;
  the split is right: in EDIT's P6 profile (oocc#88), OODOS on EDIT's behalf is 4.8 M cycles, not 27.1 M.
- **`strchr`, `strrchr`, `strcpy` and `memchr` in assembly** (oocc#90): `libsrc/string/`, in both models, as
  `memcpy` and `memmove` are, in place of PDCLib's C loops (48 to 65 cycles a character): a loop with 8-bit A, about
  17 to 19 cycles a character; `strrchr` now goes through the string once. `<far.h>`'s `_fstrchr`, `_fstrrchr`,
  `_fstrcpy` and `_fmemchr` for MEDIUM are the same routines. What they return is as before; PDCLib's tests for the
  four run against them (`test/oocc/ooclib.sh`), and `strrchr`'s has a case for a character that isn't there. In
  EDIT's P6 profile (oocc#88) the four cost 4.6 M cycles, not 16.6 M: EDIT's busy cycles 159.6 M to 147.6 M (−7.5%),
  its start and loading a 40 KB file 3.3 s to 2.2 s.
- **No divide in `fread` for one element, nor in `calloc` for small factors** (oocc#91): `fread (&x, 2, 1, fp)`
  divided twice, about 590 cycles each: once to check for overflow and once for the count it returns. With `nmemb` 1
  there can be no overflow, and the count is 1 if the element was read whole, else 0. `calloc` (both heaps) skips its
  overflow divide when both factors are below 256. `fwrite` had no divide. What they return is as before; `fread`'s
  driver gains a whole and a cut-short single element, and `test/oocc/c/heap.c` a `calloc (256, 256)` that
  overflows. In Basic's IDE's P6 profile (oocc#88) the 16-bit divide's 3,384 calls become 1: its busy cycles fall
  from 34.3 M to 32.2 M (−6.1%), and its start from 1.13 s to 0.93 s. EDIT's busy cycles fall by 0.8%.
- **Fewer passes in the runtime's 16-bit multiply and divide for small operands** (oocc#92): `n816_mul16` makes a
  pass for each bit of its multiplier, up to the highest bit set. The multiplier is now the smaller operand, so an
  operand below 256 takes 8 passes at most; in the P6 profiles (oocc#88) it is 3 on average, where it was 5. The
  16-bit divide takes 8 passes, not 16, for a dividend below 256: 56% of the IDE's divides and 73% of EDIT's. A
  divide by 0 keeps the long way and gives what it gave before. Results are as before; `test/oocc/c/muldiv.c`
  gains operands just under and over 256 in both places. In P6, the multiply and divide cost 22% to 31% fewer
  cycles: EDIT's busy cycles fall 0.9%, the IDE's 2.0%.
- **-O: a branch on a 0 or 1 just loaded goes straight where it leads** (oocc#99, the step `KnownBranch`): a
  condition's `&&` or `||` was made into 0 or 1 and then branched on (`lda #$0000 / beq`, `lda #$0001 / bne`, maybe
  after a jump and a `cmp #$0000`). The step follows the constant's path to where the branches send it and jumps
  there; the jump steps and `UnusedWrites` then take out the loads and branches no path needs. On the benchmark set
  it saves 1.0% to 1.2% of the cycles and 2% to 4% of the bytes; EDIT's P6 busy cycles fall 1.9%.
- **-O in LARGE: a pointer's bank loaded into X and not used goes** (oocc#99, the step `DeadBank`): `lda r4+2 / tax`
  before `lda [r4]`, where the pointer is kept in r4-r7. `UnusedWrites` left it where X's path ran through a loop or
  a call. The step follows every path, loops too, and counts a call to a C function as reading X only if its
  prototype passes something in X (spec/abi-65816.md section 3), and as writing it. EDIT's P6 busy cycles fall
  0.7%; on the benchmark set it saves 0.02% to 0.04%.
- **-O: a conversion done twice in a row is done once** (oocc#99, the step `DupExt`): `and #$00FF` twice, or a
  signed char's extension (`and #$00FF / eor #$0080 / sec / sbc #$0080`) twice, as when a char just loaded is
  compared. Each is idempotent, so the second leaves A and the flags as the first did; it goes unless a label on it
  lets another path in. On the benchmark set it saves 0.1% to 0.5% of the cycles and 0.3% to 0.6% of the bytes;
  EDIT's P6 busy cycles fall 0.5%.

- **Two kernels from DOOM in the benchmark set** (oocc#108): `column`, a textured column drawn through a colour map,
  and `mulmid`, a 16.16 multiply built from the products of 16-bit halves, written for oocc from One Off Doom's
  description of its hot loops (`util/bench/kernels/`). `bench.py` builds each with the host's C compiler too and
  says so if what it prints differs from what it printed in run816. Before 1.9's code generation changes, in
  LARGE: the column loop 205 cycles a pixel (One Off Doom's hand-written floor: 58), the multiply 3,085 cycles a call.

- **-O: `p[i]` through a far pointer reads by Y from p itself** (oocc#109, the step `FarIndex`): with `i` known to
  be from 0 to $7FFF (an AND with a constant below $8000, as a char read is extended or `(x >> 16) & 127` is masked),
  the element is read as `ldy i / lda [p],y`, p where it is (a pseudo-register, or its stack slot copied to r0),
  not as `p + i` built on the stack and stored to r0. About 25 cycles less a read. An index that may be negative
  is added in p's bank as before. The `column` kernel's loop: 205 cycles a pixel to 177 (LARGE).

- **-O: a 32-bit add in place a word at a time** (oocc#110, the step `LongAdd`): `frac += step` with both longs on
  the stack or in the direct page went through X and Y (`lda hi / tax / lda lo / clc / adc / tay / txa / adc / tax
  / tya / sta / txa / sta`); it is now `lda / clc / adc / sta` for each word, 26 cycles where it was 45, wherever A,
  X and Y aren't read after. A function's return now counts as reading only the registers its result is in (none
  for `void`), so more of them are found dead there. The `column` kernel's loop: 177 cycles a pixel to 162.

- **-O: `while (count--)` as a decrement and a compare** (oocc#111, the step `PostStep`): a post-decrement or
  post-increment whose old value is tested saved the flags around a subtract (`lda / php / sec / sbc #1 / sta /
  plp`) or kept the value in Y (`tay ... tya`). It is now `lda / dec a / sta / cmp #$FFFF` (or `inc a` to give back
  the old value), which sets N and Z from the old value: 12 cycles on the direct page, not 20 or 17. The `column`
  kernel's loop: 162 cycles a pixel to 157.

- **-O: three kinds of dead code taken out** (oocc#112): a compare with a constant whose flags nothing reads (`cmp
  #$8000`, a long's sign worked out before a mask drops it) and an AND, ORA or EOR with one whose result nothing reads
  (`and #$00FF` after a char's store when A is loaded next) go in `UnusedWrites`; a transfer straight back (`tay /
  tya`) goes in the new step `BackTransfer`. The scans that find a register dead now pass over a change of A's
  width when A isn't among what they follow, so the flags and X and Y are followed across a char's store. The
  `column` kernel's loop: 157 cycles a pixel to 145; the rest of the set 0.0% to 0.9% faster and 0.2% to 1.1%
  smaller.

- **A 32-bit multiply of two 16-bit values takes a 16 x 16 -> 32 multiply** (oocc#113): `n816_mul32` checks both
  operands' high words and, when both are 0 and neither is below 256, multiplies the low words in 16 passes on A and
  one word of the direct page, about 330 cycles; an operand below 256 is made the multiplier of the 32-bit loop (8
  passes at most), and others take that loop as before, 6 to 15 cycles later. The choice is made in the
  runtime, at the call, not by the compiler: it covers a product whose operands are variables known to the program
  but not to the compiler, as each of a 16.16 multiply's four products of halves is. Results are as before. The
  `mulmid` kernel's multiply: 3,085 cycles a call to 1,891; `mandel` 3.6% faster; `yacc`, `rand` and `hanoi` up
  to 0.6% slower (the tests, on their small multiplies).

- **-O: more of a loop's values kept in r4-r7** (oocc#114): `PromoteSlots` moves a function's stack words used in a
  loop into the callee-saved r4-r7. It now counts a pointer pushed and pulled into r0 for a store through it (a far
  pointer's store) as a copy it saves, so a loop's destination is kept in a register beside the pointers it reads
  from. It weighs each word of a long-looking pair alone as well as the pair, so a value is no longer left out for
  the temporary pushed beside it. It puts a lone word in half a register, two to a register, so MEDIUM's pointers
  and counts fill r4-r7's 16 bytes, not four values' worth. A new step, `PushRead`, then reads a word of r4-r7 where
  it is when the code pushes it and reads it back from the stack (`lda r6 / pha / ... / sta (1,s),y / ply` is `sta
  (r6),y`). Results are as before. The `column` kernel: 11.8% fewer cycles in LARGE (its loop 145 cycles a pixel to
  about 106) and 13.7% fewer in MEDIUM; `mulmid` unchanged. Functions whose loops run only a few times pay the
  extra saves and restores: the rest of the set is 0.6% faster to 0.7% slower, `CC65.816` 3.8% larger.

- **ca65, cc65 and ar65 follow `SOURCE_DATE_EPOCH`** (oocc#106): the times the tools record (ca65's file table of
  sources, includes and `.incbin` files, its assembly time and `.time`; cc65's `-g` file entries and
  `__DATE__`/`__TIME__`, in UTC; ar65's module times) are a file's modified time, or the smaller of that and
  `SOURCE_DATE_EPOCH` when it is set, and the time now is `SOURCE_DATE_EPOCH`'s, so the same sources build to the
  same bytes. Unset, nothing changes. The scripts that build OODOS volumes for the tests and the benchmark set set
  it to the harness's clock, 2026-12-04 12:00:00 UTC. test/asm/sourcedate.sh.
- **`oodosrun -k SCRIPT` types keys on the USB card's keyboard** (oocc#88): for profiling a program that takes the
  keyboard for itself, as EDIT and Basic's IDE do on D-Flat. A script waits, presses a key (with its modifiers),
  types text and prints the screen's text; each line is given at its time on the machine's clock, so the same script
  gives the same run, cycle for cycle. [doc/guide/profile.md](doc/guide/profile.md#under-oodos).

## 1.7.0 (2026-12-18, tag `oocc-1.7.0`)

Since 1.6.0: faster code, found with 1.6's profiler and benchmark set. The runtime's 32-bit divide, an unsigned `%`
by a power of two, and OODOS's malloc and free cost fewer cycles: on the set, CA65.816 is 16.8% faster, LD65.816
12.8%, CC65.816 10.3%, the shell's DIR 10.0% and the MEDIUM and LARGE programs up to 28%. The set now has
OOFS.BIN, DIR and COPY, OODOS cycle figures are exact, and the tests run on OODOS 2.11. What 1.6.0 compiled is
generated as before, but an unsigned `%` by a power of two; the divide and the heap give the same results as before.

- **OODOS's malloc cuts new blocks from the top** (oocc#80, design B): `libsrc/oodos/heap.c` keeps one free block at
  an arena's end, the top, out of the size-class lists. malloc takes a new block from the top by moving its start.
  Before, it took the arena's free tail from a list, split it and put the rest back in another list. The top is used
  when no list from the block's own class up has one, as if it were larger than any. A new arena's free block becomes
  the top, and so does a list's block at an arena's end that malloc takes. A free next to the top moves it back, and
  realloc grows the block before it in place. `_heapmemavail` and `_heapmaxavail` count it. What C programs see is
  unchanged. A new test, HEAPTOP (`test/oodos/lean/heaptop.c`, in `test/oodos/run.sh`, whose volume grows to 2 MB to
  hold it), checks the top's cases. The set: CA65.816 7.4% faster, LD65.816 6.7%, CC65.816 3.7%; the heap's peak
  pages are as they were, LD65.816's 7 more out of 7,590.

- **OODOS's malloc and free take cheaper steps** (oocc#80, design A): `libsrc/oodos/heap.c` updates its bitmap of
  size classes from a table of bit masks instead of shifting by a variable (a loop on the 65816), finds the lowest
  class set by a nibble table instead of a bit-by-bit loop, sets a list's bit only when the list was empty, works out
  a block's class in `Unlink` only when it heads its list, and has `At`, `SizeOf`, the common case of `Class` and
  malloc's size check in line, not as calls. The algorithm is the same: every block is at the address it was. The
  set: CA65.816 6.1% faster, LD65.816 6.6%, CC65.816 3.1%.

- **The OODOS card moves to 2.11** (oocc#81): `test/oodos/card.pin` names OODOS 2.11's card (kit oo2/0.12, as
  before) and `test/oodos/card-src.pin` the `oodos-2.11` tag, so the OODOS suites run on the current kernel and the
  benchmark set builds OOFS.BIN, DIR and COPY from current sources. `util/bench/bench.py` no longer rewrites
  `--data-model` as `--model` for oodos's `fs/Makefile`: 2.11's says `--model`. The ledger is re-baselined on the
  new card: a new kernel's figures, not the compiler's.

- **OODOS cycle figures are exact** (oocc#59): `oodosrun` (test/oodos/harness.cpp) starts each boot's clock at
  2026-12-04 12:00:00 instead of the host's time, and it runs on the machine's cycles from there, so identical runs
  count identical cycles, as run816's do. Before, a run's count moved with where the host's second fell (PAGES.816:
  1,120,422 or 1,120,732). It is the default, not an option: every caller is a test or a measurement and none needs
  the date. `util/bench/bench.py`'s OODOS figures and `util/selfhost/cc65-oo2.sh`'s are exact with it.

- **An unsigned `%` by a power of two is a mask** (oocc#54): under `-O`, `x % 2^k` with `x` unsigned (16 or 32
  bits, k from 1 to the width less 1) compiles to `x & (2^k - 1)`, not a call to the runtime's remainder. A signed
  `%`, another constant and a divisor in a variable are as before. The step is `ModMask` (`OOCC_OPT_OFF=ModMask`
  turns it off). The set: CC65.816 1.7% faster, CA65.816 1.6%, DIR 4.7%, COPY 0.7%, OOFS.BIN 0.9%, mandel 1.9%.

- **32-bit divide and modulo by a divisor of 16 bits, up to 3.7 times faster** (oocc#54): the runtime's divide
  (libsrc/rt816.s), the costliest code in the benchmark set's profile (printf's digits, hash tables), divides a
  divisor of 1 to $FFFF a word at a time in 16-bit steps, and skips the high word's when it is below the divisor.
  The results are the same, bit for bit. The set: MEDIUM and LARGE programs 2.6 to 28% faster, CC65.816 2.3%,
  CA65.816 2.8%, DIR 3.7%; 62 bytes more in each program's runtime.

- **OOFS.BIN, DIR and COPY join the benchmark set** (oocc#34, for oocc#54): `util/bench/bench.py` builds OOFS.BIN
  and the shell's DIR and COPY with this tree's tools, by oodos's Makefiles, from oodos's sources at the card's
  commit, and runs every OODOS program in the set on a copy of the card with that OOFS.BIN. DIR lists `include/`
  (every folder, sorted), COPY copies it whole; `OOFS.BIN@oodos` is the cycles in OOFS.BIN's code over all the OODOS
  runs. So the optimizer's work is judged on what users of OODOS wait on, not only on the compiler's own tools.

- **`test/oodos/sameobj.py` leaves out the source files' recorded times** (oocc#66): ca65 records each source
  file's last-changed time in an object's file table, so an object assembled on the OO-2 differed from the host's
  there even when its code was the same (`util/selfhost/cc65-oo2.sh`'s yacc.o). Those times are now left out, as
  the assembly's own time was.
- **The tests guard real failures only** (oocc#72, the test audit): the must-fail demonstrations run as standing
  steps (a program held to the wrong exit, a checker fed an altered line, a stub built to fail) are gone: run every
  gate, they guarded nothing. So are the hand-kept figures: `test/oodos/run.sh` counts LIST.TXT's lines,
  `test/oocc/large/run.sh` no longer counts its programs, and `ci/check-banner.sh` reads the version from
  `src/common/version.c`. The checks that depend on neither the model nor `-O` run once, not in all four runs, and
  a stale list's programs must still fail, not with a measured exit and message. volread.c's volatile loads under
  `-O` are still exactly five: a read added is as wrong as one dropped.
- **The docs match the code** (oocs#21, the documentation audit): doc/oodos.md's oodos pin and name check, the
  freestanding libraries' `<far.h>` functions, MEDIUM where "the small data model" was, oodos's retired `mk816.py`
  and the three OODOS skip lists; doc/style.md's checks; doc/release/PROCEDURE.md's banner check, gate lock and
  merge (a pull request the owner merges); spec/run816-hostio.md's data banks in LARGE; and spec/abi-65816.md's
  SMALL, measured and kept planned.

## 1.6.0 (2026-12-17, tag `oocc-1.6.0`)

Since 1.5.0: cc65 runs on the OO-2 and compiles cc65's whole test corpus as the host's cc65 does, `--data-model` is
gone, and a profiler, a heap measure and a benchmark set report what oocc's code costs. What 1.5.0 compiled is
generated as before: each change to cc65's source for the OO-2 leaves the host's output unchanged (ci/identity.sh).

- **`--data-model` is removed** (deprecated in 1.5, oocc#38): cc65 and cl65 refuse it, the error naming the
  `--model` to use (`--data-model small` was `--model medium`, `--data-model large` was `--model large`). It is gone
  from both programs' `--help`.

- **cc65 on the OO-2** (oocc#2, doc/oodos.md): `make oodos-tools` builds `oodos/CC65.816` beside CA65.816 and
  LD65.816: the compiler as an OODOS program, from the same sources as the host's, LARGE, its code split across nine
  banks, linked with OODOS's largest stack (16 KB). Over cc65's whole test corpus it writes what the host's cc65
  writes, byte for byte, with the same messages and exit, but for one file past a limit below.
  - **Its limits**, where the host has none: a source file has at most 65,535 lines (line numbers are 16 bits
    there; a `#line` past that is reported wrong). A string has at most 32,768 bytes, and so has a line once its
    macros are expanded: a longer one stops with "Out of memory - a string of more than 32768 bytes" (bigfunc.c's
    one line of 139,267 bytes stops so, where the host refuses its function for its size). A list (a function's
    code among them) has at most 61,440 items, so a function of more lines than that before `-O` is out of memory.
    A deep enough nesting can still reach the stack's bottom.
  - **The checks:** `test/oodos/cc.sh` runs each compile on the OO-2 and the same command with the host's cc65, and
    compares their messages, exit and output; it expects bigfunc.c's limit and checks that message. The gate runs a
    subset (test/oodos's C files and two of the corpus's, `OOCC_OODOS_CC=subset`); `OOCC_OODOS_CC=all`, the
    default, is the whole corpus, about half an hour on 16 CPUs. cc.sh copies the headers in its files' folders
    (yacc.c's common.h) and allows a run 40,000 million cycles. `util/selfhost/cc65-oo2.sh` compiles, assembles and
    links test/corpus/ref/yacc.c on the OO-2 and reports each step's cycles, heap and stack: run by hand, outside
    the gate. Its assembly step now gives ca65 `-I asminc`, without which neither side's ca65 got past yacc.s's
    `.macpack longbranch`.
  - **What it took:** cc65's source kept values in `unsigned` and `int` that need more than 16 bits, which they are
    on the 65816. Each is fixed in the source, and the host's output is unchanged:
    - **cc65's flags are 32 bits**, in a type of their own each (`SymFlags`, `CGFlags`, `ExprFlags`,
      `StatementFlags`): the symbol, code generator, expression and statement flags pass 0xFFFF, and CC65.816 lost
      their high bits ("Invalid flags in AddLocalSym").
    - **A floating-point constant is read without the host's `double`**: its digits go into an exact mantissa,
      scaled once, so the compiler needs no floating point of its own (oocc has none) and a constant's value doesn't
      depend on the machine it runs on. `src/common/fp.c` keeps only what oocc uses.
    - **A signed constant's range** is checked against `-0x8000L`: a 16-bit `-0x8000` is 32,768, and every negative
      constant was "Signed integer constant overflow".
    - **Collections past 4,096 items go in chunks** (oocc#45): no block on the OO-2 is more than a bank, so a
      function of more than 8,192 lines of code before `-O` (const-side-effect.c's) asked for a 65,536-byte array,
      got none, and CC65.816 overwrote bank 0 and ran off its stack. A collection now keeps more than 4,096 items in
      chunks of 4,096 under a table, up to 61,440; a smaller one is one array as before.
    - **Register promotion** (oocc#46): the optimiser marked a stack depth it didn't know with -100000 in an `int`,
      which a 16-bit `int` keeps as 31,072, so CC65.816 moved no local into r4-r7. The mark is now `INT_MIN`.
    - **`inline` and bit-fields** (oocc#47): three values were `unsigned` where they need 32 bits. `inline` was read
      and dropped, so an inline function was refused; a struct initializer's bit-fields stopped the compile at the
      first `long` one over 16 bits ("Check failed: SI.ValBits"); and storing to a bit-field over 16 bits cleared
      the other bits of its high word.
    - **A string too long** (oocc#48): a string buffer grew by doubling an `unsigned`, which wraps to 0 past 32,768
      bytes, so a line longer than that never finished compiling; it now stops with the message above.

- **A profiler's reports** (oocc#50, doc/guide/profile.md): `util/profile/ooprof.py` reads a cycle profile from
  ooe-6502's profiler with ld65's debug file, labels and map, and gives the functions and C lines by cycles, with
  the generated assembly (`report`), bytes by function and line (`size`), two runs compared, refusing different
  output (`diff`), and the costliest instruction sequences (`hot-sequences`); `--json` for an agent, versioned.
- **`run816 --profile FILE`** (oocc#51, doc/guide/profile.md): any program run816 runs is profiled with one option,
  by ooe-6502's cycle profiler (the `ooe-6502.pin` moves to 531d0dc for it); the output, exit status and `-c` count
  are as without it, and the same run writes the same profile. The cycles a program spins waiting on run816's host
  I/O are given apart, and `ooprof.py diff` leaves them out. It replaces the study's sampler
  (`util/selfhost/prof.py` and `run816-profile.patch`, removed), and the gate now runs ooprof's tests.
- **Profiles under OODOS** (oocc#52, doc/guide/profile.md): `oodosrun -p FILE -l BOOT.lbl` profiles a `.816` program
  as it really runs on the emulated OO-2, from its start to its exit line. Each cycle goes to one of five: the
  program, OODOS on its behalf, interrupts, other processes or idle. The five add up to the run's cycles. The
  program's calls are followed across OODOS's stack switches. The harness finds each segment where OODOS loaded it,
  from the page allocator's table, and `ooprof.py` names the program's functions there: the same program loaded
  elsewhere gives the same report by function. `diff` leaves out what isn't the program's own, and `--os-labels`
  names OODOS's code. `ci/fetch-card.sh --labels` gives the card's `BOOT.lbl`: it rebuilds the card's kernel and
  checks it against the card's BOOT.BIN.
- **The heap measured from outside** (oocc#61, doc/guide/profile.md): `oodosrun -m` reports the most pages (and
  bytes) each program held from `MEM_ALLOC` at once, read from OODOS's page allocator's table through the card's
  labels, as `MEM_INFO` counts it, with nothing linked into the program: a run takes the same cycles measured or
  not. `util/selfhost/cc65-oo2.sh` uses it and runs `make oodos-tools`' programs as they are;
  `util/selfhost/heapmeter.c`, which called `MEM_INFO` from inside the `MEM_ALLOC` path and changed the run it
  measured, is removed. `test/oodos/profile.sh` checks the count against a small program's own by `MEM_INFO`.
- **A benchmark set, its ledger and the optimizer steps' scores** (oocc#53, doc/guide/profile.md):
  `util/bench/bench.py ledger` runs CPU-heavy programs from test/corpus in MEDIUM and LARGE, and CC65.816, CA65.816
  and LD65.816 under OODOS, and rewrites `util/bench/ledger.json` with each one's cycles, bytes and an output hash,
  for review as a diff. `util/bench/bench.py scores` builds the set with each optimizer step turned off in turn and
  prints what each step gains. Both are run by hand, and report; neither is in the gate.

- **test/oodos runs on a current OODOS card** (oocc#5, #6): the harness's check for a program's start, its stack
  pattern and its unmount were OODOS 2.2's, so the tests stayed pinned to the 2.2 card. The start check now reads
  the command line where 2.3 and later put it and checks the rest of the start state, the pattern stays above the
  stack's guard, and the volume is unmounted with `-D`. `test/oodos/card.pin` moves to OODOS 2.9 (kit oo2/0.12) and
  names both the gzip's and the image's sha256, each checked by `ci/fetch-card.sh`, with the kit (`--kit`); the
  `ooe-6502.pin` moved to 470dd16 for that kit (and on to 531d0dc for the profiler, above). `test/oodos/run.sh`
  now fails a run whose start isn't found, where before it ran unwatched.
- **spec/abi-65816.md 9.11 records the owner's decision on SMALL** (2026-12-13): it stays planned and is built
  later (oocc#33).

## 1.5.0 (2026-12-15, tag `oocc-1.5.0`)

Since 1.0.0: the memory models by name (MEDIUM and LARGE), `__far`, structs passed and returned by value of any
size, C99's declarations after statements, frames over 255 bytes, libraries in every model, a faster OODOS library,
and ca65 and ld65 as OODOS programs. What 1.0.0 compiled is generated as before but for MEDIUM's marker's name
(below) and 1.0.0's known limits fixed (below): with `-O`, pushes, pulls and stores to scratch taken out, and a
function's struct-rvalue temporaries sharing their stack bytes. ECHO.816 and CTEST.816 build byte-identical; OOFS.BIN
changes only by those removals (10 bytes smaller at oodos's main of 2026-12-13). oodos's OOFS.BIN build, which fails
on any compiler message, moves from `--data-model large` to `--model large` when it moves its pin.

- **The memory models, by name** (spec/abi-65816.md 9.1): `cc65 --model medium|large` (cl65 passes it on); 1.0's
  small data model is MEDIUM and its large data model LARGE, their code unchanged. With no target the model is
  MEDIUM, with `-t oodos` LARGE, as before. `--model small` is refused: SMALL is planned, not built (spec section
  9.11 has its proposal, and its measurement against LARGE on OODOS 2.8's command programs).
- **`--data-model` is deprecated**: it still works through 1.5, and goes in the release after. `--data-model small`
  is `--model medium` (not SMALL), `--data-model large` is `--model large`, and each use warns, naming `--model`.
- **Renamed:** MEDIUM's libraries are `lib/oocc-medium.lib` (it was `lib/oocc.lib`) and the OO-2's
  `lib/oo2-medium.lib` (it was `lib/oo2.lib`), so that every library built in more than one model is named by its
  model. LARGE's keep their names (`oocc-large.lib`, `oocc-free-large.lib`, `oo2-large.lib`), and OODOS's
  (`oodos.lib`, LARGE only) its own. The configs keep theirs (`run816.cfg`, `oo2.cfg`).
- **A freestanding library for MEDIUM**, `lib/oocc-free-medium.lib`, beside LARGE's `oocc-free-large.lib`: the same
  `string.h` functions and runtime helpers for an image with no crt0, compiled for MEDIUM, with MEDIUM's marker
  (spec/abi-65816.md 9.7). Its tests run in both models.
- **MEDIUM's marker** is `__oocc_model_medium`: MEDIUM's objects import it (1.0's imported `__oocc_model_small`).
  MEDIUM's crt0 exports `__oocc_model_small` too, so 1.0's small-model objects still link into MEDIUM programs; they
  still don't link into LARGE ones. LARGE's marker is `__oocc_model_large`, as before.
- **A new macro**, `__OOCC_MEDIUM__` (1), defined in MEDIUM, beside LARGE's `__OOCC_LARGE__`.
- **The `__far` qualifier** (spec/abi-65816.md 9.10): in MEDIUM, `char __far *p` is a pointer to data in any bank,
  LARGE's 24-bit pointer in 4 bytes; in LARGE `__far` changes nothing. A near pointer becomes far silently (bank 0;
  null stays null); a far one becomes near only by a cast, which warns that the bank is lost. `__far` on an object
  or a pointer object is an error, and on a function means nothing. `__far__` is a second spelling of it.
- **`far` is no longer a keyword** (it was one in cc65's mode, meaning cc65's `__far__`): a new header, `<far.h>`,
  defines it as `__far`, and declares `_fmemchr` to `_fstrstr`, string.h's functions for far pointers, built for
  MEDIUM from LARGE's routines and in LARGE the plain functions under second names.

- **1.0.0's known limits, fixed** (its review's follow-ups F3, F4, J4 and M1, oocc#8):
  - With `-O`, a word pushed and pulled back into the same register, unchanged between, is taken out after the steps
    that keep values in `r4`-`r7`: the `pha; pla` left in a signed loop's compare (9 cycles a pass), and in the large
    model many `phx` ... `plx` around a pointer's use.
  - With `-O`, a store to `r0`-`r3` that a runtime helper called next doesn't read is taken out: each helper
    (multiply, divide, modulo, `__callr0`) is known to read only its operand's bytes, not all of `r0`-`r3`.
  - A struct-rvalue temporary (`f ().a[i]`, a struct of 1, 2 or 4 bytes with an array member) lives until the end of
    its full expression, as C says, not until the function returns: each statement's use the same stack bytes, so
    a function with many has a frame no larger than with one. A pointer to one kept past its full expression
    (undefined in C) no longer finds it intact.
  - The "set but never read" warning sees a plain store in parentheses, `(x = g);`, on a comma's left, `(x = g), y;`
    and `b = (x = g, 3);`, and last in a comma expression whose value is unused, as gcc's
    `-Wunused-but-set-variable` does. A build that treats warnings as errors may stop on such code; OOCLib, the test
    corpus and OODOS's OOFS, ECHO and CTEST have none.

- **Structs and unions passed by value of any size** (spec/abi-65816.md section 3): one of another size than 1, 2
  or 4 bytes is copied into the argument area, padded to an even size, and is never in A, even as the first
  argument. They were refused.
- **Structs and unions returned by value of any size** (spec/abi-65816.md sections 3 and 4): one of another size
  than 1, 2 or 4 bytes comes back by a hidden address: the caller makes the space and passes its address in A (A
  and X in the large data model), every argument on the stack, and the callee returns that address. They were
  refused in a definition, and a call to one only declared compiled wrongly (no address was passed). 1, 2 and
  4-byte results are as before.
- **C99's declarations after statements**, and in a `for`'s first clause (with `--standard c99` or `cc65`, the
  default; `c89` refuses them as before). A `goto` or a `switch`'s jump past one makes its space; a jump past its
  initialisation is warned of, as one into a block that initialises was. A declaration at the top of a `switch`'s
  block no longer leaves the stack unbalanced when a case is jumped to.
- **Initialisers of automatic aggregates that aren't constant**: a struct or union from an expression of its type
  (`InsDesc I = *p;`, `ExprDesc E = f ();`), and braced lists with computed elements (`struct cap k = { name, 0 };`,
  `int a[3] = { i, 2, f (i) };`), each computed element stored after the copy of the constant ones. An array of
  unknown size (`int a[] = { i };`), a struct with a flexible array member, and a bit-field still need constants.
- **Frames over 255 bytes** (spec/abi-65816.md sections 6 and 9.4): a local or argument more than 255 bytes from the
  stack pointer is reached through its address, in both models, with or without `-O`. It was refused ("a local more
  than 255 bytes from the stack pointer"). A function that compiled before compiles to the same code. An `asm`
  statement's `%o` past 255 is still the assembler's error.
- **`sizeof (*p)` in `p`'s own initialiser** (`struct S* p = g (sizeof (*p));`) compiles. It was refused in both
  data models ("can't compile a local more than 255 bytes from the stack pointer").
- **OODOS's `malloc` and `free` take about the same time however big the heap**: free blocks in size classes, joined
  to their neighbours without a walk, and the memory taken from OODOS in growing runs, so a large heap no longer
  fills OODOS's table of runs. `realloc` trims or grows in place where it can. The sizes programs see are as before.
  `posix_memalign` of a few bytes at an alignment of 16 or more could spoil the heap (a later hang or fault); it
  no longer does.
- **New POSIX functions for OODOS programs**: `getcwd`, `chdir`, `stat` (`<sys/stat.h>`), `access`, `isatty`,
  `utime` (`<utime.h>`), `getpid`, `realpath`, and `spawnv` and `spawnvp` (`<process.h>`, `P_WAIT` only, over
  `PROC_RUN`). `doc/oodos.md` says what each does on OODOS.
- **A stream on a file is fully buffered**, with a 2 KB buffer from the heap (`BUFSIZ`, 256 bytes, if that can't be
  had): a stream `fopen` or `freopen` opens was line-buffered, so a file written a line at a time cost an OODOS write
  a line, and now costs a few. `stdin`, `stdout` and `stderr` are as before. With it, `fflush` after a read no
  longer writes the read-ahead back, and leaves an update stream readable, as C allows; and `freopen` no longer
  frees its stream twice when an allocation fails.
- **Faster stdio reads**: `fgetc` and `getc` take a byte waiting in the buffer without further calls, and `fread`
  copies runs from the buffer rather than a byte at a time.
- **Three fixes in OOCLib's stdio** (every native library, in the `fgets`, `ungetc` and `_OOCLIB_prepread`
  objects): `fgets` read `size` characters, not `size - 1`, and wrote its null character one past the array; a read
  with the end-of-file indicator already set gave `EOF` and also set the error indicator and `errno` (`EBADF`), and now
  gives `EOF` alone, as C says; and `ungetc` left the end-of-file indicator set, so its byte couldn't be read until
  `clearerr`, and now clears it.

- **ca65 and ld65 as OODOS programs**: `make oodos-tools` (`src/oodos-tools.sh`) builds `oodos/CA65.816` and
  `oodos/LD65.816` from the same sources as the host's tools, with `-t oodos` (LARGE). On the emulated OO-2 they run
  every command of `test/asm` and give the host's results: the same exit codes and messages, the same images and
  listings, and objects that differ only in the time they were assembled (`test/oodos/asm.sh`; `doc/oodos.md`
  says how to use them). The study's `util/selfhost/port.patch` is gone: what it changed is in `src/` or was made
  unnecessary by the front end's and the back end's work above.
- **No UTF-8 or colour by default on OODOS**: CA65.816 and LD65.816 start with UTF-8 and colour off, as
  `--no-utf8 --color off` leave the host's tools, since the OO-2's console text is Latin-1 and it doesn't interpret
  ANSI escapes: a message's quotes are `'`, not UTF-8's curly quotes, and it has no escape sequences. `--color on`
  still turns colour on (for a terminal on COM1). The host's tools are unchanged. `test/oodos/asm.sh` runs the
  host's side with `--no-utf8 --color off` to match, and no longer takes colour sequences out of the OO-2's text.
- **ca65's hashes where `unsigned` has 16 bits** (the OODOS build; the host's are unchanged): its line-info and span
  keys are hashed in 32 bits, and the string hashes rotate, so that a string's first characters count. ca65's
  objects split literal data into fragments of 8 bytes wherever it runs (it was a pointer's size: 8 on a 64-bit
  host, as before), so an object made on the OO-2, or on a 32-bit host, is a 64-bit host's.
- **OODOS programs get code segments `CODE5` to `CODE14`** in `oodos.cfg` and `oodos-bank.cfg`, each an optional
  bank as `CODE2` to `CODE4` are, up to the 16 segments a `.816` may have; the compiler's code split already went past
  `CODE4`, and ld65 refused the link. A program that doesn't use them links to the same bytes as before.
- **The tools no longer loop for ever when started by a bare name no `PATH` folder holds** (cc65, ca65 and ld65
  look for themselves to find their `include/`, `asminc/`, `lib/` and `cfg/`): they go on without that folder.
- **test/oodos's harness ends a run whose CPU has stopped**, as a hang, so a halted program no longer holds a run
  for ever.
- **RUNNER.816** (test/oodos's runner) takes `cd PATH` lines, which change the folder the programs after them run in.

- **Removed options**, now "Unknown option", with no aliases: cc65's and cl65's `--check-stack` and
  `--memory-model`, and cc65's `-mm`. `--codesize` and `-Oi` stay; ca65's `-mm` stays, for hand-written assembly.
- **Removed pragmas**, now the ordinary "Unknown pragma" warning, their arguments not read: `align`,
  `allow-eager-inline`, `inline-stdfuncs`, `register-vars`, `regvaraddr`, `codesize`, `check-stack` and
  `wrapped-call` (and their underscore spellings). A function `wrapped-call` named is now called directly.
- **A new error:** `cc65 -t oodos` with `--model medium` (or `--data-model small`) stops at once ("-t oodos is the
  LARGE model"); the last model option given counts.
- **Renamed:** the debugging variable `OOCC_OPT816_OFF` is `OOCC_OPT_OFF`; the old name is not read.
- **CI (`ci/check.sh changed`) chooses a model's runs by what changed:** a path only one model's builds read (its
  configs; LARGE's block-move stub, `libsrc/string/farmove.inc`) runs that model's suites alone, and a path both read
  runs both (ci/test-map.txt's `NAME@MODEL`). Every step of a model's runs names its model (`OOCC_MODEL=`), so the
  step times say which model each was. test/oocc/split.sh's check that a MEDIUM program without the optional banks
  ends in bank 2 holds again: it had passed anything up to bank 3 since the library's rename. The changed mode
  fetches Gitea's main first and compares with it, so a stale local main doesn't choose more than a branch needs.
- **TRADEMARKS.md and THIRD-PARTY.md**: the OOCS names and logos are One Off Endeavors, LLC's trademarks, not under
  the code's licence; and what oocc takes from others, from where, under which licence and in which folder.
- Inside the compiler (not user-visible): the "816" names are gone (`n816_x` are the `g_x` the front end calls,
  `RunOpt816` is `RunOpt`); the runtime helpers' symbols (`n816_mul16` ...) stay.

## 1.0.0 (2026-12-08, tag `oocc-1.0.0`)

The first release: the native 65816 C toolchain for the OO-2 and OODOS 2.x, from cc65. The compiler, assembler,
linker and tools (cc65, ca65, ld65, ar65, cl65, od65), the small and large data models, the targets `none` and
`oodos`, OOCLib (from PDCLib) and run816. Source only; no prebuilt binaries.
