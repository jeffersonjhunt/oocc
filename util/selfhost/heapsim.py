# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc on the OO-2, a study (plans/oocc-on-oo2.md): replay a host malloc trace (mtrace.c) through a model of
# OOCLib's OODOS heap (libsrc/oodos/heap.c), and count the steps its walks take.
# Usage: python3 heapsim.py K TRACE...    K scales a host request's bytes to the 65816's (0.48 measured, from ld65)
import sys, math
ARENA = 4096; HDR = 2; MINB = 6; AHDR = 12; AMAX = ARENA - AHDR - 2
def need(s):
    n = (s + HDR + 1) & ~1
    n = max(n, MINB)
    return n if n <= AMAX else 0
class Arena:
    __slots__ = ("free", "base")
    def __init__(s, base): s.base = base; s.free = [[base + AHDR, ARENA - AHDR]]   # [addr, size], address order
def run(path, K):
    arenas = []; owner = {}; size = {}; nextbase = 0
    st = dict(malloc=0, free=0, realloc=0, arena_visits=0, list_steps=0, arenaof_visits=0, own=0, moved=0)
    def carve(A, n):
        for i, b in enumerate(A.free):
            st["list_steps"] += 1
            if b[1] >= n:
                a = b[0]
                if b[1] - n >= MINB: b[0] += n; b[1] -= n
                else: n = b[1]; del A.free[i]
                return a, n
        return None
    def malloc(s):
        nonlocal nextbase
        st["malloc"] += 1
        n = need(s)
        if n == 0: st["own"] += 1; return ("own", s)
        for idx, A in enumerate(arenas):
            st["arena_visits"] += 1
            r = carve(A, n)
            if r: return (idx, r[0], r[1])
        st["arena_visits"] += len(arenas)       # NewArena walks to the list's end
        arenas.append(Arena(nextbase)); nextbase += ARENA
        r = carve(arenas[-1], n); return (len(arenas) - 1, r[0], r[1])
    def free(h):
        st["free"] += 1
        if h[0] == "own": return
        idx, a, n = h
        st["arenaof_visits"] += idx + 1
        F = arenas[idx].free
        i = 0
        while i < len(F) and F[i][0] < a: i += 1; st["list_steps"] += 1
        F.insert(i, [a, n])
        if i + 1 < len(F) and F[i][0] + F[i][1] == F[i+1][0]: F[i][1] += F[i+1][1]; del F[i+1]
        if i > 0 and F[i-1][0] + F[i-1][1] == F[i][0]: F[i-1][1] += F[i][1]; del F[i]
    live = {}
    sc = lambda s: max(1, math.ceil(int(s) * K))
    for line in open(path):
        op, p, q, s = line.split()
        if op == "m":
            if p != "(nil)": live[p] = malloc(sc(s))
        elif op == "f":
            h = live.pop(p, None)
            if h: free(h)
        elif op == "r":
            st["realloc"] += 1
            if p == "(nil)":
                if q != "(nil)": live[q] = malloc(sc(s))
                continue
            h = live.pop(p, None)
            if h is None: continue
            if h[0] != "own": st["arenaof_visits"] += h[0] + 1
            # model: grow in place is rare for growing collections; count it as a move
            st["moved"] += 1
            nh = malloc(sc(s)); free(h); live[q] = nh
    st["arenas"] = len(arenas); st["heap_bytes"] = len(arenas) * ARENA
    # cycle model: a Carve call 90 cycles, a free-list step 40, an ArenaOf step 45, a call's own work 300
    cyc = (st["arena_visits"] * 90 + st["list_steps"] * 40 + st["arenaof_visits"] * 45
           + (st["malloc"] + st["free"]) * 300)
    st["model_cycles"] = cyc
    return st
if __name__ == "__main__":
    K = float(sys.argv[1])
    for p in sys.argv[2:]:
        print(p, run(p, K))
