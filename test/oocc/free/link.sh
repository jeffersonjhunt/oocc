#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc: the freestanding library's link check (plans/oodos-kernel-asks.md, ask 1). lib/native816-free-large.lib
# is for an image with no crt0, no system layer and no heap, so every symbol its modules import must be exported
# by one of them: the model's mark (free/model.s) among them. A module that reaches outside (a crt0 variable, the
# system layer, PDCLib's stdio or locale, malloc) fails here, by name, instead of being pulled in from elsewhere.
# And no module has static data (spec/abi-65816.md 9.7): a member with bytes in any segment but LIBCODE, its code,
# fails, by od65's segment sizes.
# And a program that calls a function the library leaves out (strtok, strerror, the _s functions but strnlen_s,
# cc65's extras: doc/oodos.md) fails to link against it alone.
#
# Usage: test/oocc/free/link.sh BINDIR [LIBRARY]     LIBRARY: default lib/native816-free-large.lib
set -e
[ $# -ge 1 ] && [ $# -le 2 ] || { echo "usage: $0 BINDIR [LIBRARY]" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../../.." && pwd)
LIB=${2:-$R/lib/native816-free-large.lib}
[ -f "$LIB" ] || { echo "no $LIB: build it with make -C libsrc native816" >&2; exit 2; }
LIB=$(cd "$(dirname "$LIB")" && pwd)/$(basename "$LIB")
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-free-link.XXXXXX")
trap 'rm -rf "$W"' EXIT
pass=0
fail=0
ok() { pass=$((pass + 1)); }
bad() { echo "FAIL: $*"; fail=$((fail + 1)); }

# The members, each one's imports and exports by od65
mkdir "$W/x"
(cd "$W/x" && "$BIN/ar65" x "$LIB" $("$BIN/ar65" t "$LIB"))
syms() { "$BIN/od65" "$1" "$2" | sed -n 's/^ *Name: *"\(.*\)"$/\1/p'; }
: >"$W/exports"
for o in "$W"/x/*.o; do
    syms --dump-exports "$o" >>"$W/exports"
done
sort -u "$W/exports" -o "$W/exports"
grep -qx __oocc_model_large "$W/exports" && ok || bad "nothing in the library exports __oocc_model_large"
for o in "$W"/x/*.o; do
    for s in $(syms --dump-imports "$o"); do
        if grep -qx "$s" "$W/exports"; then
            ok
        else
            bad "$(basename "$o") imports $s, which no module of the library exports"
        fi
    done
done
# Static data: no bytes in a segment other than LIBCODE
members=0
for o in "$W"/x/*.o; do
    members=$((members + 1))
    segs=$("$BIN/od65" --dump-segments "$o" | awk '
        /Name:/ { gsub(/"/, "", $2); name = $2 }
        /Size:/ && name != "" { if ($2 != 0 && name != "LIBCODE") printf " %s (%d bytes)", name, $2; name = "" }')
    if [ -z "$segs" ]; then
        ok
    else
        bad "$(basename "$o") has static data or code outside LIBCODE:$segs"
    fi
done
[ "$members" -eq "$(ls "$W"/x | wc -l)" ] && [ "$members" -gt 0 ] && ok || bad "no members examined"
echo "link: $members modules examined, $(wc -l <"$W/exports" | tr -d ' ') exports"

# A function left out: a program calling strtok links against the library alone only if strtok came from it
if [ -z "$2" ]; then
    printf '#include <string.h>\nchar s[] = "a b";\nint start (void) { return strtok (s, " ") != 0; }\n' >"$W/out.c"
    printf 'MEMORY { M: start = $010000, size = $10000, file = %%O; }\nSEGMENTS { CODE: load = M, type = ro; LIBCODE: load = M, type = ro; RODATA: load = M, type = ro; DATA: load = M, type = rw; BSS: load = M, type = bss; }\n' >"$W/out.cfg"
    "$BIN/cc65" --native816 --data-model large -O -I "$R/include/native816" -o "$W/out.s" "$W/out.c"
    "$BIN/ca65" -o "$W/out.o" "$W/out.s"
    if "$BIN/ld65" -C "$W/out.cfg" -o "$W/out.bin" "$W/out.o" "$LIB" >"$W/out.log" 2>&1; then
        bad "a call to strtok linked against the library alone"
    elif grep -q "_strtok" "$W/out.log"; then
        ok
    else
        bad "a call to strtok failed to link, but not for strtok"
        cat "$W/out.log"
    fi
fi

echo "link: $pass passed, $fail failed"
[ $fail -eq 0 ]
