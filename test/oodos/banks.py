# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc: a .816 loaded as OODOS's loader would load it, at two placements, against ld65's own links of the same objects
# at the same addresses (test/oodos/ld65.sh; plans/o816-bank-relocs.md). The .816 has no relocation for a field the
# loader can't change: a 16-bit address into a bank-aligned segment. This shows that every field it leaves out is one
# the loader really can't change, and every one it keeps is right, wherever the loader may put the segments.
#
# The config is the .816's own, its output file in o816 format. For each placement it is linked again by ld65 as
# plain binary, each memory area at its placement's address and in a file of its own; the .816's segments are
# loaded at the same addresses, each its file bytes relocated by the .816's relocations (the format's chapter 6:
# high adds the base's high byte to a byte, bank its bank byte, long the base to 24 bits), and each must be the
# link's file byte for byte. The placements: each memory area in a bank of its own, the first in rising banks, a
# bank-aligned segment at its bank's start and a page-aligned one a page in; the second in falling banks, a
# page-aligned segment on the last page it may start on (where a high byte's carry shows).
#
# Usage: python3 -I banks.py LD65 CONFIG FILE.816 WORKDIR OBJECT|LIBRARY...
# Exit 0 if both placements agree; 1, with each difference, if not.
import re
import struct
import subprocess
import sys

BANK = 0x10000


def read816(path):
    d = open(path, "rb").read()
    hlen = struct.unpack_from("<H", d, 4)[0]
    n = d[11]
    nrel, roff = struct.unpack_from("<II", d, 20)
    segs = []
    for i in range(n):
        kind, _, align, _, msize, fsize, foff = struct.unpack_from("<BBBBIII", d, hlen + 16 * i)
        segs.append({"align": align, "msize": msize, "bytes": d[foff:foff + fsize]})
    relocs = [struct.unpack_from("<HBB", d, roff + 4 * j) for j in range(nrel)]
    return segs, [(s, o, kt >> 6, kt & 0x3F) for o, s, kt in relocs]


def load(segs, relocs, bases):
    """Each segment's file bytes as the loader leaves them, its segments at bases"""
    img = [bytearray(s["bytes"]) for s in segs]
    for s, o, k, t in relocs:
        b = bases[t]
        if k == 1:
            img[s][o] = (img[s][o] + (b >> 8)) & 0xFF
        elif k == 2:
            img[s][o] = (img[s][o] + (b >> 16)) & 0xFF
        elif k == 3:
            v = (int.from_bytes(img[s][o:o + 3], "little") + b) & 0xFFFFFF
            img[s][o:o + 3] = v.to_bytes(3, "little")
        else:
            sys.exit(f"banks: relocation kind {k}")
    return img


def variant(cfg, starts):
    """The config as plain binary: each area of the .816 at its start, in a file of its own"""
    text = "\n".join(line for line in cfg.splitlines() if not line.lstrip().startswith("#"))
    text = re.sub(r"\b(FILES|FORMATS)\s*\{[^}]*\}", "", text)

    def area(m):
        name = m.group(2)
        return f'{m.group(1)}{name}: start = ${starts[name]:06X},{m.group(4)}file = "%O.{name}";'
    text, n = re.subn(r"^(\s*)(\w+):\s*start\s*=\s*([^,]+),(.*)file\s*=\s*%O\s*;", area, text, flags=re.M)
    if n != len(starts):
        sys.exit(f"banks: {n} memory areas in the file, not {len(starts)}")
    return text


def main():
    ld65, cfgpath, path816, work = sys.argv[1:5]
    objs = sys.argv[5:]
    cfg = open(cfgpath).read()
    body = "\n".join(line for line in cfg.splitlines() if not line.lstrip().startswith("#"))
    areas = re.findall(r"^\s*(\w+):\s*start\s*=[^;]*file\s*=\s*%O\s*;", body, re.M)
    loads = dict(re.findall(r"^\s*(\w+):\s*load\s*=\s*(\w+)", body, re.M))
    segs, relocs = read816(path816)

    def link(starts, tag):
        open(f"{work}/{tag}.cfg", "w").write(variant(cfg, starts))
        r = subprocess.run([ld65, "-C", f"{work}/{tag}.cfg", "-o", f"{work}/{tag}", "-m", f"{work}/{tag}.map"] + objs,
                           capture_output=True, text=True)
        if r.returncode:
            sys.exit(f"banks: ld65 at {tag}: {r.stdout}{r.stderr}")
        used = set()
        m = open(f"{work}/{tag}.map").read()
        for name, size in re.findall(r"^(\w+)\s+[0-9A-F]{6}\s+[0-9A-F]{6}\s+([0-9A-F]{6})\s+[0-9A-F]{5}$",
                                     m.split("Segment list:")[1].split("\n\n")[0], re.M):
            if int(size, 16) and loads.get(name) in areas:
                used.add(loads[name])
        return [a for a in areas if a in used]

    # The .816's segments are the areas with bytes in memory, in order
    probe = link({a: (0x10 + 2 * i) * BANK for i, a in enumerate(areas)}, "probe")
    if len(probe) != len(segs):
        sys.exit(f"banks: {len(segs)} segments in {path816}, but {len(probe)} memory areas with bytes: {probe}")
    seg_of = {a: i for i, a in enumerate(probe)}

    def last(i):
        return (256 - (segs[i]["msize"] + 255) // 256) * 256

    placements = {
        "rising": {a: (0x20 + 2 * k) * BANK + (0 if a not in seg_of or segs[seg_of[a]]["align"] == 16 else 0x100)
                   for k, a in enumerate(areas)},
        "falling": {a: (0x7E - 3 * k) * BANK + (0 if a not in seg_of or segs[seg_of[a]]["align"] == 16
                                                else last(seg_of[a]))
                    for k, a in enumerate(areas)},
    }
    bad = []
    for tag, starts in placements.items():
        if link(starts, tag) != probe:
            bad.append(f"{tag}: the areas with bytes differ from the first link's")
            continue
        img = load(segs, relocs, [starts[a] for a in probe])
        for i, a in enumerate(probe):
            flat = open(f"{work}/{tag}.{a}", "rb").read()
            if flat != bytes(img[i]):
                diff = [o for o in range(min(len(flat), len(img[i]))) if flat[o] != img[i][o]]
                bad.append(f"{tag}: segment {i} ({a}, at ${starts[a]:06X}): {len(flat)} bytes linked, "
                           f"{len(img[i])} loaded; {len(diff)} differ, from offset "
                           + (f"${diff[0]:04X}" if diff else "-"))
    kinds = {k: sum(1 for r in relocs if r[2] == k) for k in (1, 2, 3)}
    for line in bad:
        print(f"banks: {path816}: {line}")
    if not bad:
        print(f"banks: {path816.split('/')[-1]}: {len(segs)} segments "
              f"({sum(1 for s in segs if s['align'] == 16)} bank-aligned), {len(relocs)} relocations "
              f"({kinds[1]} high, {kinds[2]} bank, {kinds[3]} long): both placements the links'")
    sys.exit(1 if bad else 0)


main()
