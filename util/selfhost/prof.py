# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc on the OO-2, a study (plans/oocc-on-oo2.md): a profile from run816-profile.patch's samples
# (RUN816_PROFILE): each sample's PC to the nearest global label before it in ld65's -Ln file, and the share of
# samples each function has.
# Usage: python3 prof.py LABELS SAMPLES [N]
import sys, bisect, collections
labs = []
for l in open(sys.argv[1]):
    f = l.split()
    if len(f) >= 3 and f[0] == "al":
        labs.append((int(f[1], 16), f[2].lstrip(".")))
labs.sort(); addrs = [a for a, _ in labs]
h = collections.Counter(); tot = 0
for l in open(sys.argv[2]):
    pc, n = l.split(); pc = int(pc, 16); n = int(n); tot += n
    i = bisect.bisect_right(addrs, pc) - 1
    # skip local labels (cc65's Lxxxx and @): take the nearest global-looking one
    def local(n):
        return n.startswith("@") or (n.startswith("L") and len(n) == 5 and n[1:].isalnum())
    while i > 0 and local(labs[i][1]):
        i -= 1
    h[labs[i][1] if i >= 0 else "?"] += n
for k, v in h.most_common(int(sys.argv[3]) if len(sys.argv) > 3 else 25):
    print(f"{100*v/tot:5.1f}% {k}")
