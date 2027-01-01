#!/usr/bin/env python3
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
"""bench: oocc's benchmark set, its ledger and the optimizer steps' scores (oocc issue 53, doc/guide/profile.md).

    util/bench/bench.py ledger [-j N] [--keep]               run the set; rewrite util/bench/ledger.json
    util/bench/bench.py scores [-j N] [--steps A,B] [--keep] the set with each optimizer step off in turn: a table

Run from a tree with `make bin lib` done. Both build what they measure in a work folder of their own ($TMPDIR's,
removed at the end unless --keep): the libraries from libsrc/ and, for the OODOS programs, CC65.816, CA65.816 and
LD65.816 by src/oodos-tools.sh, all with this tree's bin/. Nothing in the tree is written but the ledger.

The set: CPU-heavy programs from test/corpus, each built with -O in MEDIUM and in LARGE and run in run816, with its
input files beside it and stdin from /dev/null; three kernels from util/bench/kernels, run the same way, each checked
against the same source built and run on the host (oocc#108: DOOM's column loop and its fixed-point multiply; oocc#117:
the Objective-C message send); oocc's own tools as OODOS programs; and (oocc#34) what users of OODOS
wait on: two of the shell's commands, DIR and COPY, and OOFS.BIN, the file system under every program's files. The
OODOS programs are each run once on the emulated OO-2 under the pinned OODOS card (test/oodos/harness.cpp, oodosrun
-p) on a volume holding their input, the card's OOFS.BIN replaced by one this oocc built. OOFS.BIN, DIR and COPY are
built by this tree's tools from oodos's sources at the card's commit (test/oodos/card-src.pin: the sources the card's
kernel was built from, so that what is built runs on it), by oodos's own Makefiles. A program's figures:

  cycles  run816: the profile's total less its host waits; under OODOS: the program's own and OODOS's on its
          behalf (interrupts, other processes and idle left out). Both as ooprof.py diff counts them.
  bytes   the program's segments as its link map gives them (code, read-only data and data; BSS left out), the
          library's included: what changes when the code does, without the image's padding between banks.
  output  the first 12 hex digits of the SHA-256 of what it printed (run816) or of the file it wrote (OODOS; an
          object's od65 dump without its times; DIR's, what it printed; COPY's, what it printed and the files it
          wrote), without the tools' banners (their version and commit) or the tree's path, which change with the
          commit and the checkout, not with what the program does.

OOFS.BIN's entry is a share of the OODOS programs': its cycles are those spent in its code in all their runs (the
program's process's, as the rest), its bytes its segments' (BSS left out), its output a hash of theirs. The scores
give it its own column, not in OODOS's.

Both count the same cycles every time: oodosrun starts the OO-2's clock at a fixed time, not the host's (oocc#59), since
OODOS and the programs read it.

ledger: the set's figures, one entry a line, sorted by name, in util/bench/ledger.json; what moved since the last is
printed, and the diff is the review. It never fails on a figure: a program that doesn't build or run is said, and its
entry left as it was.

scores: the set built once with every step on, and once with each step oocc's optimizer and code generator name
(StepOn in src/cc65, OOCC_OPT_OFF) turned off, the libraries and the OODOS tools included. For each step, what it
gains: the cycles and bytes the set takes with it off, less those with it on (positive: the step saves them), by
MEDIUM, LARGE, OODOS and OOFS.BIN, over the programs the guide names; and over the held-out ones. A step whose program prints
something else when it's off is said: turning a step off must not change what a program does.

Run by hand: not in the gate. The held-out programs (HELD_OUT below) are kept out of the guide, for a check that a
change helps beyond the programs it was tuned on.
"""

import argparse
import concurrent.futures
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LEDGER = os.path.join(ROOT, "util", "bench", "ledger.json")
ABOUT = ("oocc's benchmark set: cycles and bytes for each program and model (doc/guide/profile.md, \"Benchmarks\"). "
         "Written by util/bench/bench.py ledger; review its diff. A record, never a check.")
sys.dont_write_bytecode = True  # nothing written in the tree but the ledger
sys.path.insert(0, os.path.join(ROOT, "util", "profile"))
import ooprof  # noqa: E402  (its profile reader, so that the cycles are diff's)

# No host time in what is made here (oocc#106): ca65, cc65, ar65 and (from oofs#8) oofs record SOURCE_DATE_EPOCH's
# time, 2026-12-04 12:00:00 UTC (the harness's clock), unless it is set already; every command run here inherits it
os.environ.setdefault("SOURCE_DATE_EPOCH", "1796385600")

# The corpus's programs: (name, source under test/corpus[, models]). Each runs in MEDIUM and LARGE, with -O, unless
# it names its models. Its folder's *.in files go beside it.
CORPUS = [
    ("8q", "ref/8q.c"),                    # eight queens: recursion, printf
    ("cf", "ref/cf.c"),                    # character frequencies of cf.in: stdio, floating point
    ("dijkstra", "ref/dijkstra.c"),        # shortest paths: arrays, loops
    ("hanoi", "ref/hanoi.c"),              # towers of Hanoi: deep recursion
    ("mandel", "ref/mandel.c"),            # the Mandelbrot set in fixed point: multiply and shift
    ("pr1220", "ref/pr1220.c"),            # constant && and || in many forms, printf
    ("sort", "ref/sort.c"),                # quicksort: recursion, pointers
    ("switch2", "ref/switch2.c"),          # switch over every value of a type
    ("wf1", "ref/wf1.c"),                  # word frequencies of wf1.in: structs, strings, malloc
    ("yacc", "ref/yacc.c"),                # a yacc-made parser on yacc.in: tables
    ("malloc", "val/lib_common_malloc.c", ("medium",)),  # the heap (in LARGE, malloc (61000) works: val.sh)
    ("rand", "val/rand.c"),                # rand()'s sequence against its C equivalent: 32-bit arithmetic
]
# The kernels (oocc#108): (name, source under util/bench/kernels), run as the corpus's are, in MEDIUM and LARGE. Each
# is built by the host's C compiler too (HOSTCC, with BENCH_HOST defined) and run there: what it prints in run816
# must be what it prints on the host, or its entry is said to have failed. Written for oocc from One Off Doom's work
# packet's description of DOOM's hot loops, not from DOOM's sources; msgsend.c measures the Objective-C message send
# (oocc#117), its loops' figures read from its profile by hand (doc/design/objc-message-send.md section 5).
KERNELS = [
    ("column", "column.c"),                # a textured column through a colour map: far p[i], a 32-bit step, count--
    ("mulmid", "mulmid.c"),                # a 16.16 multiply from the 16 x 16 products of 32-bit halves
    ("msgsend", "msgsend.c"),              # oocc#117: Objective-C sends, cached and missed, beside C calls
]
# The OODOS programs: (name, its command line, what it writes: a file, a folder (ending in /) or None for what it
# prints). oocc's tools' input is test/corpus/ref's yacc.c, compiled without -O (cc65 -O on the OO-2 waits for
# oocc#45), its yacc.s (the host's cc65 -t oodos -O) assembled, and that yacc.o linked, as util/selfhost/cc65-oo2.sh
# runs them. The commands (oocc#34) work on the same volume's include/, 43 headers in 4 folders: DIR lists it all,
# sorted by name, and COPY copies it whole, which is mostly OOFS.BIN's work (unit 6, oocc#19).
OODOS = [
    ("CC65.816", "CC65.816 -t oodos -I include -o yacc0.s yacc.c", "yacc0.s"),
    ("CA65.816", "CA65.816 -t oodos -I asminc -o yacc.o yacc.s", "yacc.o"),
    ("LD65.816", "LD65.816 -C lib/oodos.cfg -o YACC.816 yacc.o lib/oodos.lib", "YACC.816"),
    ("DIR.816", "DIR.816 include -S -O:N", None),
    ("COPY.816", "COPY.816 include incopy", "incopy/"),
]
# The shell's commands in the set, built from oodos's oodos2/cmds as its Makefile builds them (CMD_SRC_NAME)
COMMANDS = ("DIR", "COPY")
OOFS_BIN = "OOFS.BIN@oodos"
# Kept out of the guide (doc/guide/profile.md), for the check against tuning to the set
HELD_OUT = {"hanoi", "wf1", "rand"}
MODELS = ("medium", "large")
RUN816_LIMIT = 2000000000


def say(*a):
    print(*a, flush=True)


def run(cmd, cwd=None, env=None, stdin=subprocess.DEVNULL, timeout=None):
    return subprocess.run(cmd, cwd=cwd, env=env, stdin=stdin, capture_output=True, timeout=timeout)


def env_off(off):
    """The environment with OOCC_OPT_OFF as given (none, for every step on)."""
    e = dict(os.environ)
    e.pop("OOCC_OPT_OFF", None)
    if off:
        e["OOCC_OPT_OFF"] = off
    return e


STAMP = re.compile(rb"\(\w{3} \w{3} +\d+ \d\d:\d\d:\d\d \d{4}\)$")


# What the tools write of their own version: their banner, "cc65 (oocc) 1.17.0 - Git abc1234", in an object's
# options and at the top of cc65's output. It changes with every commit, so it is no part of what a program does.
BANNER = re.compile(rb"\b(?:cc65|ca65|ld65) \(oocc\) [0-9.]+(?: - [^\"\n]*)?")


def short_hash(path):
    """The file's SHA-256's first 12 hex digits, the tools' banners left out (BANNER). A ca65 object's is its od65
    --dump-all's, without its name and the lines that give a time (when it was assembled, and its sources' times,
    which on the OO-2 are when they were copied to the volume)."""
    if path.endswith(".o"):
        dump = check(run([os.path.join(ROOT, "bin", "od65"), "--dump-all", path]), "od65").stdout
        b = b"\n".join(l for l in dump.splitlines()[1:] if not STAMP.search(l.rstrip()))
    else:
        with open(path, "rb") as f:
            b = f.read()
    return hashlib.sha256(BANNER.sub(b"", b)).hexdigest()[:12]


class Failed(Exception):
    pass


def check(p, what):
    if p.returncode != 0:
        tail = (p.stdout + p.stderr).decode(errors="replace").strip().splitlines()[-3:]
        raise Failed("%s: exit %d: %s" % (what, p.returncode, " | ".join(tail)))
    return p


# --- what every variant shares: run816, and OODOS's card, kit, labels, harness, volume tools and runner ------------

class Shared:
    def __init__(self, work, oodos):
        self.work = work
        self.bin = os.path.join(ROOT, "bin")
        for f in ("bin/cc65", "bin/ca65", "bin/ld65", "bin/cl65", "lib/oocc-medium.lib", "lib/oodos.lib"):
            if not os.path.exists(os.path.join(ROOT, f)):
                sys.exit("bench: no %s: build it with make bin lib" % f)
        p = run(["sh", os.path.join(ROOT, "ci", "run816.sh"), os.path.join(work, "run816")])
        check(p, "ci/run816.sh")
        self.run816 = p.stdout.decode().strip().splitlines()[-1]
        self.oodos = oodos
        if oodos:
            self._oodos()

    def _sh(self, *args):
        return check(run(["sh"] + list(args)), " ".join(args)).stdout.decode().strip().splitlines()[-1]

    def _oodos(self):
        w = self.work
        ci = os.path.join(ROOT, "ci")
        oofs = self._sh(os.path.join(ci, "fetch-pin.sh"), "oofs")
        self.card = self._sh(os.path.join(ci, "fetch-card.sh"))
        kit = self._sh(os.path.join(ci, "fetch-card.sh"), "--kit")
        self.labels = self._sh(os.path.join(ci, "fetch-card.sh"), "--labels")
        self._oodos_src()
        pin = open(os.path.join(ROOT, "util", "run816", "ooe-6502.pin")).readline().strip()
        ooe = os.path.join(os.environ.get("OOCC_CACHE", os.path.expanduser("~/.cache/oocc")), "ooe-6502-" + pin)
        self.kit = os.path.join(ooe, kit)
        h = os.path.join(ROOT, "test", "oodos")
        check(run(["cmake", "-S", h, "-B", os.path.join(w, "harness"), "-DCMAKE_BUILD_TYPE=Release",
                   "-Dooe-6502_DIR=" + os.path.join(ooe, "build")]), "the harness's cmake")
        check(run(["cmake", "--build", os.path.join(w, "harness")]), "the harness's build")
        self.harness = os.path.join(w, "harness", "oodosrun")
        cc = os.environ.get("HOSTCC", "gcc")
        inc = ["-I", oofs + "/include", "-I", oofs + "/lib", "-I", oofs + "/host"]
        libs = [os.path.join(oofs, d, f) for d in ("lib", "host") for f in sorted(os.listdir(os.path.join(oofs, d)))
                if f.endswith(".c")]
        self.mkfs = os.path.join(w, "mkfs.oofs")
        check(run([cc, "-std=c99", "-O1"] + inc + ["-o", self.mkfs, oofs + "/cmd/mkfs.c"] + libs), "mkfs.oofs")
        self.oofs = os.path.join(w, "oofs")
        check(run([cc, "-std=c99", "-O1"] + inc + ["-I", oofs + "/cmd", "-I", oofs + "/fuse", "-o", self.oofs]
                  + [oofs + "/cmd/" + c for c in ("oofs.c", "vol.c", "osg.c", "bundle.c")]
                  + [oofs + "/fuse/fmap.c"] + libs), "oofs")
        self.runner = os.path.join(w, "RUNNER.816")
        check(run([os.path.join(self.bin, "cl65"), "-t", "oodos", "-O", "-o", self.runner,
                   os.path.join(h, "runner.c")]), "RUNNER.816")
        # The input, the same for every variant: yacc.c, its header and include/; yacc.s and yacc.o from the host's
        # tools (given a fixed time, which ca65 writes into the object); the tree's lib/oodos.lib and its config
        inp = self.input = os.path.join(w, "input")
        os.makedirs(os.path.join(inp, "lib"))
        os.makedirs(os.path.join(inp, "asminc"))
        shutil.copy(os.path.join(ROOT, "asminc", "longbranch.mac"), os.path.join(inp, "asminc"))
        ref = os.path.join(ROOT, "test", "corpus", "ref")
        for f in ("yacc.c", "common.h"):
            shutil.copy(os.path.join(ref, f), inp)
        shutil.copytree(os.path.join(ROOT, "include"), os.path.join(inp, "include"))
        for f in ("oodos.lib", "oodos.cfg"):
            shutil.copy(os.path.join(ROOT, "lib", f), os.path.join(inp, "lib"))
        check(run([os.path.join(self.bin, "cc65"), "-t", "oodos", "-O", "-I", "include", "-o", "yacc.s", "yacc.c"],
                  cwd=inp), "the host's cc65 on yacc.c")
        os.utime(os.path.join(inp, "yacc.s"), (1765000000, 1765000000))
        # (its longbranch.mac from the input's asminc/, as CA65.816 finds it: from ca65's own, the object would name
        # it by the tree's full path, and LD65.816's work would depend on the tree's folder: oocc#166)
        check(run([os.path.join(self.bin, "ca65"), "-t", "oodos", "-I", "asminc", "-o", "yacc.o", "yacc.s"], cwd=inp),
              "the host's ca65 on yacc.s")
        self.files = sorted(os.path.relpath(os.path.join(d, f), inp)
                            for d, _, fs in os.walk(inp) for f in fs)
        self.dirs = sorted(os.path.relpath(os.path.join(d, s), inp) for d, ss, _ in os.walk(inp) for s in ss)


    def _oodos_src(self):
        """oodos at the card's commit (fetch-card.sh --labels has checked it out, under $OOCC_CACHE), liboofs at
        that commit's OOFS_PIN, and what its Makefile says the commands are built from."""
        cache = os.environ.get("OOCC_CACHE", os.path.expanduser("~/.cache/oocc"))
        commit = open(os.path.join(ROOT, "test", "oodos", "card-src.pin")).readline().split()[0]
        self.oodos_src = os.path.join(cache, "oodos-" + commit)
        if not os.path.exists(os.path.join(self.oodos_src, ".oocc-fetched")):
            raise Failed("no oodos %s in %s: ci/fetch-card.sh --labels checks it out" % (commit, cache))
        m = re.search(r"^set\(OOFS_PIN ([0-9a-f]+)\)$",
                      open(os.path.join(self.oodos_src, "test", "oo2", "CMakeLists.txt")).read(), re.M)
        if not m:
            raise Failed("no OOFS_PIN in oodos %s's test/oo2/CMakeLists.txt" % commit)
        self.liboofs = fetch(cache, "oofs", m.group(1))
        o2 = os.path.join(self.oodos_src, "oodos2")
        names = ["print-CMD_SRC_" + c for c in COMMANDS] + ["print-SHELL_STACK"]
        said = check(run(["make", "-s", "-C", o2, "--eval", "print-%: ; @echo $($*)"] + names),
                     "oodos's Makefile").stdout.decode().splitlines()
        if len(said) != len(names):
            raise Failed("oodos's Makefile: no sources for %s" % ", ".join(COMMANDS))
        self.cmd_src = {c: [os.path.join(o2, f) for f in said[i].split() if not f.endswith(".h")]
                        for i, c in enumerate(COMMANDS)}
        self.cmd_stack = said[-1].strip()


def fetch(cache, name, commit):
    """A sibling repository checked out at a commit, once, under the cache, as ci/fetch-pin.sh does for a pin."""
    src = os.path.join(cache, "%s-%s" % (name, commit))
    if not os.path.exists(os.path.join(src, ".oocc-fetched")):
        url = os.environ.get(name.upper().replace("-", "_") + "_URL")
        if not url:
            o = check(run(["git", "-C", ROOT, "remote", "get-url", "origin"]), "origin's URL").stdout.decode().strip()
            url = re.sub(r"/oocc(\.git)?$", "/%s.git" % name, o)
        shutil.rmtree(src, ignore_errors=True)
        say("bench: %s %s from %s" % (name, commit, url))
        check(run(["git", "clone", "-q", "--no-checkout", url, src]), "git clone %s" % name)
        check(run(["git", "-C", src, "checkout", "-q", commit]), "git checkout %s %s" % (name, commit))
        open(os.path.join(src, ".oocc-fetched"), "w").close()
    return src


FAT_NAME = re.compile(r"^[A-Z0-9_]{1,8}\.[A-Z0-9_]{0,3}$")


def fat_replace(img, name, data):
    """The file name in a FAT16 card's root (a superfloppy, as the card is: ci/fetch-card.sh) given data instead:
    its clusters reused in order, more taken from the first free ones or the rest freed, in every FAT."""
    assert FAT_NAME.match(name)
    stem, ext = name.split(".")
    want = (stem.ljust(8) + ext.ljust(3)).encode()
    with open(img, "r+b") as f:
        d = bytearray(f.read())
        bps, spc, rsvd, nfat, roots = struct.unpack_from("<HBHBH", d, 11)
        fsize = struct.unpack_from("<H", d, 22)[0] * bps
        fat = rsvd * bps
        root = fat + nfat * fsize
        base = root + (roots * 32 + bps - 1) // bps * bps
        cs = spc * bps
        last = min((len(d) - base) // cs + 2, fsize // 2)

        def get(c):
            return struct.unpack_from("<H", d, fat + 2 * c)[0]

        def put(c, v):
            for i in range(nfat):
                struct.pack_into("<H", d, fat + i * fsize + 2 * c, v)

        for e in range(root, root + roots * 32, 32):
            if bytes(d[e:e + 11]) == want:
                break
        else:
            raise Failed("%s: no %s in its root" % (img, name))
        chain = []
        c = struct.unpack_from("<H", d, e + 26)[0]
        while 2 <= c < 0xFFF0 and len(chain) < last:
            chain.append(c)
            c = get(c)
        need = max(1, (len(data) + cs - 1) // cs)
        for c in chain[need:]:
            put(c, 0)
        chain = chain[:need]
        taken = set(chain)
        c = 2
        while len(chain) < need:
            while c < last and (get(c) != 0 or c in taken):
                c += 1
            if c >= last:
                raise Failed("%s: no room for %s" % (img, name))
            chain.append(c)
            taken.add(c)
        for i, c in enumerate(chain):
            put(c, chain[i + 1] if i + 1 < len(chain) else 0xFFFF)
            piece = data[i * cs:(i + 1) * cs]
            d[base + (c - 2) * cs:base + (c - 1) * cs] = piece + bytes(cs - len(piece))
        struct.pack_into("<H", d, e + 26, chain[0])
        struct.pack_into("<I", d, e + 28, len(data))
        f.seek(0)
        f.write(d)


# --- a variant: the libraries and OODOS tools built with OOCC_OPT_OFF set to its steps (none: every step on) ---------

class Variant:
    def __init__(self, shared, off):
        self.shared = shared
        self.off = off
        self.name = off or "all"
        self.dir = os.path.join(shared.work, "v-" + self.name)

    def build(self):
        """The variant's libraries, and its OODOS tools if the set has them."""
        v = self.dir
        os.makedirs(v)
        for d in ("bin", "include", "cfg", "asminc"):
            os.symlink(os.path.join(ROOT, d), os.path.join(v, d))
        shutil.copytree(os.path.join(ROOT, "libsrc"), os.path.join(v, "libsrc"))
        env = env_off(self.off)
        check(run(["make", "-C", os.path.join(v, "libsrc"), "lib", "QUIET=1", "-j4"], env=env),
              "%s: make lib" % self.name)
        if self.shared.oodos:
            # src/oodos-tools.sh works in its tree's wrk/: a src/ of links to the tree's, and the script itself
            os.makedirs(os.path.join(v, "src"))
            for e in os.listdir(os.path.join(ROOT, "src")):
                s = os.path.join(ROOT, "src", e)
                if e == "oodos-tools.sh":
                    shutil.copy(s, os.path.join(v, "src", e))
                else:
                    os.symlink(s, os.path.join(v, "src", e))
            check(run(["sh", os.path.join(v, "src", "oodos-tools.sh"), os.path.join(v, "tools")], env=env),
                  "%s: src/oodos-tools.sh" % self.name)
            self._oodos(env)

    def _oodos(self, env):
        """OOFS.BIN, on a copy of the card in place of its own, and the commands, by oodos's Makefiles with this
        variant's tools and libraries (the variant's folder as their OOCC)."""
        sh, v = self.shared, self.dir
        o2 = os.path.join(sh.oodos_src, "oodos2")
        fs = os.path.join(v, "oofsbin")
        check(run(["make", "-C", os.path.join(o2, "fs"), "OOCC=" + v,
                   "OOFS=" + sh.liboofs, "OUT=" + fs], env=env), "%s: OOFS.BIN" % self.name)
        self.oofs_map = os.path.join(fs, "OOFS.map")
        self.oofs_code = map_ranges(self.oofs_map, ("HEAD", "CODE", "CODE2", "CODE3", "CODE4", "LIBCODE"))
        self.card = os.path.join(v, "card.img")
        shutil.copy(sh.card, self.card)
        with open(os.path.join(fs, "OOFS.BIN"), "rb") as f:
            fat_replace(self.card, "OOFS.BIN", f.read())
        lib = os.path.join(v, "oslib")
        for c in COMMANDS:
            check(run(["make", "-C", os.path.join(o2, "lib"), "OOCC=" + v, "OUT=" + os.path.join(v, "cmds"),
                       "LIBOUT=" + lib, "NAME=" + c, "SRC=" + " ".join(sh.cmd_src[c]), "STACK=" + sh.cmd_stack],
                      env=env), "%s: %s.816" % (self.name, c))

    def tool(self, name):
        """An OODOS program's file: oocc's tools from src/oodos-tools.sh, the commands from oodos's Makefile."""
        return os.path.join(self.dir, "cmds" if name[:-4] in COMMANDS else "tools", name)

    def jobs(self):
        out = [(self, "corpus", c[0], os.path.join("test", "corpus", c[1]), m)
               for c in CORPUS for m in (c[2] if len(c) > 2 else MODELS)]
        out += [(self, "corpus", n, os.path.join("util", "bench", "kernels", f), m) for n, f in KERNELS for m in MODELS]
        if self.shared.oodos:
            out += [(self, "oodos", n, line, written) for n, line, written in OODOS]
        return out


def map_ranges(path, names):
    """(first, last) address of each of a link map's segments named."""
    out = []
    with open(path, encoding="latin-1") as f:
        lines = iter(f)
        for line in lines:
            if line.startswith("Segment list:"):
                next(lines), next(lines), next(lines)
                for row in lines:
                    fs = row.split()
                    if len(fs) != 5:
                        break
                    if fs[0] in names:
                        out.append((int(fs[1], 16), int(fs[2], 16)))
                break
    if not out:
        raise Failed("%s: none of %s in its segment list" % (path, ", ".join(names)))
    return out


def map_bytes(path):
    """The bytes of a link map's segments, all but BSS and ZEROPAGE (ld65 -m's "Segment list")."""
    total = 0
    seen = False
    with open(path, encoding="latin-1") as f:
        lines = iter(f)
        for line in lines:
            if line.startswith("Segment list:"):
                seen = True
                next(lines), next(lines), next(lines)
                for row in lines:
                    fs = row.split()
                    if len(fs) != 5:
                        break
                    if fs[0] not in ("BSS", "ZEROPAGE"):
                        total += int(fs[3], 16)
                break
    if not seen:
        raise Failed("%s: no segment list" % path)
    return total


def corpus_run(v, name, src, model):
    """(cycles, bytes, output) of one corpus program in one model."""
    sh = v.shared
    d = os.path.join(v.dir, "run", "%s@%s" % (name, model))
    os.makedirs(d)
    path = os.path.join(ROOT, src)
    folder = os.path.dirname(path)
    for f in os.listdir(folder):
        if f.endswith(".in"):
            shutil.copy(os.path.join(folder, f), d)
    lib, cfg, opt = (("oocc-large.lib", "run816-large.cfg", ["--model", "large"]) if model == "large" else
                     ("oocc-medium.lib", "run816.cfg", []))
    env = env_off(v.off)
    b = os.path.join(ROOT, "bin")
    # (cc65 run in the tree, given the source and its folder relative to it, so that a program's __FILE__, which
    # test/corpus/val/unittest.h prints, is the same in any folder: oocc#166)
    check(run([b + "/cc65", "-O"] + opt + ["-I", "include", "-I", os.path.dirname(src), "-o", os.path.join(d, "p.s"),
               src], cwd=ROOT, env=env), "%s@%s: cc65" % (name, model))
    check(run([b + "/ca65", "-o", "p.o", "p.s"], cwd=d), "%s@%s: ca65" % (name, model))
    check(run([b + "/ld65", "-C", os.path.join(v.dir, "lib", cfg), "-m", "p.map", "-o", "p.bin", "p.o",
               os.path.join(v.dir, "lib", lib)], cwd=d), "%s@%s: ld65" % (name, model))
    with open(os.path.join(d, "p.out"), "wb") as o:
        p = subprocess.run([sh.run816, "-x", str(RUN816_LIMIT), "--profile", "p.prof", "p.bin"], cwd=d,
                           stdin=subprocess.DEVNULL, stdout=o, stderr=subprocess.PIPE)
    if p.returncode != 0:
        raise Failed("%s@%s: run816 exit %d: %s" % (name, model, p.returncode,
                                                    p.stderr.decode(errors="replace").strip()[-160:]))
    prof = ooprof.Profile(os.path.join(d, "p.prof"))
    cycles = prof.total - prof.waited
    # (a program that prints its __FILE__ prints the tree's path: that is left out too)
    with open(os.path.join(d, "p.out"), "rb") as f:
        printed = f.read().replace(ROOT.encode(), b"")
    with open(os.path.join(d, "p.out"), "wb") as f:
        f.write(printed)
    if src.startswith(os.path.join("util", "bench", "kernels", "")):
        host_check(name, model, path, d, printed)
    out = (cycles, map_bytes(os.path.join(d, "p.map")), short_hash(os.path.join(d, "p.out")))
    shutil.rmtree(d)
    return out


def host_check(name, model, path, d, printed):
    """A kernel's check (KERNELS): built by the host's C compiler and run, it must print what it printed in run816."""
    cc = os.environ.get("HOSTCC", "gcc")
    check(run([cc, "-std=c99", "-O1", "-DBENCH_HOST", "-o", os.path.join(d, "host"), path]),
          "%s@%s: the host's %s" % (name, model, cc))
    host = check(run([os.path.join(d, "host")], cwd=d), "%s@%s: on the host" % (name, model)).stdout
    if host != printed:
        raise Failed("%s@%s: printed %r, the host %r" % (name, model, printed.decode(errors="replace").strip(),
                                                         host.decode(errors="replace").strip()))


def oodos_run(v, name, line, written):
    """(cycles, bytes, output, OOFS.BIN's cycles) of one OODOS program, run under OODOS on a volume of its own."""
    sh = v.shared
    d = os.path.join(v.dir, "run", name + "@oodos")
    vol = os.path.join(d, "vol")
    os.makedirs(vol)
    tool = v.tool(name)
    shutil.copy(tool, vol)
    with open(os.path.join(d, "LIST.TXT"), "w") as f:
        f.write(line + "\n")
    img = os.path.join(d, "IN.IMG")
    size = sum(os.path.getsize(os.path.join(sh.input, f)) for f in sh.files) + os.path.getsize(tool)
    kb = size // 1024 * 3 + 4096
    check(run([sh.mkfs, "-q", "-s", "%dK" % kb, "-b", "1024", "-n", "4096", "-L", "Tests", "-T",
               "2026-12-04T12:00:00", img]), "%s: mkfs.oofs" % name)
    for s in sh.dirs:
        check(run([sh.oofs, img, "mkdir", ":/" + s]), "%s: oofs mkdir" % name)
    for f in sh.files:
        check(run([sh.oofs, img, "cp", os.path.join(sh.input, f), ":/" + f]), "%s: oofs cp" % name)
    for f in (sh.runner, tool, os.path.join(d, "LIST.TXT")):
        check(run([sh.oofs, img, "cp", f, ":/" + os.path.basename(f)]), "%s: oofs cp" % name)
    with open(tool, "rb") as f:
        stack = struct.unpack_from("<H", f.read(18), 16)[0]
    p = run([sh.harness, "-d", vol, "-p", os.path.join(d, "p.prof"), "-l", sh.labels, "-v", os.path.join(d, "OUT.IMG"),
             sh.kit, v.card, img, str(stack)])
    said = p.stdout.decode(errors="replace")
    if p.returncode != 0 or "exit: code 0 how 0" not in said:
        raise Failed("%s: oodosrun exit %d: %s" % (name, p.returncode,
                                                  (said + p.stderr.decode(errors="replace")).strip()[-200:]))
    # What it printed: COM1's lines from the runner's "run:" line to its "exit:" line, both left out
    m = re.search(r"^run: [^\n]*\n(.*?)^exit: ", said, re.M | re.S)
    if not m:
        raise Failed("%s: no run: and exit: lines from the runner" % name)
    printed = m.group(1).encode()
    if written is None:
        h = hashlib.sha256(printed)
    elif written.endswith("/"):
        # a folder copied from the input's: what it printed, then each file's name and bytes, read back
        h = hashlib.sha256(printed)
        top = line.split()[1]
        for f in sh.files:
            if f.startswith(top + "/"):
                to = written + f[len(top) + 1:]
                out = os.path.join(d, "got")
                if os.path.exists(out):
                    os.remove(out)
                check(run([sh.oofs, os.path.join(d, "OUT.IMG"), "cp", ":/" + to, out]),
                      "%s: its %s from the volume" % (name, to))
                with open(out, "rb") as g:
                    h.update(to.encode() + b"\0" + g.read())
    else:
        check(run([sh.oofs, os.path.join(d, "OUT.IMG"), "cp", ":/" + written, os.path.join(d, written)]),
              "%s: its %s from the volume" % (name, written))
        h = None
    prof = ooprof.Profile(os.path.join(d, "p.prof"))
    cycles = prof.total - prof.waited - prof.not_own
    # OOFS.BIN's: the cycles in its code, less any not the program's process's (as the run's own are counted)
    fs = sum(c - prof.others.get(a, 0) for a, (_, _, c) in prof.ins.items()
             if any(lo <= a <= hi for lo, hi in v.oofs_code))
    output = h.hexdigest()[:12] if h else short_hash(os.path.join(d, written))
    out = (cycles, map_bytes(tool[:-4] + ".map"), output, fs)
    shutil.rmtree(d)
    return out


def measure(variants, jobs_n):
    """{variant name: {entry name: (cycles, bytes, output) or Failed}}, every variant built and its set run."""
    res = {v.name: {} for v in variants}
    with concurrent.futures.ThreadPoolExecutor(jobs_n) as pool:
        built = {pool.submit(v.build): v for v in variants}
        runs = {}
        for fut in concurrent.futures.as_completed(built):
            v = built[fut]
            try:
                fut.result()
            except Failed as e:
                say("bench: %s: not built: %s" % (v.name, e))
                for _, kind, n, _, m in v.jobs():
                    res[v.name][n + "@" + (m if kind == "corpus" else "oodos")] = e
                if v.shared.oodos:
                    res[v.name][OOFS_BIN] = e
                continue
            for job in v.jobs():
                _, kind, n, a, b = job
                f = corpus_run if kind == "corpus" else oodos_run
                runs[pool.submit(f, v, n, a, b)] = (v, n + "@" + (b if kind == "corpus" else "oodos"))
        for fut in concurrent.futures.as_completed(runs):
            v, entry = runs[fut]
            try:
                res[v.name][entry] = fut.result()
            except Failed as e:
                res[v.name][entry] = e
    for v in variants:
        r = res[v.name]
        if not v.shared.oodos or OOFS_BIN in r:
            continue
        runs = sorted(e for e in r if e.endswith("@oodos"))
        bad = [e for e in runs if isinstance(r[e], Failed)]
        if bad:
            r[OOFS_BIN] = Failed("%s failed" % ", ".join(bad))
        else:
            h = hashlib.sha256(" ".join(r[e][2] for e in runs).encode()).hexdigest()[:12]
            r[OOFS_BIN] = (sum(r[e][3] for e in runs), map_bytes(v.oofs_map), h)
        for e in runs:
            if not isinstance(r[e], Failed):
                r[e] = r[e][:3]
    return res


def held_out(entry):
    return entry.split("@")[0] in HELD_OUT


# --- the ledger ----------------------------------------------------------------------------------------------------

def read_ledger():
    if not os.path.exists(LEDGER):
        return {}
    with open(LEDGER, encoding="utf-8") as f:
        return {e["name"]: e for e in json.load(f)["entries"]}


def write_ledger(entries):
    keys = ("name", "cycles", "bytes", "output", "held_out")
    rows = [json.dumps({k: e[k] for k in keys}) for _, e in sorted(entries.items())]
    with open(LEDGER, "w", encoding="utf-8") as f:
        f.write("{\n  \"about\": %s,\n  \"entries\": [\n" % json.dumps(ABOUT))
        f.write(",\n".join("    " + r for r in rows))
        f.write("\n  ]\n}\n")


def ledger(args, shared):
    v = Variant(shared, "")
    got = measure([v], args.jobs)[v.name]
    old = read_ledger()
    new = dict(old)
    for entry, r in sorted(got.items()):
        if isinstance(r, Failed):
            say("  %s: %s; its entry left as it was" % (entry, r))
            continue
        new[entry] = {"name": entry, "cycles": r[0], "bytes": r[1], "output": r[2], "held_out": held_out(entry)}
    for name in sorted(set(new) - set(got)):
        say("  dropped %s: no longer in the set" % name)
        del new[name]
    for name in sorted(new):
        a, b = old.get(name), new[name]
        if not a:
            say("  %s: new, %s cycles, %s bytes" % (name, f"{b['cycles']:,}", f"{b['bytes']:,}"))
            continue
        moved = []
        for k in ("cycles", "bytes"):
            if a[k] != b[k]:
                moved.append("%s %s -> %s (%+.2f%%)" % (k, f"{a[k]:,}", f"{b[k]:,}", 100.0 * (b[k] - a[k]) / a[k]))
        if a["output"] != b["output"]:
            moved.append("its output changed")
        if moved:
            say("  %s: %s" % (name, "; ".join(moved)))
    write_ledger(new)
    say("bench: %d entries in %s" % (len(new), os.path.relpath(LEDGER, ROOT)))


# --- the scores ----------------------------------------------------------------------------------------------------

def steps():
    """The step names StepOn() is asked about in src/cc65, in the order they first appear."""
    names = []
    d = os.path.join(ROOT, "src", "cc65")
    for f in sorted(os.listdir(d)):
        if f.endswith(".c"):
            for n in re.findall(r'StepOn \("(\w+)"\)', open(os.path.join(d, f), encoding="latin-1").read()):
                if n not in names:
                    names.append(n)
    return names


def pct(x, base):
    return "%+.2f%%" % (100.0 * x / base) if base else "-"


def scores(args, shared):
    names = args.steps.split(",") if args.steps else steps()
    for n in names:
        others = [m for m in steps() if m != n and n in m]
        if others:
            sys.exit("bench: step %s is part of %s's name: OOCC_OPT_OFF can't turn it off alone" % (n, others[0]))
    variants = [Variant(shared, "")] + [Variant(shared, n) for n in names]
    say("bench: the set with every step on, and with each of %d off: %s" % (len(names), ", ".join(names)))
    res = measure(variants, args.jobs)
    base = res["all"]
    bad = sorted(e for e, r in base.items() if isinstance(r, Failed))
    for e in bad:
        say("  every step on: %s: %s" % (e, base[e]))
    groups = [("MEDIUM", lambda e: e.endswith("@medium") and not held_out(e)),
              ("LARGE", lambda e: e.endswith("@large") and not held_out(e)),
              ("OODOS", lambda e: e.endswith("@oodos") and e != OOFS_BIN and not held_out(e)),
              ("OOFS.BIN", lambda e: e == OOFS_BIN),
              ("held out", held_out)]
    if not shared.oodos:
        groups = [g for g in groups if g[0] not in ("OODOS", "OOFS.BIN")]
    head = "| Step |" + "".join(" %s cycles | %s bytes |" % (g, g) for g, _ in groups) + " Notes |"
    lines = [head, "|---|" + "---:|---:|" * len(groups) + "---|"]
    nothing = []
    for n in names:
        r = res[n]
        cells = []
        notes = []
        gains = []
        for g, sel in groups:
            es = [e for e in base if sel(e) and e not in bad]
            ok = [e for e in es if not isinstance(r.get(e), Failed)]
            dc = sum(r[e][0] - base[e][0] for e in ok)
            db = sum(r[e][1] - base[e][1] for e in ok)
            tc = sum(base[e][0] for e in ok)
            tb = sum(base[e][1] for e in ok)
            cells.append(" %s (%s) | %s (%s) |" % (f"{dc:,}", pct(dc, tc), f"{db:,}", pct(db, tb)))
            if g in ("MEDIUM", "LARGE"):
                gains += [dc, db]
        for e in sorted(base):
            if e in bad:
                continue
            if isinstance(r.get(e), Failed):
                notes.append("%s failed: %s" % (e, r[e]))
            elif r[e][2] != base[e][2]:
                notes.append("%s prints something else" % e)
        if not any(gains):
            nothing.append(n)
        lines.append("| %s |%s %s |" % (n, "".join(cells), "; ".join(notes)))
    say("")
    say("What each step gains: the set's cycles and bytes with it off, less with every step on (positive: the step")
    say("saves them). Cycles as ooprof diff counts them; bytes, the programs' segments but BSS.")
    say("")
    for l in lines:
        say(l)
    say("")
    totals = []
    for g, sel in groups:
        es = [e for e in base if sel(e) and e not in bad]
        totals.append("%s %s cycles, %s bytes over %d" % (g, f"{sum(base[e][0] for e in es):,}",
                                                          f"{sum(base[e][1] for e in es):,}", len(es)))
    say("With every step on: " + "; ".join(totals) + ".")
    if nothing:
        say("Gaining nothing in MEDIUM or LARGE, cycles or bytes: " + ", ".join(nothing) + ".")


def cores():
    """How many workers: the job's cgroup cap (cpu.max's quota over its period, rounded up) when it is below the CPU
    count, else the CPU count; ci/cores.sh's rule (oocc issue 286: a job on the runner sees 24, capped at 12)."""
    n = os.cpu_count() or 2
    try:
        with open("/sys/fs/cgroup/cpu.max") as f:
            q, p = f.read().split()[:2]
        if q.isdigit() and p.isdigit() and int(p) > 0:
            n = min(n, max(1, -(-int(q) // int(p))))
    except (OSError, ValueError):
        pass
    return n


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    for c in ("ledger", "scores"):
        p = sub.add_parser(c)
        p.add_argument("-j", "--jobs", type=int, default=cores())
        p.add_argument("--keep", action="store_true", help="keep the work folder")
        p.add_argument("--no-oodos", action="store_true", help="the corpus's programs alone (scores only)"
                       if c == "scores" else argparse.SUPPRESS)
        if c == "scores":
            p.add_argument("--steps", help="these steps (a comma-separated list) instead of every one")
    args = ap.parse_args()
    if args.cmd == "ledger" and args.no_oodos:
        sys.exit("bench: the ledger is the whole set")
    work = tempfile.mkdtemp(prefix="oocc-bench.", dir=os.environ.get("TMPDIR"))
    try:
        shared = Shared(work, not args.no_oodos)
        (ledger if args.cmd == "ledger" else scores)(args, shared)
    except Failed as e:
        sys.exit("bench: %s" % e)
    finally:
        if args.keep:
            say("bench: the work is in %s" % work)
        else:
            shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
