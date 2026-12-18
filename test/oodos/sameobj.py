# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
"""Are two ca65 objects the same, byte for byte, but for the times recorded in them? (test/oodos/asm.sh)

    sameobj.py A B

ca65 writes the time it ran into an object's options (OPT_DATETIME, a variable-length number), and each source
file's last-changed time into its file table (32 bits a file), so an object made on the OO-2 can't match the host's
there. The file table's times are left out as the assembly time is. Each object's options are read from its header (the options' offset, at byte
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


def file_time_spans(b):
    """(start, end) of each source file's recorded time in the file table (its offset at byte 16)."""
    offs, = struct.unpack_from("<I", b, 16)
    count, i = varint(b, offs)
    spans = []
    for _ in range(count):
        _, i = varint(b, i)          # the name, an index into the string pool
        spans.append((i, i + 4))     # the time, 32 bits
        _, i = varint(b, i + 4)      # the size
    return spans


def without(b, spans):
    for start, end in sorted(spans, reverse=True):
        b = b[:start] + b[end:]
    return b


def main():
    if len(sys.argv) != 3:
        print("usage: sameobj.py A B", file=sys.stderr)
        return 2
    a, b = (open(p, "rb").read() for p in sys.argv[1:])
    try:
        sa, sb = time_span(a), time_span(b)
        fa, fb = file_time_spans(a), file_time_spans(b)
    except (ValueError, IndexError, struct.error) as e:
        print(f"not an object: {e}")
        return 2
    if sa != sb:
        print(f"the assembly time's bytes differ in place or length: {sa}, {sb}")
        return 1
    if fa != fb:
        print("the source files' times differ in place")
        return 1
    a = without(a, fa + ([sa] if sa else []))
    b = without(b, fb + ([sb] if sb else []))
    if a != b:
        n = next((k for k, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
        print(f"they differ at byte {n} (the times left out), lengths {len(a)} and {len(b)}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
