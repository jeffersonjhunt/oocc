# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc on the OO-2 (plans/oocc-on-oo2.md, question 3): a host malloc trace (mtrace.c) as replay.c's input, for the
# OODOS heap's cycles on the 65816. Each request is scaled by K as heapsim.py scales it (0.48, the ratio of the
# 65816 ld65's bytes to the host's), at least 1 byte and at most 65,529 (malloc's largest under OODOS), and each
# live block gets a slot, a freed block's slot used again.
#
# Usage: python3 -I replay.py K TRACE OUT
# OUT: "RPLY", the slots and the records (little-endian 32 bits each), then 6-byte records: an op ('M' malloc,
# 'F' free, 'R' realloc), a 24-bit slot and a 16-bit size (0 for 'F').
import math, struct, sys

def main(k, trace, out):
    live = {}
    spare = []
    slots = 0
    recs = []
    def slot():
        nonlocal slots
        if spare:
            return spare.pop()
        slots += 1
        return slots - 1
    size = lambda s: min(65529, max(1, math.ceil(int(s) * k)))
    for line in open(trace):
        op, p, q, s = line.split()
        if op == "m":
            if p != "(nil)":
                n = live[p] = slot()
                recs.append((b"M", n, size(s)))
        elif op == "f":
            n = live.pop(p, None)
            if n is not None:
                recs.append((b"F", n, 0))
                spare.append(n)
        elif op == "r":
            if p == "(nil)":
                if q != "(nil)":
                    n = live[q] = slot()
                    recs.append((b"M", n, size(s)))
                continue
            n = live.pop(p, None)
            if n is None:
                continue
            if q == "(nil)":
                recs.append((b"F", n, 0))
                spare.append(n)
            else:
                live[q] = n
                recs.append((b"R", n, size(s)))
    with open(out, "wb") as f:
        f.write(b"RPLY" + struct.pack("<II", slots, len(recs)))
        for op, n, s in recs:
            f.write(op + struct.pack("<I", n)[:3] + struct.pack("<H", s))
    print(f"{trace}: {len(recs)} records, {slots} slots")

if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit("usage: python3 -I replay.py K TRACE OUT")
    main(float(sys.argv[1]), sys.argv[2], sys.argv[3])
