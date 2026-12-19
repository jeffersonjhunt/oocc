#!/usr/bin/env python3
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
"""ld65's SELECTORS feature (oocc#117, doc/design/objc-message-send.md section 2).

    python3 -I check.py BINDIR WORKDIR

a.s, b.s and lib.s (an ar65 library member a.s pulls in) import selectors, some shared. Linked by sel.cfg, each
selector must be one number in every module, 8 times its place among the demangled names in order (from 1); the
table (__OBJC_SELTAB__) must hold, at each selector's number, the 24-bit address of its name, and the names; the
count (__OBJC_SELCOUNT__) the number of selectors. All of it is worked out here from the sources' names, not read
back from ld65. A module with no selectors must link to the same bytes with the feature and without it. A module
that defines a selector, and a name in which `_' is followed by neither `_' nor `C', must be refused.
"""

import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
BIN, W = sys.argv[1], sys.argv[2]
os.makedirs(W, exist_ok=True)
BASE = 0x010000
fails = []


def tool(name, *args, ok=True):
    r = subprocess.run([os.path.join(BIN, name)] + list(args), capture_output=True, text=True)
    if ok and r.returncode != 0:
        sys.exit("FAIL: %s %s: %s" % (name, " ".join(args), r.stderr))
    return r


def asm(src, *defs):
    out = os.path.join(W, os.path.basename(src)[:-2] + "".join(d.lower() for d in defs) + ".o")
    tool("ca65", *sum((["-D", d] for d in defs), []), "-o", out, os.path.join(HERE, src))
    return out


def demangle(sym):
    out, i = "", 0
    while i < len(sym):
        if sym[i] == "_":
            out += {"_": "_", "C": ":"}[sym[i + 1]]
            i += 2
        else:
            out += sym[i]
            i += 1
    return out


def word(b, at):
    return b[at] | b[at + 1] << 8


def far(b, at):
    return b[at] | b[at + 1] << 8 | b[at + 2] << 16


a, b, lib = asm("a.s"), asm("b.s"), asm("lib.s")
ar = os.path.join(W, "sel.lib")
if os.path.exists(ar):
    os.remove(ar)
tool("ar65", "a", ar, lib)
out = os.path.join(W, "sel.bin")
tool("ld65", "-C", os.path.join(HERE, "sel.cfg"), "-o", out, a, b, ar)
img = open(out, "rb").read()

# What the sources import, in their link order (a.s, b.s, then the library member), and what each should be
order = [("a", ["initWithX_Cy_C", "count", "set__x_C"]), ("b", ["count", "alloc"]), ("lib", ["free", "zone"])]
names = sorted({demangle(s) for _, syms in order for s in syms})
number = {n: 8 * (i + 1) for i, n in enumerate(names)}

# a.s: 3 words, the table's address (4), the count, the library's entry (4); then b.s's 2 words; then lib.s's 2
at = {"a": 0, "b": 16, "lib": 20}
for mod, syms in order:
    for k, s in enumerate(syms):
        got = word(img, at[mod] + 2 * k)
        if got != number[demangle(s)]:
            fails.append("%s's %s is %d, not %d" % (mod, s, got, number[demangle(s)]))
table = far(img, 6)
if word(img, 10) != len(names):
    fails.append("the count is %d, not %d" % (word(img, 10), len(names)))
if far(img, 12) != BASE + at["lib"]:
    fails.append("the library's member isn't where it should be")
t = table - BASE
if img[t:t + 8] != bytes(8):
    fails.append("the table's entry 0 isn't zero")
for n in names:
    e = t + number[n]
    p = far(img, e) - BASE
    got = img[p:img.index(b"\0", p)].decode()
    if got != n or img[e + 3:e + 8] != bytes(5):
        fails.append("selector %d's entry names %r, not %r" % (number[n], got, n))

# No selectors: the same bytes with the feature and without it
none = asm("none.s")
with_f, without = os.path.join(W, "none-sel.bin"), os.path.join(W, "none-nosel.bin")
tool("ld65", "-C", os.path.join(HERE, "sel.cfg"), "-o", with_f, none)
tool("ld65", "-C", os.path.join(HERE, "nosel.cfg"), "-o", without, none)
if open(with_f, "rb").read() != open(without, "rb").read():
    fails.append("a program with no selectors links to other bytes with the feature")

# Refused: a module that defines a selector, and a name that doesn't demangle
for define, what in (("DEFINES", "which the linker defines"), ("BADNAME", "doesn't name a selector")):
    r = tool("ld65", "-C", os.path.join(HERE, "sel.cfg"), "-o", os.path.join(W, "bad.bin"), asm("bad.s", define),
             ok=False)
    if r.returncode == 0 or what not in r.stderr:
        fails.append("%s: not refused as it should be (exit %d: %s)" % (define, r.returncode, r.stderr.strip()))

for f in fails:
    print("FAIL: selectors: " + f)
print("selectors: %d selectors, %d failures" % (len(names), len(fails)))
sys.exit(1 if fails else 0)
