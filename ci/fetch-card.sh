#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# The published OODOS card test/oodos/card.pin names (C6(a), plans/c6-oodos-programs.md): fetched once from the
# assets bucket over HTTPS, its gzip checked against the pin's sha256, unpacked and cached under $OOCC_CACHE
# (default ~/.cache/oocc), as ci/fetch-pin.sh caches the pinned repositories; prints the card image's path.
#
# Usage: ci/fetch-card.sh
#   OOCC_ASSETS_URL  where the bucket is served (default https://assets.oneoffendeavors.com)
set -e
HERE=$(cd "$(dirname "$0")/.." && pwd)
read -r KEY SUM < "$HERE/test/oodos/card.pin"
case "$KEY" in *.img.gz) ;; *) echo "fetch-card.sh: $KEY isn't a .img.gz" >&2; exit 2 ;; esac
case "$SUM" in *[!0-9a-f]*|'') echo "fetch-card.sh: a bad sha256 in card.pin" >&2; exit 2 ;; esac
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
        echo "fetch-card.sh: $KEY's sha256 is $GOT, not card.pin's $SUM" >&2
        rm -rf "$DIR"
        exit 1
    fi
    gunzip -c "$DIR/card.gz" > "$IMG"
    touch "$DIR/.oocc-fetched"
fi
echo "$IMG"
