# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
"""Are two ca65 objects the same, byte for byte, but for when each was assembled? (test/oodos/asm.sh)

    sameobj.py A B

ca65 writes the time it ran into an object's options (OPT_DATETIME, a variable-length number), so an object made on
the OO-2 can't match the host's there. Each object's options are read from its header (the options' offset, at byte
8), the time's bytes found, and the two files compared with those bytes left out: they must be the same length and
at the same place, and every other byte the same. Exit 0 if so, 1 if not (and why on stdout), 2 if a file isn't an
object.
"""
import struct
import sys

MAGIC = 0x616E7A55
OPT_DATETIME = 0x40


def varint(b, i):
    """The number at b[i] (7 bits a byte, low first, the top bit set while more follow), and the index after it."""
    v = s = 0
    while True:
        c = b[i]
        i += 1
        v |= (c & 0x7F) << s
        s += 7
        if not c & 0x80:
            return v, i


def time_span(b):
    """(start, end) of the OPT_DATETIME value's bytes, or None if there is none."""
    magic, = struct.unpack_from("<I", b, 0)
    if magic != MAGIC:
        raise ValueError("not a ca65 object")
    offs, = struct.unpack_from("<I", b, 8)
    count, i = varint(b, offs)
    for _ in range(count):
        kind = b[i]
        start = i + 1
        _, i = varint(b, start)
        if kind == OPT_DATETIME:
            return start, i
    return None


def main():
    if len(sys.argv) != 3:
        print("usage: sameobj.py A B", file=sys.stderr)
        return 2
    a, b = (open(p, "rb").read() for p in sys.argv[1:])
    try:
        sa, sb = time_span(a), time_span(b)
    except (ValueError, IndexError, struct.error) as e:
        print(f"not an object: {e}")
        return 2
    if sa != sb:
        print(f"the assembly time's bytes differ in place or length: {sa}, {sb}")
        return 1
    if sa:
        a = a[:sa[0]] + a[sa[1]:]
        b = b[:sb[0]] + b[sb[1]:]
    if a != b:
        n = next((k for k, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
        print(f"they differ at byte {n} (the time left out), lengths {len(a)} and {len(b)}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
