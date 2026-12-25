#!/usr/bin/env python3
"""Which kinds of things begin with which animation, and where they stand: from the levels' lists ($FE0000), the kinds' scripts ($FF0040:
command $FA = the first animation, $FF/$F7 = the type) as tools/objtypes.py reads them.
Usage: tools/anim_where.py [animation in hex ...]     without arguments: every kind; with: the kinds whose first animation is the nearest at or below it
An animation that is not a first one belongs probably to the kind with the nearest first animation below it: a guess, printed as such."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game
ROM = open(os.path.join(game.ROOT, "baserom/game.sfc"), "rb").read()
b = lambda a: ROM[a & 0x3FFFFF]
w = lambda a: b(a) | b(a + 1) << 8
LENGTH = {0xFF: 3, 0xFE: 3, 0xFD: 3, 0xFC: 3, 0xFB: 3, 0xFA: 3, 0xF9: 3, 0xF8: 9, 0xF7: 6, 0xF6: 3, 0xF5: 1, 0xF4: 12, 0xF3: 3, 0xF2: 3, 0xF1: 4}
def read(script, depth=0):
    """-> (types, first animations) of a kind's script"""
    types, anims, a = set(), set(), 0xFF0000 | script
    for _ in range(200):
        c = b(a)
        if c in (0xEF, 0xF0) or depth > 6: break
        if c in (0xFF, 0xF7): types.add(w(a + 1))
        if c == 0xFA: anims.add(w(a + 1))
        for s in ([w(a + 1)] if c == 0xF9 else [w(a + 5), w(a + 7)] if c == 0xF8 else []):
            t, n = read(s, depth + 1); types |= t; anims |= n
        a += LENGTH.get(c, 3)
    return types, anims
def kinds():
    """-> {kind: (types, animations, {level: [(index, x, y), ...]})}"""
    starts = sorted({w(0xFE0000 + 2 * l) for l in range(256)}); out = {}
    for level in range(161):
        a = w(0xFE0000 + 2 * level); end = next((s for s in starts if s > a), a)
        for i, e in enumerate(range(a, end - 7, 8)):
            k = w(0xFE0000 + e + 6)
            if k not in out: out[k] = (*read(w(0xFF0040 + k)), {})
            out[k][2].setdefault(level, []).append((i, w(0xFE0000 + e + 2), w(0xFE0000 + e + 4)))
    return out
def owners(animation, all_kinds):
    """the kinds whose first animation is the nearest at or below `animation`"""
    firsts = sorted({n for t, an, l in all_kinds.values() for n in an})
    below = [n for n in firsts if n <= animation]
    if not below: return None, []
    return below[-1], [k for k, (t, an, l) in all_kinds.items() if below[-1] in an]
if __name__ == "__main__":
    K = kinds()
    def line(k):
        t, an, l = K[k]
        return "kind %04X types %s first animations %s levels %s" % (k, " ".join("%03X" % x for x in sorted(t)), " ".join("%X" % x for x in sorted(an)),
                                                                      " ".join("%d(%d)" % (lv, len(p)) for lv, p in sorted(l.items(), key=lambda x: -len(x[1]))[:10]))
    if len(sys.argv) < 2:
        for k in sorted(K): print(line(k))
    for arg in sys.argv[1:]:
        first, ks = owners(int(arg, 16), K)
        print("animation %s: probably of the kinds that begin with %s" % (arg, "%X" % first if first is not None else "none"))
        for k in ks: print("  " + line(k))
