#!/usr/bin/env python3
"""Which level has which object type, from the ROM: the levels' lists ($FE0000), the kinds' scripts ($FF0040, docs/objects.md) and the type table ($BB8084).
Usage: tools/objtypes.py [bank or address range, e.g. B6 or B68000-B68FFF] [--level N]
A type without levels is made in play only (Spawn by number) or not at all. Scripts are followed as docs/objects.md describes them."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game
ROM = open(os.path.join(game.ROOT, "baserom/game.sfc"), "rb").read()
b = lambda a: ROM[a & 0x3FFFFF]
w = lambda a: b(a) | b(a + 1) << 8
LENGTH = {0xFF: 3, 0xFE: 3, 0xFD: 3, 0xFC: 3, 0xFB: 3, 0xFA: 3, 0xF9: 3, 0xF8: 9, 0xF7: 6, 0xF6: 3, 0xF5: 1, 0xF4: 12, 0xF3: 3, 0xF2: 3, 0xF1: 4}
def types_of(script, depth=0):
    found, a = set(), 0xFF0000 | script
    for _ in range(200):
        c = b(a)
        if c in (0xEF, 0xF0) or depth > 6: return found
        if c in (0xFF, 0xF7): found.add(w(a + 1))
        if c == 0xF9: found |= types_of(w(a + 1), depth + 1)
        if c == 0xF8: found |= types_of(w(a + 5), depth + 1) | types_of(w(a + 7), depth + 1)
        a += LENGTH.get(c, 3)
    return found | {-1}                             # no end found: not a script
def main():
    args = sys.argv[1:]; only = None
    if "--level" in args: i = args.index("--level"); only = int(args[i + 1]); del args[i:i + 2]
    lo, hi = 0, 0xFFFFFF
    if args:
        p = args[0].split("-"); lo = int(p[0].ljust(6, "0"), 16); hi = int(p[1], 16) if len(p) > 1 else (lo | 0xFFFF if len(p[0]) == 2 else lo)
    starts = sorted({w(0xFE0000 + 2 * l) for l in range(256)})
    where, bad = {}, 0
    for level in range(161):
        if only is not None and level != only: continue
        a = w(0xFE0000 + 2 * level); end = next((s for s in starts if s > a), a)
        for e in range(a, end - 7, 8):
            for t in types_of(w(0xFF0040 + w(0xFE0000 + e + 6))):
                if t < 0 or t % 4 or t >= 312 * 4: bad += 1
                else: where.setdefault(t, {}); where[t][level] = where[t].get(level, 0) + 1
    shown = 0
    for t in range(0, 312 * 4, 4):
        at = b(0xBB8086 + t) << 16 | (w(0xBB8084 + t) + 1 & 0xFFFF)
        if not lo <= at <= hi or (only is not None and t not in where): continue
        shown += 1
        print("%03X $%06X %s" % (t, at, " ".join("%d(%d)" % x for x in sorted(where.get(t, {}).items(), key=lambda x: -x[1])[:12]) or "-"))
    print("%d types; %d of all 312 are in a level's list; entries that did not read as a script: %d" % (shown, len(where), bad))
main()
