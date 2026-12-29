#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# The published OODOS card test/oodos/card.pin names (C6(a), plans/c6-oodos-programs.md): fetched once from the
# assets bucket over HTTPS, its gzip checked against the pin's first sha256 and the image unpacked from it against
# its second, and cached under $OOCC_CACHE (default ~/.cache/oocc), as ci/fetch-pin.sh caches the pinned
# repositories; prints the card image's path. card.pin is one line: the card's key in the bucket, the two sha256s
# and the ooe-6502 kit the card goes with (the card's latest.json says them: its url, gzipSha256, imageSha256 and kit).
#
# Usage: ci/fetch-card.sh [--pin NAME] [--kit | --labels]
#        ci/fetch-card.sh          the card image's path
#        ci/fetch-card.sh --kit    the kit's name (oo2/0.12): its folder in ooe-6502 at util/run816/ooe-6502.pin
#        ci/fetch-card.sh --labels the card's OODOS's BOOT.lbl (ld65 -Ln), for oodosrun -p (oocc issue 52)
#   --pin NAME   the card test/oodos/NAME names, in card.pin's form, in place of card.pin's (oocc issue 140:
#                ooap-card.pin, test/oodos/ooap.sh's card). --labels takes it only if test/oodos/BASE-src.pin names
#                its commit, BASE being NAME without .pin (oocc#254: threads-card-src.pin, threads-card.pin's)
#   OOCC_ASSETS_URL  where the bucket is served (default https://assets.oneoffendeavors.com)
#   OODOS_URL        where --labels clones oodos from (default: origin's URL with oocc replaced by oodos)
#
# --labels: the card's labels aren't published with it, so its kernel is built again: oodos at the commit
# test/oodos/card-src.pin names (the card's release; with --pin, its own -src.pin), checked out once under $OOCC_CACHE and only read, its
# oodos2/kernel made with this tree's ca65 and ld65 (bin/: make bin first). The BOOT.BIN made must be the card's,
# byte for byte, or the labels aren't the card's and none is given. Kept beside the card once made.
set -e
HERE=$(cd "$(dirname "$0")/.." && pwd)
PINF=card.pin
SRCF=card-src.pin
if [ "${1:-}" = --pin ]; then
    case "${2:-}" in *.pin) ;; *) echo "fetch-card.sh: --pin takes a pin file's name in test/oodos" >&2; exit 2 ;; esac
    case "$2" in */*) echo "fetch-card.sh: --pin takes a name, not a path" >&2; exit 2 ;; esac
    PINF=$2
    SRCF=${2%.pin}-src.pin
    shift 2
    [ "${1:-}" != --labels ] || [ -f "$HERE/test/oodos/$SRCF" ] ||
        { echo "fetch-card.sh: --labels: no test/oodos/$SRCF for $PINF's card" >&2; exit 2; }
fi
[ -f "$HERE/test/oodos/$PINF" ] || { echo "fetch-card.sh: no test/oodos/$PINF" >&2; exit 2; }
read -r KEY SUM ISUM KIT < "$HERE/test/oodos/$PINF"
case "$KEY" in *.img.gz) ;; *) echo "fetch-card.sh: $KEY isn't a .img.gz" >&2; exit 2 ;; esac
case "$SUM" in *[!0-9a-f]*|'') echo "fetch-card.sh: a bad sha256 in $PINF" >&2; exit 2 ;; esac
case "$ISUM" in *[!0-9a-f]*|'') echo "fetch-card.sh: a bad image sha256 in $PINF" >&2; exit 2 ;; esac
case "$KIT" in oo2/*) ;; *) echo "fetch-card.sh: $PINF names no oo2 kit" >&2; exit 2 ;; esac
if [ "${1:-}" = --kit ]; then
    echo "$KIT"
    exit 0
fi
CACHE=${OOCC_CACHE:-$HOME/.cache/oocc}
DIR=$CACHE/card-$SUM
IMG=$DIR/$(basename "$KEY" .gz)
if [ ! -f "$DIR/.oocc-fetched" ]; then
    URL=${OOCC_ASSETS_URL:-https://assets.oneoffendeavors.com}/$KEY
    rm -rf "$DIR"
    mkdir -p "$DIR"
    echo "fetch-card.sh: $URL" >&2
    curl -fsS -o "$DIR/card.gz" "$URL" >&2 || { echo "fetch-card.sh: can't fetch $URL" >&2; exit 1; }
    GOT=$(sha256sum "$DIR/card.gz" | cut -d' ' -f1)
    if [ "$GOT" != "$SUM" ]; then
        echo "fetch-card.sh: $KEY's sha256 is $GOT, not $PINF's $SUM" >&2
        rm -rf "$DIR"
        exit 1
    fi
    gunzip -c "$DIR/card.gz" > "$IMG"
    GOT=$(sha256sum "$IMG" | cut -d' ' -f1)
    if [ "$GOT" != "$ISUM" ]; then
        echo "fetch-card.sh: $KEY's image's sha256 is $GOT, not $PINF's $ISUM" >&2
        rm -rf "$DIR"
        exit 1
    fi
    touch "$DIR/.oocc-fetched"
fi
if [ "${1:-}" = --labels ]; then
    LBL=$DIR/kernel/BOOT.lbl
    if [ ! -f "$DIR/kernel/.oocc-checked" ]; then
        read -r COMMIT _ < "$HERE/test/oodos/$SRCF"
        case "$COMMIT" in *[!0-9a-f]*|'') echo "fetch-card.sh: a bad commit in $SRCF" >&2; exit 2 ;; esac
        [ -x "$HERE/bin/ca65" ] && [ -x "$HERE/bin/ld65" ] || { echo "fetch-card.sh: no bin/ca65: make bin" >&2; exit 2; }
        SRC=$CACHE/oodos-$COMMIT
        if [ ! -f "$SRC/.oocc-fetched" ]; then
            URL=${OODOS_URL:-}
            if [ -z "$URL" ]; then
                O=$(git -C "$HERE" remote get-url origin 2>/dev/null) || { echo "fetch-card.sh: no origin: set OODOS_URL" >&2; exit 1; }
                URL=$(echo "$O" | sed "s#/oocc\(\.git\)*\$#/oodos.git#")
            fi
            rm -rf "$SRC"
            echo "fetch-card.sh: oodos $COMMIT from $URL" >&2
            git clone -q --no-checkout "$URL" "$SRC" >&2
            git -C "$SRC" checkout -q "$COMMIT" >&2
            touch "$SRC/.oocc-fetched"
        fi
        rm -rf "$DIR/kernel"
        make -s -C "$SRC/oodos2/kernel" OOCC="$HERE" BUILD="$DIR/kernel" >"$DIR/kernel.log" 2>&1 ||
            { cat "$DIR/kernel.log" >&2; echo "fetch-card.sh: the card's kernel didn't build" >&2; exit 1; }
        # The card's BOOT.BIN, from its FAT16 root (a superfloppy: no partition table), against the one made
        python3 -I -c '
import struct, sys
d = open(sys.argv[1], "rb").read()
bps, spc, rsvd, nfat, roots = struct.unpack_from("<HBHBH", d, 11)
fat = rsvd * bps
root = fat + nfat * struct.unpack_from("<H", d, 22)[0] * bps
data = root + (roots * 32 + bps - 1) // bps * bps
cs = spc * bps
for e in range(root, root + roots * 32, 32):
    if d[e:e + 11] == b"BOOT    BIN":
        size, c, out = struct.unpack_from("<I", d, e + 28)[0], struct.unpack_from("<H", d, e + 26)[0], b""
        while len(out) < size and 2 <= c < 0xFFF0:
            out += d[data + (c - 2) * cs:data + (c - 1) * cs]
            c = struct.unpack_from("<H", d, fat + 2 * c)[0]
        sys.exit(0 if out[:size] == open(sys.argv[2], "rb").read() else 1)
sys.exit(1)
' "$IMG" "$DIR/kernel/BOOT.BIN" ||
            { echo "fetch-card.sh: the kernel built at $COMMIT isn't the card's BOOT.BIN: no labels" >&2; exit 1; }
        touch "$DIR/kernel/.oocc-checked"
    fi
    echo "$LBL"
    exit 0
fi
echo "$IMG"
