# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc C6(a): two .816 files compared field by field, by the pinned mk816.py's reader (test/oodos/ld65.sh):
# the header (a stack of 0 as 4096, a direct page of 0 as 256), each segment's kind, alignment, sizes and bytes,
# and the relocations as a set (their order may differ). The first file's data segment may be a byte bigger, its
# pad (src/ld65/o816.c) when the second's is whole pages. Exit 0 if they agree; 1, with each difference, if not.
#
# Usage: python3 -I cmp816.py MK816_DIR A.816 B.816
import sys

sys.path.insert(0, sys.argv[1])
import mk816  # noqa: E402


def norm(path):
    data = open(path, "rb").read()
    hdr, segs, relocs = mk816.read816(data)
    hdr = dict(hdr, stack=hdr["stack"] or 4096, dp=hdr["dp"] or 256)
    segs = [dict(s, bytes=data[s["foff"]:s["foff"] + s["fsize"]]) for s in segs]
    for s in segs:
        del s["foff"]
    return hdr, segs, sorted(relocs)


a, b = norm(sys.argv[2]), norm(sys.argv[3])
bad = []
for k in sorted(set(a[0]) | set(b[0])):
    if a[0].get(k) != b[0].get(k):
        bad.append(f"header {k}: {a[0].get(k)} against {b[0].get(k)}")
if len(a[1]) != len(b[1]):
    bad.append(f"{len(a[1])} segments against {len(b[1])}")
for i, (x, y) in enumerate(zip(a[1], b[1])):
    # ld65 gives a data segment of whole pages a byte more (src/ld65/o816.c, spec/abi-65816.md 9.3); mk816.py doesn't
    if x["kind"] in ("data", "bss") and y["msize"] % 256 == 0 and x["msize"] == y["msize"] + 1:
        y = dict(y, msize=x["msize"])
    for k in x:
        if x[k] != y[k]:
            bad.append(f"segment {i} {k} differs")
if a[2] != b[2]:
    only_a = sorted(set(a[2]) - set(b[2]))[:5]
    only_b = sorted(set(b[2]) - set(a[2]))[:5]
    bad.append(f"relocations: {len(a[2])} against {len(b[2])}; only the first's {only_a}; only the second's {only_b}")
for line in bad:
    print(f"cmp816: {sys.argv[2]} and {sys.argv[3]}: {line}")
sys.exit(1 if bad else 0)
