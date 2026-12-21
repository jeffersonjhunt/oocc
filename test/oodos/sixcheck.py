#!/usr/bin/env python3
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
"""oocc issue 143: <sixel.h>'s images, checked against what SIXEL.816 (test/oodos/sixel.c) meant to draw.

    sixcheck.py decode SIX IDX     SIX, a sixel string sixel_write wrote, decoded by /usr/bin/sixel2png (a standard
                                   decoder), must give every pixel IDX's colour as sixel carries it
    sixcheck.py layer L1 IDX       the screen's layer 1 (oodosrun -L) must show IDX's image at its top left, each
                                   pixel its colour as OODOS takes it

IDX is the image as the program held it: "IDX1", the width, height and colours (16 bits each, low byte first), the
palette (3 bytes a colour, RGB) and the pixels (a byte each, row by row). Pixels are compared, never the files' bytes.

A sixel colour is a percent (sixel_write: (v x 100 + 127) / 255). What a decoder makes of a percent is its own, so
`decode` first asks sixel2png: a string of its own with every percent in each of red, green and blue, decoded, gives
the decoder's value for each, and a pixel must be exactly that. OODOS takes a percent p to 4 bits as (p x 15 + 50) /
100 (the OODOS 2.x Programmer's Guide, "Sixel images": 4 bits each), and layer 1 is RGB444, $0RGB, bit 15 a
transparent pixel. Exit 0 if every pixel is right; 1 with the first wrong ones if not; 2 for a bad argument.
"""

import os
import struct
import subprocess
import sys
import tempfile
import zlib

SIXEL2PNG = "/usr/bin/sixel2png"


def pct(v):
    return (v * 100 + 127) // 255


def read_idx(path):
    with open(path, "rb") as f:
        b = f.read()
    if b[:4] != b"IDX1":
        raise SystemExit("sixcheck: %s isn't an IDX1 file" % path)
    w, h, n = struct.unpack_from("<HHH", b, 4)
    pal = [tuple(b[10 + 3 * i:13 + 3 * i]) for i in range(n)]
    px = b[10 + 3 * n:]
    if len(px) != w * h:
        raise SystemExit("sixcheck: %s has %d pixels, not %d x %d" % (path, len(px), w, h))
    return w, h, pal, px


def read_png(path):
    """(width, height, rows of (r, g, b) tuples): 8-bit RGB, RGBA or grey, or a palette of 1-8 bits"""
    with open(path, "rb") as f:
        b = f.read()
    if b[:8] != b"\x89PNG\r\n\x1a\n":
        raise SystemExit("sixcheck: %s isn't a PNG" % path)
    at, idat, plte = 8, b"", []
    while at < len(b):
        n, kind = struct.unpack_from(">I4s", b, at)
        data = b[at + 8:at + 8 + n]
        at += 12 + n
        if kind == b"IHDR":
            w, h, depth, ctype, _, _, interlace = struct.unpack(">IIBBBBB", data)
        elif kind == b"PLTE":
            plte = [tuple(data[i:i + 3]) for i in range(0, len(data), 3)]
        elif kind == b"IDAT":
            idat += data
    if interlace:
        raise SystemExit("sixcheck: an interlaced PNG")
    chans = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]
    bits = depth * chans
    stride = (w * bits + 7) // 8
    bpp = max(1, bits // 8)
    raw = zlib.decompress(idat)
    rows, prev, at = [], bytearray(stride), 0
    for _ in range(h):
        ft, line = raw[at], bytearray(raw[at + 1:at + 1 + stride])
        at += 1 + stride
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            up = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if ft == 1:
                line[i] = (line[i] + a) & 255
            elif ft == 2:
                line[i] = (line[i] + up) & 255
            elif ft == 3:
                line[i] = (line[i] + (a + up) // 2) & 255
            elif ft == 4:
                p = a + up - c
                pa, pb, pc = abs(p - a), abs(p - up), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else up if pb <= pc else c)) & 255
        prev = line
        if ctype == 3:
            vals = [(line[(x * depth) // 8] >> (8 - depth - (x * depth) % 8)) & ((1 << depth) - 1) for x in range(w)]
            rows.append([plte[v] for v in vals])
        elif depth != 8:
            raise SystemExit("sixcheck: a PNG of %d bits a channel" % depth)
        elif ctype == 0 or ctype == 4:
            rows.append([(line[x * chans],) * 3 for x in range(w)])
        else:
            rows.append([tuple(line[x * chans:x * chans + 3]) for x in range(w)])
    return w, h, rows


def decode(six, tmp):
    png = os.path.join(tmp, os.path.basename(six) + ".png")
    r = subprocess.run([SIXEL2PNG, "-i", six, "-o", png], capture_output=True)
    if r.returncode != 0 or not os.path.exists(png):
        raise SystemExit("sixcheck: sixel2png failed on %s: %s" % (six, r.stderr.decode(errors="replace").strip()))
    return read_png(png)


def calibrate(tmp):
    """The decoder's value for each percent, red, green and blue: a 101 x 1 image of the decoder's own, pixel p of
    colour p, with red p, green (p + 34) % 101 and blue (p + 67) % 101, so each channel has every percent"""
    s = '\x1bP0;1q"1;1;101;1'
    for p in range(101):
        s += "#%d;2;%d;%d;%d" % (p, p, (p + 34) % 101, (p + 67) % 101)
    for p in range(101):
        s += ("$" if p else "") + "#%d" % p + ("!%d?" % p if p else "") + "@"
    s += "\x1b\\"
    path = os.path.join(tmp, "calib.six")
    with open(path, "w") as f:
        f.write(s)
    w, h, rows = decode(path, tmp)
    if w < 101 or h < 1:
        raise SystemExit("sixcheck: the decoder gave %d x %d for its 101 x 1 calibration" % (w, h))
    d = [[None] * 101 for _ in range(3)]
    for p in range(101):
        r, g, b = rows[0][p]
        d[0][p] = r
        d[1][(p + 34) % 101] = g
        d[2][(p + 67) % 101] = b
    return d


def check(name, w, h, got, want, limit=8):
    """got(x, y) and want(x, y) for every pixel: the wrong ones, the first few printed"""
    bad = 0
    for y in range(h):
        for x in range(w):
            g, e = got(x, y), want(x, y)
            if g != e:
                if bad < limit:
                    print("%s: pixel (%d, %d) is %s, not %s" % (name, x, y, g, e))
                bad += 1
    return bad


def main():
    if len(sys.argv) != 4 or sys.argv[1] not in ("decode", "layer"):
        print(__doc__.split("\n\n")[1], file=sys.stderr)
        return 2
    mode, src, idx = sys.argv[1:]
    w, h, pal, px = read_idx(idx)
    name = os.path.basename(src)
    with tempfile.TemporaryDirectory() as tmp:
        if mode == "decode":
            if not os.access(SIXEL2PNG, os.X_OK):
                print("sixcheck: no %s (libsixel-bin)" % SIXEL2PNG)
                return 1
            d = calibrate(tmp)
            col = [tuple(d[c][pct(v[c])] for c in range(3)) for v in pal]
            dw, dh, rows = decode(src, tmp)
            if (dw, dh) != (w, h):
                print("%s: decoded %d x %d, not %d x %d" % (name, dw, dh, w, h))
                return 1
            bad = check(name, w, h, lambda x, y: rows[y][x], lambda x, y: col[px[y * w + x]])
            exact = sum(1 for i, v in enumerate(pal) if col[i] == v)
            print("%s: %d x %d, %d colours (%d of them exactly as given), %d pixels wrong" %
                  (name, w, h, len(pal), exact, bad))
        else:
            with open(src, "rb") as f:
                b = f.read()
            head, _, body = b.partition(b"\n")
            t = head.split()
            if len(t) != 3 or t[0] != b"L1":
                print("sixcheck: %s isn't oodosrun -L's dump" % src)
                return 1
            lw, lh = int(t[1]), int(t[2])
            if lw < w or lh < h or len(body) != lw * lh * 2:
                print("%s: layer 1 is %d x %d (%d bytes), too small for %d x %d" % (name, lw, lh, len(body), w, h))
                return 1
            q = lambda v: (pct(v) * 15 + 50) // 100
            col = [q(v[0]) << 8 | q(v[1]) << 4 | q(v[2]) for v in pal]
            got = lambda x, y: "$%04X" % struct.unpack_from("<H", body, (y * lw + x) * 2)[0]
            bad = check(name, w, h, got, lambda x, y: "$%04X" % col[px[y * w + x]])
            print("%s: layer 1 at the top left, %d x %d, %d colours, %d pixels wrong" % (name, w, h, len(pal), bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
