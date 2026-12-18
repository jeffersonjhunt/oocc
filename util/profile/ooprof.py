#!/usr/bin/env python3
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
"""ooprof: where a program's cycles and bytes go, by function and by C line, and whether a change helped.

It reads a cycle profile (ooe-6502's docs/PROFILE.md, version 1: what its CycleProfiler writes) with the program's
ld65 debug file (--dbgfile), label file (-Ln) and map (-m). The guide is doc/guide/profile.md.

    ooprof.py report RUN [--top N] [--all] [--json]       the top functions and C lines, with their assembly
    ooprof.py size BUILD [--top N] [--all] [--json]       bytes by function and C line: no run needed
    ooprof.py diff A B [--top N] [--all] [--json]         two builds' runs compared; different output is an error
    ooprof.py hot-sequences RUN [--top N] [--json]        the 2- to 6-instruction sequences that cost the most

RUN and BUILD name a program's files by their common stem: RUN.prof (the profile), RUN.dbg, RUN.lbl, RUN.map and
RUN.out (its output, for diff). `t` or `t.prof` both mean t.prof, t.dbg and the rest. --prof, --dbg, --labels and
--map name a file each instead; --os-labels adds another's labels at their own addresses (OODOS's BOOT.lbl).

A profile made under OODOS (test/oodos/harness.cpp's -p) says where each segment of the program was loaded: the
program's symbols are moved there, and its debug file is needed for it. It says where the program's stack is too:
code run there is the block-move stubs oocc's memcpy, memmove and memset build on it in LARGE, named STUBS.

Exit status: 0, 1 for a usage or input error, 2 when diff's two outputs differ.
"""

import argparse
import bisect
import json
import os
import re
import sys
from collections import defaultdict

PROFILE_VERSION = 1  # the profile files it reads (docs/PROFILE.md in ooe-6502)
JSON_VERSION = 1     # its own --json output (doc/guide/profile.md, "The JSON")
TOP = 20

NO_SYMBOL = "(no symbol)"
SPLIT_NAMES = ("program", "oodos", "interrupts", "other", "idle")  # the `split` line's, in its order
SPLIT_TEXT = ("the program", "OODOS on its behalf", "interrupts", "other processes", "idle")
ENTRY_ROW = "(interrupt and reset entries)"
DMA_ROW = "(DMA)"
STUBS = "(block-move stubs on the stack)"  # under OODOS, code run on the program's stack (libsrc/string/farmove.inc)


class InputError(Exception):
    pass


def hex6(a):
    return "%06X" % a


# --- the inputs ------------------------------------------------------------------------------------------------


class Profile:
    """A profile file: its header, and its I, C and X lines."""

    def __init__(self, path):
        self.path = path
        self.header = {}
        self.ins = {}      # address: [opcode, executions, cycles]
        self.calls = {}    # (site, callee): [count, cycles]
        self.ints = {}     # (vector, handler): [count, cycles]
        self.irqoff = None # (cycles, from, to or None)
        self.hostwait = None  # run816's host waits: (cycles, requests), or None for a profile with none given
        self.waits = {}    # address: the host waits' cycles in that instruction's (W lines)
        self.split = None  # under OODOS: (program, OODOS on its behalf, interrupts, other processes, idle)
        self.process = None  # under OODOS: the program's process ID
        self.segments = []  # under OODOS: (n, address, bytes, file offset, file bytes) of each .816 segment
        self.stack = None  # under OODOS: the program's own stack, (address, bytes)
        self.others = {}   # under OODOS: address: the cycles in that instruction's not the program's own (N lines)
        try:
            f = open(path, encoding="ascii")
        except OSError as e:
            raise InputError("%s: %s" % (path, e.strerror))
        with f:
            first = f.readline().split()
            if len(first) != 2 or first[0] != "ooe-profile":
                raise InputError("%s: not a profile (its first line isn't `ooe-profile N`)" % path)
            if first[1] != str(PROFILE_VERSION):
                raise InputError("%s: profile version %s; this reads version %d" % (path, first[1], PROFILE_VERSION))
            for n, line in enumerate(f, 2):
                fields = line.split()
                if not fields or fields[0].startswith("#"):
                    continue
                try:
                    self._line(fields)
                except (ValueError, IndexError):
                    raise InputError("%s:%d: a bad `%s` line" % (path, n, fields[0]))
        for need in ("total", "dma", "entry"):
            if need not in self.header:
                raise InputError("%s: no `%s` line" % (path, need))

    def _line(self, f):
        k = f[0]
        if k == "I":
            self.ins[int(f[1], 16)] = [int(f[2], 16), int(f[3]), int(f[4])]
        elif k == "C":
            self.calls[(int(f[1], 16), int(f[2], 16))] = [int(f[3]), int(f[4])]
        elif k == "X":
            self.ints[(int(f[1], 16), int(f[2], 16))] = [int(f[3]), int(f[4])]
        elif k in ("total", "dma", "entry", "interrupt"):
            self.header[k] = int(f[1])
        elif k == "cpu":
            self.header[k] = f[1]
        elif k == "hostwait":
            self.hostwait = (int(f[1]), int(f[2]))
        elif k == "W":
            self.waits[int(f[1], 16)] = int(f[2])
        elif k == "split":
            self.split = tuple(int(x) for x in f[1:6])
            if len(self.split) != 5:
                raise ValueError
        elif k == "process":
            self.process = int(f[1])
        elif k == "segment":
            self.segments.append((int(f[1]), int(f[2], 16), int(f[3]), int(f[4]), int(f[5])))
        elif k == "stack":
            self.stack = (int(f[1], 16), int(f[2]))
        elif k == "N":
            self.others[int(f[1], 16)] = int(f[2])
        elif k == "irqoff":
            self.irqoff = (int(f[1]), None if f[2] == "-" else int(f[2], 16), None if f[3] == "-" else int(f[3], 16))
        # any other kind is a later version 1's: skipped

    @property
    def total(self):
        return self.header["total"]

    @property
    def waited(self):
        """The host waits' cycles (run816's, doc/guide/profile.md): 0 when the profile gives none."""
        return self.hostwait[0] if self.hostwait else 0

    @property
    def not_own(self):
        """Under OODOS, the cycles not the program's own (interrupts', other processes', idle's): else 0."""
        return sum(self.split[2:]) if self.split else 0

    def left_out(self, a):
        """The cycles of the instruction at `a` that diff leaves out: host waits, and under OODOS not the program's."""
        return self.waits.get(a, 0) + self.others.get(a, 0)


def _dbg_fields(rest):
    """ld65's `key=value,key=value` (values may be quoted strings with commas)."""
    out = {}
    for m in re.finditer(r'(\w+)=("(?:[^"\\]|\\.)*"|[^,]*)', rest):
        v = m.group(2)
        out[m.group(1)] = v[1:-1] if v.startswith('"') else v
    return out


class Debug:
    """ld65's --dbgfile: segments, spans, files, lines, scopes and symbols. `moved` (a Relocation): the program's
    segments where they were loaded."""

    def __init__(self, path, moved=None):
        self.path = path
        self.dir = os.path.dirname(path)
        self.segs = {}   # id: dict(name, start, size, out)
        spans = {}       # id: (seg, start, size)
        self.files = {}  # id: name
        lines = []
        scopes = []
        syms = {}
        csyms = {}
        try:
            f = open(path, encoding="utf-8", errors="replace")
        except OSError as e:
            raise InputError("%s: %s" % (path, e.strerror))
        with f:
            for raw in f:
                kind, _, rest = raw.rstrip("\n").partition("\t")
                if kind not in ("seg", "span", "file", "line", "scope", "sym", "csym"):
                    continue
                d = _dbg_fields(rest)
                i = int(d["id"])
                if kind == "seg":
                    self.segs[i] = {"name": d["name"], "start": int(d["start"], 16), "size": int(d["size"], 16),
                                    "out": "oname" in d, "ooffs": int(d["ooffs"]) if "ooffs" in d else None}
                elif kind == "span":
                    spans[i] = (int(d["seg"]), int(d["start"]), int(d["size"]))
                elif kind == "file":
                    self.files[i] = d["name"]
                elif kind == "line" and "span" in d:
                    lines.append((int(d["file"]), int(d["line"]), int(d.get("type", "0")),
                                  [int(s) for s in d["span"].split("+")]))
                elif kind == "scope":
                    scopes.append(d)
                elif kind == "sym":
                    syms[i] = d
                elif kind == "csym":
                    csyms[i] = d

        if moved:
            moved.learn(self.segs.values())
            for sg in self.segs.values():
                at = moved.at(sg["start"]) if sg["size"] else None
                if at is not None:
                    sg["start"] = at

        def where(span_id):
            seg, start, size = spans[span_id]
            return self.segs[seg]["start"] + start, size

        # C lines (type 1) and assembly lines (type 0) by address; where spans nest, the smallest covers.
        self.c_at = {}     # address: (file id, line)
        self.c_size = {}   # (file id, line): bytes
        self.c_spans = defaultdict(list)  # (file id, line): [(start, size)]
        self.asm_at = {}   # instruction address: (file id, line, size)
        best = {}
        for file_id, line, kind, span_ids in lines:
            for s in span_ids:
                start, size = where(s)
                if kind == 1:
                    key = (file_id, line)
                    if (start, size) not in self.c_spans[key]:
                        self.c_spans[key].append((start, size))
                    for a in range(start, start + size):
                        if a not in best or size < best[a]:
                            best[a] = size
                            self.c_at[a] = key
                elif kind == 0 and size:
                    old = self.asm_at.get(start)
                    if old is None or size < old[2]:
                        self.asm_at[start] = (file_id, line, size)
        for key, ss in self.c_spans.items():
            self.c_size[key] = sum(size for _, size in ss)

        # The C functions: their scopes, named by their C names.
        c_names = {d.get("sym"): d["name"] for d in csyms.values() if "sym" in d}
        self.functions = []  # (start, size, name, file id, line)
        for d in scopes:
            if d.get("type") != "scope" or "span" not in d:
                continue
            start = min(where(int(s))[0] for s in d["span"].split("+"))
            size = int(d.get("size", "0"))
            name = c_names.get(d.get("sym"), d["name"].lstrip("_"))
            first = min(((self.c_at[a][1], self.c_at[a][0]) for a in range(start, start + size) if a in self.c_at),
                        default=(0, None))
            self.functions.append((start, size, name, first[1], first[0]))
        # Labels with an address in a segment (the user's modules', with -g): locals (cc65's Lnnnn, @x) left out.
        self.labels = []
        for d in syms.values():
            if d.get("type") == "lab" and "val" in d and "seg" in d and not _local(d["name"]):
                a = int(d["val"], 16)
                a = moved.at(a) if moved else a
                if a is not None:
                    self.labels.append((a, d["name"]))

    def image_bytes(self):
        return sum(s["size"] for s in self.segs.values() if s["out"])

    def source(self, file_id):
        return _read_lines(self.files.get(file_id, ""), self.dir)


_SOURCES = {}


def _read_lines(name, base):
    """A source file's lines, found as named, beside the debug file, or under this repository's libsrc/."""
    if not name:
        return None
    here = os.path.dirname(os.path.abspath(__file__))
    for p in (name, os.path.join(base, name), os.path.join(here, "..", "..", "libsrc", name)):
        p = os.path.normpath(p)
        if p in _SOURCES:
            return _SOURCES[p]
        if os.path.isfile(p):
            with open(p, encoding="utf-8", errors="replace") as f:
                _SOURCES[p] = f.read().split("\n")
            return _SOURCES[p]
    return None


def _local(name):
    return bool(re.match(r"^(L[0-9A-F]{4}|@.*)$", name))


def _linker_symbol(name):
    return bool(re.match(r"^__\w+_(LOAD|RUN|SIZE|START|LAST|FILEOFFS)__$", name)) or name.startswith("__STACK")


class Relocation:
    """Under OODOS, where each segment of the program was loaded (the profile's `segment` lines), and so where an
    address it was linked at is. A .816 segment is found in the debug file by where its bytes are in the file (each
    debug segment's `ooffs`): its link address is that segment's less its offset in it."""

    def __init__(self, segments):
        self.segments = segments  # (n, address, bytes, file offset, file bytes)
        self.link = {}            # n: its link address

    def learn(self, dbg_segs):
        for sg in dbg_segs:
            if sg["ooffs"] is None or not sg["size"]:
                continue
            for n, _, _, foff, fsize in self.segments:
                if foff <= sg["ooffs"] < foff + fsize:
                    self.link.setdefault(n, sg["start"] - (sg["ooffs"] - foff))
        if not self.link:
            raise InputError("the debug file has none of the program's segments: is it this program's?")

    def at(self, a):
        """Where the address `a` the program was linked at was loaded, or None if in none of its segments."""
        for n, load, size, _, _ in self.segments:
            link = self.link.get(n)
            if link is not None and link <= a < link + size:
                return load + (a - link)
        return None

    def linked(self, a):
        """The address the program was linked at for `a`, where it was loaded: `a` if in none of its segments."""
        for n, load, size, _, _ in self.segments:
            link = self.link.get(n)
            if link is not None and load <= a < load + size:
                return link + (a - load)
        return a


def read_labels(path, moved=None):
    """ld65's -Ln file: `al ADDRESS .name` (`moved`: the program's, where it was loaded)."""
    out = []
    try:
        f = open(path, encoding="utf-8", errors="replace")
    except OSError as e:
        raise InputError("%s: %s" % (path, e.strerror))
    with f:
        for line in f:
            p = line.split()
            if len(p) >= 3 and p[0] == "al":
                name = p[2].lstrip(".")
                if not _local(name) and not _linker_symbol(name):
                    a = int(p[1], 16)
                    a = moved.at(a) if moved else a
                    if a is not None:
                        out.append((a, name))
    return out


def code_segment(name):
    """A segment that holds code, by oocc's configs' names: CODE, LIBCODE, STARTUP, ONCE and any other *CODE."""
    return "CODE" in name or name in ("STARTUP", "ONCE")


def read_map(path, moved=None):
    """ld65's -m map: the modules, each code segment's part of them, as absolute address ranges (`moved`: the
    program's, where it was loaded)."""
    try:
        f = open(path, encoding="utf-8", errors="replace")
    except OSError as e:
        raise InputError("%s: %s" % (path, e.strerror))
    with f:
        text = f.read().split("\n")
    seg_start = {}
    mods = []  # (module name, segment, offset, size)
    section = None
    module = None
    for line in text:
        if line.endswith(" list:") or line.endswith(" list by name:") or line.endswith(" list by value:"):
            section = line
            continue
        if section == "Modules list:":
            if line and not line.startswith(" ") and line.endswith(":"):
                module = line[:-1]
                m = re.match(r"^.*\((.*)\)$", module)  # a library's member: lib/x.lib(y.o)
                module = m.group(1) if m else os.path.basename(module)
            else:
                m = re.match(r"^\s+(\S+)\s+Offs=([0-9A-F]+)\s+Size=([0-9A-F]+)", line)
                if m and module:
                    mods.append((module, m.group(1), int(m.group(2), 16), int(m.group(3), 16)))
        elif section == "Segment list:":
            m = re.match(r"^(\S+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+", line)
            if m:
                seg_start[m.group(1)] = int(m.group(2), 16)
    out = []
    for module, seg, offs, size in mods:
        if seg in seg_start and size and code_segment(seg):
            a = seg_start[seg] + offs
            a = moved.at(a) if moved else a
            if a is not None:
                out.append((a, size, module, seg))
    return sorted(out)


# --- a run, and who owns each address --------------------------------------------------------------------------


class Run:
    """A program's files by their stem, read as far as they exist."""

    def __init__(self, stem, prof=None, dbg=None, labels=None, map_=None, need_profile=True, os_labels=()):
        if stem.endswith(".prof"):
            stem = stem[:-5]
        self.stem = stem
        self.name = os.path.basename(stem)

        def pick(given, ext):
            if given:
                return given
            p = stem + ext
            return p if os.path.isfile(p) else None

        prof = pick(prof, ".prof")
        if need_profile and not prof:
            raise InputError("%s.prof: no profile" % stem)
        self.profile = Profile(prof) if prof else None
        dbg = pick(dbg, ".dbg")
        moved = self.moved = None
        if self.profile and self.profile.segments:  # under OODOS: the program's symbols where it was loaded
            if not dbg:
                raise InputError("%s.dbg: a profile under OODOS needs the debug file (ld65 --dbgfile), to find the "
                                 "program where it was loaded" % stem)
            moved = self.moved = Relocation(self.profile.segments)
        self.debug = Debug(dbg, moved) if dbg else None
        lbl = pick(labels, ".lbl")
        self.labels = read_labels(lbl, moved) if lbl else []
        mp = pick(map_, ".map")
        self.modules = read_map(mp, moved) if mp else []
        self.os_labels = [x for path in os_labels for x in read_labels(path)]
        out = stem + ".out"
        self.output_path = out if os.path.isfile(out) else None
        if not need_profile and not self.debug:
            raise InputError("%s.dbg: no debug file (ld65 --dbgfile)" % stem)
        self.owner = Owners(self)


class Owners:
    """Which function each address is in.

    A C function's scope (the debug file's) owns its bytes. Other code is a module's (the map's), and within the
    module the nearest label at or before it, or the nearest callee the profile saw called, owns it: a module's
    helper with no exported name (the runtime's shared divide behind n816_udiv32 and n816_umod32, say) is a function
    of its own, named as having no symbol, never charged to the exported label before it. Code in no module is
    the nearest label's in its bank, else no symbol's.
    """

    def __init__(self, run):
        self.functions = {}  # start: dict(name, module, bytes, file, line, kind)
        dbg = run.debug
        scopes = sorted(dbg.functions) if dbg else []
        self.scope_starts = [s[0] for s in scopes]
        self.scopes = scopes
        for start, size, name, file_id, line in scopes:
            self.functions[start] = {"name": name, "address": start, "bytes": size,
                                     "file": dbg.files.get(file_id) if file_id is not None else None, "line": line,
                                     "module": None, "symbol": True}
        names = {}
        for a, n in (dbg.labels if dbg else []) + run.labels + run.os_labels:
            names.setdefault(a, n)
        callees = set()
        if run.profile:
            callees = {c for (_, c) in run.profile.calls} | {h for (_, h) in run.profile.ints}
        self.mods = run.modules
        self.mod_starts = [m[0] for m in self.mods]
        # Boundaries inside each module: its start, its labels, its callees.
        self.bounds = {}  # module index: sorted starts
        for i, (start, size, module, seg) in enumerate(self.mods):
            b = {start}
            b |= {a for a in names if start <= a < start + size}
            b |= {a for a in callees if start <= a < start + size}
            b = sorted(b)
            self.bounds[i] = b
            for j, a in enumerate(b):
                if self._in_scope(a) is not None:
                    continue
                end = b[j + 1] if j + 1 < len(b) else start + size
                if a in names:
                    name, sym = names[a], True
                else:  # (named by its address at the link, the same wherever OODOS loaded it)
                    name, sym = "%s $%s in %s" % (NO_SYMBOL, hex6(run.moved.linked(a) if run.moved else a),
                                                  module), False
                self.functions.setdefault(a, {"name": name, "address": a, "bytes": end - a, "file": None,
                                              "line": None, "module": module, "symbol": sym})
        # Outside every module: callees, and with no map, labels, by bank. With a map, a label outside the modules'
        # code (an equate, data) owns no code.
        loose = callees | {a for a, _ in run.os_labels} if self.mods else set(names) | callees
        self.loose = sorted(a for a in loose if self._module(a) is None and self._in_scope(a) is None)
        self.names = names
        self.stack = run.profile.stack if run.profile else None

    def _in_scope(self, a):
        i = bisect.bisect_right(self.scope_starts, a) - 1
        if i >= 0 and a < self.scopes[i][0] + self.scopes[i][1]:
            return self.scopes[i][0]
        return None

    def _module(self, a):
        i = bisect.bisect_right(self.mod_starts, a) - 1
        if i >= 0 and a < self.mods[i][0] + self.mods[i][1]:
            return i
        return None

    def of(self, a):
        """The start of the function `a` is in (a key of self.functions)."""
        s = self._in_scope(a)
        if s is not None:
            return s
        m = self._module(a)
        if m is not None:
            b = self.bounds[m]
            return b[bisect.bisect_right(b, a) - 1]
        if self.stack and self.stack[0] <= a < self.stack[0] + self.stack[1]:  # the program's code on its stack
            if "stubs" not in self.functions:
                self.functions["stubs"] = {"name": STUBS, "address": self.stack[0], "bytes": None, "file": None,
                                           "line": None, "module": None, "symbol": False}
            return "stubs"
        i = bisect.bisect_right(self.loose, a) - 1
        if i >= 0 and self.loose[i] >> 16 == a >> 16:
            start = self.loose[i]
            if start not in self.functions:
                sym = start in self.names
                self.functions[start] = {"name": self.names[start] if sym else "%s $%s" % (NO_SYMBOL, hex6(start)),
                                         "address": start, "bytes": None, "file": None, "line": None, "module": None,
                                         "symbol": sym}
            return start
        key = ("bank", a >> 16)
        if key not in self.functions:
            self.functions[key] = {"name": "%s bank $%02X" % (NO_SYMBOL, a >> 16), "address": (a >> 16) << 16,
                                   "bytes": None, "file": None, "line": None, "module": None, "symbol": False}
        return key


# --- the reports ---------------------------------------------------------------------------------------------


def functions_by_cycles(run, less_waits=False):
    """Every function that ran, its own cycles, executions of its instructions, calls and inclusive cycles.

    less_waits: its own cycles without the host waits in them, nor under OODOS the cycles not the program's own
    (diff's)."""
    prof, owner = run.profile, run.owner
    rows = {}
    for a, (_, runs, cycles) in prof.ins.items():
        k = owner.of(a)
        r = rows.setdefault(k, dict(owner.functions[k], cycles=0, calls=0, inclusive=0))
        r["cycles"] += cycles - (min(prof.left_out(a), cycles) if less_waits else 0)
    for (site, callee), (count, cycles) in list(prof.calls.items()) + list(prof.ints.items()):
        k = owner.of(callee)
        r = rows.setdefault(k, dict(owner.functions[k], cycles=0, calls=0, inclusive=0))
        if callee == r["address"]:
            r["calls"] += count
            r["inclusive"] += cycles
    return sorted(rows.values(), key=lambda r: (-r["cycles"], r["address"] if isinstance(r["address"], int) else 0))


def c_lines(run, with_cycles=True):
    """Each C line: its cycles (with a profile), bytes, text and generated assembly."""
    dbg, prof = run.debug, run.profile
    if not dbg:
        return []
    rows = {}
    for key, spans in dbg.c_spans.items():
        rows[key] = {"file": dbg.files.get(key[0]), "line": key[1], "bytes": dbg.c_size[key], "cycles": 0,
                     "_file": key[0]}
    if with_cycles and prof:
        for a, (_, runs, cycles) in prof.ins.items():
            key = dbg.c_at.get(a)
            if key:
                rows[key]["cycles"] += cycles
    for r in rows.values():
        src = dbg.source(r["_file"])
        r["text"] = src[r["line"] - 1].strip() if src and 0 < r["line"] <= len(src) else None
    return list(rows.values())


def assembly(run, key):
    """The instructions of C line `key` ((file id, line)): address, text, executions, cycles."""
    dbg, prof = run.debug, run.profile
    out = []
    for start, size in sorted(dbg.c_spans.get(key, [])):
        for a in range(start, start + size):
            if a in dbg.asm_at and dbg.c_at.get(a) == key:
                file_id, line, _ = dbg.asm_at[a]
                src = dbg.source(file_id)
                text = " ".join(src[line - 1].split()) if src and 0 < line <= len(src) else None
                ins = prof.ins.get(a) if prof else None
                out.append({"address": a, "text": text, "executions": ins[1] if ins else 0,
                            "cycles": ins[2] if ins else 0})
    return out


def _function_json(r, total=None):
    out = {"name": r["name"], "address": hex6(r["address"]) if isinstance(r["address"], int) else None,
           "symbol": r["symbol"], "module": r["module"], "file": r["file"], "line": r["line"], "bytes": r["bytes"]}
    if total is not None:
        out.update({"cycles": r["cycles"], "share": round(r["cycles"] / total, 6) if total else 0.0,
                    "calls": r["calls"], "inclusive": r["inclusive"]})
    return out


def _fmt(n):
    return "{:,}".format(n) if isinstance(n, int) else "-"


def report(run, top, as_json):
    prof = run.profile
    total = prof.total
    funcs = functions_by_cycles(run)
    own = sum(r["cycles"] for r in funcs)
    entry, dma = prof.header["entry"], prof.header["dma"]
    if own + entry + dma != total:
        raise InputError("%s: its instructions' cycles (%d), entries (%d) and DMA (%d) don't add up to its total (%d)"
                         % (prof.path, own, entry, dma, total))
    split = prof.split
    if split and sum(split) != total:
        raise InputError("%s: its split under OODOS (%d) doesn't add up to its total (%d)" % (prof.path, sum(split),
                                                                                           total))
    lines = sorted((r for r in c_lines(run) if r["cycles"]), key=lambda r: -r["cycles"])
    shown_f = funcs if top is None else funcs[:top]
    shown_l = lines if top is None else lines[:top]
    no_symbol = sum(r["cycles"] for r in funcs if not r["symbol"])
    in_lines = sum(r["cycles"] for r in lines)
    irq = prof.irqoff
    if as_json:
        out = {
            "kind": "report", "version": JSON_VERSION, "run": run.name, "cpu": prof.header.get("cpu"),
            "total": total, "dma": dma, "entry": entry, "interrupt": prof.header.get("interrupt", 0),
            "instructions": own, "no_symbol": no_symbol, "c_lines": in_lines,
            "hostwait": {"cycles": prof.hostwait[0], "requests": prof.hostwait[1]} if prof.hostwait else None,
            "oodos": dict(zip(SPLIT_NAMES, split), process=prof.process) if split else None,
            "irqoff": {"cycles": irq[0], "from": hex6(irq[1]) if irq and irq[1] is not None else None,
                       "to": hex6(irq[2]) if irq and irq[2] is not None else None} if irq else None,
            "functions": [_function_json(r, total) for r in shown_f],
            "functions_shown": len(shown_f), "functions_all": len(funcs),
            "lines": [], "lines_shown": len(shown_l), "lines_all": len(lines),
        }
        for r in shown_l:
            out["lines"].append({"file": r["file"], "line": r["line"], "text": r["text"], "cycles": r["cycles"],
                                 "share": round(r["cycles"] / total, 6) if total else 0.0, "bytes": r["bytes"],
                                 "asm": [{"address": hex6(i["address"]), "text": i["text"],
                                          "executions": i["executions"], "cycles": i["cycles"]}
                                         for i in assembly(run, (r["_file"], r["line"]))]})
        print(json.dumps(out, indent=1))
        return 0
    print("%s: %s cycles: instructions %s (%s with no symbol), interrupt and reset entries %s, DMA %s"
          % (run.name, _fmt(total), _fmt(own), _fmt(no_symbol), _fmt(entry), _fmt(dma)))
    if prof.header.get("interrupt"):
        print("  in interrupts (their entries and handlers): %s" % _fmt(prof.header["interrupt"]))
    if prof.hostwait and prof.hostwait[1]:
        print("  waiting on run816's host I/O: %s in %s requests (in the instructions' cycles; diff leaves them out)"
              % (_fmt(prof.hostwait[0]), _fmt(prof.hostwait[1])))
    if split:
        print("  under OODOS, process %s: %s (diff leaves out the last three)" % (
            prof.process, ", ".join("%s %s (%.1f%%)" % (SPLIT_TEXT[i], _fmt(n), 100.0 * n / total if total else 0)
                                    for i, n in enumerate(split))))
    if irq and irq[0]:
        print("  interrupts off at most %s cycles, from %s to %s" % (_fmt(irq[0]), hex6(irq[1]),
                                                                    hex6(irq[2]) if irq[2] is not None else "the end"))
    print()
    print("Functions by their own cycles (%d of %d):" % (len(shown_f), len(funcs)))
    print("%12s %6s %6s %8s %12s  %s" % ("cycles", "share", "bytes", "calls", "inclusive", "function"))
    for r in shown_f:
        where = " (%s:%d)" % (r["file"], r["line"]) if r["file"] else (" (%s)" % r["module"] if r["module"] and
                                                                         r["symbol"] else "")
        print("%12s %5.1f%% %6s %8s %12s  %s%s" % (_fmt(r["cycles"]), 100.0 * r["cycles"] / total if total else 0,
                                                   _fmt(r["bytes"]), _fmt(r["calls"]),
                                                   _fmt(r["inclusive"]) if r["calls"] else "-", r["name"], where))
    print("%12s %5.1f%% %6s %8s %12s  %s" % (_fmt(entry), 100.0 * entry / total if total else 0, "", "", "", ENTRY_ROW))
    print("%12s %5.1f%% %6s %8s %12s  %s" % (_fmt(dma), 100.0 * dma / total if total else 0, "", "", "", DMA_ROW))
    if top is not None and len(funcs) > top:
        rest = sum(r["cycles"] for r in funcs[top:])
        print("%12s %5.1f%% %6s %8s %12s  (%d more functions)" % (_fmt(rest), 100.0 * rest / total if total else 0,
                                                                    "", "", "", len(funcs) - top))
    print("%12s %5.1f%%  the total" % (_fmt(total), 100.0 if total else 0))
    if lines:
        print()
        print("C lines by cycles (%d of %d; %s cycles are in C lines):" % (len(shown_l), len(lines), _fmt(in_lines)))
        for r in shown_l:
            print("%12s %5.1f%% %5sB  %s:%d  %s" % (_fmt(r["cycles"]), 100.0 * r["cycles"] / total if total else 0,
                                                   r["bytes"], r["file"], r["line"], r["text"] or ""))
            for i in assembly(run, (r["_file"], r["line"])):
                print("%31s  %s %10s x %8s  %s" % ("", hex6(i["address"]), _fmt(i["cycles"]), _fmt(i["executions"]),
                                                  i["text"] or ""))
    elif not run.debug:
        print()
        print("(no %s.dbg: no C lines; link with ld65 --dbgfile and compile with -g)" % run.stem)
    return 0


def _static_functions(run):
    """Every function's bytes, from the debug file's scopes and the map's modules: no profile."""
    owner = run.owner
    for m in range(len(owner.mods)):
        for a in owner.bounds[m]:
            owner.of(a)
    return sorted((r for r in owner.functions.values() if r["bytes"]), key=lambda r: (-r["bytes"], r["address"]))


def size(run, top, as_json):
    funcs = _static_functions(run)
    lines = sorted(c_lines(run, with_cycles=False), key=lambda r: -r["bytes"])
    shown_f = funcs if top is None else funcs[:top]
    shown_l = lines if top is None else lines[:top]
    image = run.debug.image_bytes()
    if as_json:
        print(json.dumps({"kind": "size", "version": JSON_VERSION, "build": run.name, "image": image,
                          "segments": {s["name"]: {"bytes": s["size"], "in_image": s["out"]}
                                       for s in run.debug.segs.values() if s["size"]},
                          "functions": [_function_json(r) for r in shown_f], "functions_all": len(funcs),
                          "lines": [{"file": r["file"], "line": r["line"], "text": r["text"], "bytes": r["bytes"]}
                                    for r in shown_l], "lines_all": len(lines)}, indent=1))
        return 0
    print("%s: %s bytes in the image (%s)" % (run.name, _fmt(image), ", ".join(
        "%s %s" % (s["name"], _fmt(s["size"])) for s in run.debug.segs.values() if s["size"] and s["out"])))
    print()
    print("Functions by bytes (%d of %d):" % (len(shown_f), len(funcs)))
    for r in shown_f:
        print("%8s  %s%s" % (_fmt(r["bytes"]), r["name"], " (%s:%d)" % (r["file"], r["line"]) if r["file"] else ""))
    if lines:
        print()
        print("C lines by bytes (%d of %d):" % (len(shown_l), len(lines)))
        for r in shown_l:
            print("%8s  %s:%d  %s" % (_fmt(r["bytes"]), r["file"], r["line"], r["text"] or ""))
    return 0


def diff(a, b, top, as_json):
    for r in (a, b):
        if not r.output_path:
            raise InputError("%s.out: no output to compare; diff compares two runs whose output is the same" % r.stem)
    with open(a.output_path, "rb") as fa, open(b.output_path, "rb") as fb:
        same = fa.read() == fb.read()
    if not same:
        msg = "%s and %s: the outputs differ (%s, %s): the change is wrong, whatever the cycles say" % (
            a.name, b.name, a.output_path, b.output_path)
        if as_json:
            print(json.dumps({"kind": "diff", "version": JSON_VERSION, "a": a.name, "b": b.name, "same_output": False,
                              "error": msg}, indent=1))
        print("ooprof diff: " + msg, file=sys.stderr)
        return 2
    # run816's host waits hang on where its slices end, not on the code; under OODOS, interrupts, other processes and
    # idle aren't the program's: all left out of the totals and the functions
    fa = {r["name"]: r for r in functions_by_cycles(a, less_waits=True)}
    fb = {r["name"]: r for r in functions_by_cycles(b, less_waits=True)}
    wa, wb = a.profile.waited, b.profile.waited
    oa, ob = a.profile.not_own, b.profile.not_own
    ta, tb = a.profile.total - wa - oa, b.profile.total - wb - ob
    ia = a.debug.image_bytes() if a.debug else None
    ib = b.debug.image_bytes() if b.debug else None
    rows = []
    for name in set(fa) | set(fb):
        ra, rb = fa.get(name), fb.get(name)
        ca, cb = (ra["cycles"] if ra else 0), (rb["cycles"] if rb else 0)
        ba, bb = (ra["bytes"] if ra else None), (rb["bytes"] if rb else None)
        rows.append({"name": name, "cycles_a": ca, "cycles_b": cb, "cycles_change": cb - ca,
                     "bytes_a": ba, "bytes_b": bb,
                     "bytes_change": bb - ba if isinstance(ba, int) and isinstance(bb, int) else None})
    rows.sort(key=lambda r: (-abs(r["cycles_change"]), -abs(r["bytes_change"] or 0), r["name"]))
    changed = [r for r in rows if r["cycles_change"] or r["bytes_change"]]
    shown = changed if top is None else changed[:top]
    if as_json:
        print(json.dumps({"kind": "diff", "version": JSON_VERSION, "a": a.name, "b": b.name, "same_output": True,
                          "cycles_a": ta, "cycles_b": tb, "cycles_change": tb - ta,
                          "hostwait_a": wa, "hostwait_b": wb, "others_a": oa, "others_b": ob,
                          "image_a": ia, "image_b": ib,
                          "image_change": ib - ia if ia is not None and ib is not None else None,
                          "functions": shown, "functions_changed": len(changed)}, indent=1))
        return 0

    def pct(x, y):
        return "%+.1f%%" % (100.0 * (y - x) / x) if x else ""

    print("%s -> %s: the same output" % (a.name, b.name))
    print("  cycles %s -> %s (%+d, %s)" % (_fmt(ta), _fmt(tb), tb - ta, pct(ta, tb)))
    if wa or wb:
        print("  (run816's host waits left out: %s and %s)" % (_fmt(wa), _fmt(wb)))
    if oa or ob:
        print("  (under OODOS, interrupts, other processes and idle left out: %s and %s)" % (_fmt(oa), _fmt(ob)))
    if ia is not None and ib is not None:
        print("  image bytes %s -> %s (%+d)" % (_fmt(ia), _fmt(ib), ib - ia))
    print()
    print("Functions that changed (%d of %d):" % (len(shown), len(changed)))
    for r in shown:
        print("%12s -> %-12s %8s   bytes %s -> %s  %s" % (
            _fmt(r["cycles_a"]), _fmt(r["cycles_b"]), "%+d" % r["cycles_change"], _fmt(r["bytes_a"]),
            _fmt(r["bytes_b"]), r["name"]))
    return 0


def hot_sequences(run, top, as_json, mnemonics):
    dbg, prof = run.debug, run.profile
    if not dbg:
        raise InputError("%s.dbg: hot-sequences needs the debug file (each instruction's length and text)" % run.stem)
    addrs = sorted(a for a in dbg.asm_at if a in prof.ins)
    seqs = defaultdict(lambda: {"cycles": 0, "places": 0, "executions": 0, "at": []})

    def text(a):
        file_id, line, _ = dbg.asm_at[a]
        src = dbg.source(file_id)
        t = src[line - 1] if src and 0 < line <= len(src) else "op $%02X" % prof.ins[a][0]
        t = re.sub(r";.*$", "", t).strip()
        t = re.sub(r"^[\w@]+:", "", t)  # a label on the line
        t = " ".join(t.split())
        return t.split(" ")[0] if mnemonics else t

    # Straight-line runs: each instruction's next is the one after its bytes, and ran as often.
    chains, chain = [], []
    for a in addrs:
        if chain:
            p = chain[-1]
            if p + dbg.asm_at[p][2] == a and prof.ins[p][1] == prof.ins[a][1] and owner_same(run, p, a):
                chain.append(a)
                continue
            chains.append(chain)
        chain = [a]
    if chain:
        chains.append(chain)
    for c in chains:
        for n in range(2, 7):
            for i in range(0, len(c) - n + 1):
                w = c[i:i + n]
                key = tuple(text(a) for a in w)
                s = seqs[key]
                s["cycles"] += sum(prof.ins[a][2] for a in w)
                s["executions"] += prof.ins[w[0]][1]
                s["places"] += 1
                if len(s["at"]) < 5:
                    s["at"].append(hex6(w[0]))
    rows = sorted(({"instructions": list(k), "length": len(k), **v} for k, v in seqs.items()),
                  key=lambda r: (-r["cycles"], r["length"], r["instructions"]))
    shown = rows if top is None else rows[:top]
    if as_json:
        print(json.dumps({"kind": "hot-sequences", "version": JSON_VERSION, "run": run.name,
                          "by": "mnemonics" if mnemonics else "text", "total": prof.total, "sequences": shown,
                          "sequences_all": len(rows)}, indent=1))
        return 0
    print("%s: the instruction sequences (2 to 6, straight-line, from the debug file's assembly) costing the most"
          % run.name)
    for r in shown:
        print("%12s %5.1f%%  x%-8s %3d places  %s" % (_fmt(r["cycles"]), 100.0 * r["cycles"] / prof.total,
                                                     _fmt(r["executions"]), r["places"],
                                                     " / ".join(r["instructions"])))
    return 0


def owner_same(run, a, b):
    return run.owner.of(a) == run.owner.of(b)


# --- the command line ------------------------------------------------------------------------------------------


def main(argv=None):
    ap = argparse.ArgumentParser(prog="ooprof.py", description=__doc__.split("\n")[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    sub = ap.add_subparsers(dest="command", required=True)

    def common(p, files=True):
        p.add_argument("--top", type=int, default=TOP, help="rows of each table (default %d)" % TOP)
        p.add_argument("--all", action="store_true", help="every row")
        p.add_argument("--json", action="store_true", help="JSON for an agent (doc/guide/profile.md)")
        if files:
            p.add_argument("--prof", help="the profile, if not RUN.prof")
            p.add_argument("--dbg", help="ld65's --dbgfile, if not RUN.dbg")
            p.add_argument("--labels", help="ld65's -Ln file, if not RUN.lbl")
            p.add_argument("--map", help="ld65's -m map, if not RUN.map")
            p.add_argument("--os-labels", action="append", default=[], metavar="FILE",
                           help="another's ld65 -Ln labels, at their own addresses (OODOS's BOOT.lbl); repeatable")

    p = sub.add_parser("report", help="where the cycles go")
    p.add_argument("run")
    common(p)
    p = sub.add_parser("size", help="where the bytes go")
    p.add_argument("run")
    common(p)
    p = sub.add_parser("diff", help="two runs compared")
    p.add_argument("a")
    p.add_argument("b")
    common(p, files=False)
    p = sub.add_parser("hot-sequences", help="the costliest instruction sequences")
    p.add_argument("run")
    p.add_argument("--mnemonics", action="store_true", help="sequences by their mnemonics alone")
    common(p)
    args = ap.parse_args(argv)
    top = None if args.all else args.top
    try:
        if args.command == "diff":
            return diff(Run(args.a), Run(args.b), top, args.json)
        run = Run(args.run, args.prof, args.dbg, args.labels, args.map, need_profile=args.command != "size",
                  os_labels=args.os_labels)
        if args.command == "report":
            return report(run, top, args.json)
        if args.command == "size":
            return size(run, top, args.json)
        return hot_sequences(run, top, args.json, args.mnemonics)
    except InputError as e:
        print("ooprof: %s" % e, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
