#!/usr/bin/env python3
"""How much of the game's code is in C: instructions and bytes of the routines in build/good (published), by area and by bank.

  tools/progress.py [--tree] [--banks]        --tree: also what lies in c/ and is not published

A routine's own instructions are those tools/ccheck.py counts: from the NATIVE address along branches and jumps; here also into calls of code that is neither a NATIVE
routine nor named with its address elsewhere in the C as code of the original's that is still called. The whole is every instruction of the disassembly (build/disasm.json), also those never seen running, so 100 % may not be reachable:
some code is probably never used. In C is not the same as checked: docs/acceptance.md. C at a place
without a label is never called by the translated code: the last line names such routines."""
import argparse, collections, fnmatch, glob, json, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game
import ccheck
ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
ap.add_argument("--tree", action="store_true"); ap.add_argument("--banks", action="store_true"); a = ap.parse_args()
os.chdir(game.ROOT)
dis = json.load(open("build/disasm.json")); size = {o: s for o, s, *_ in dis["insns"]}
named = {int(k) & 0x3FFFFF for k in dis["labels"]}
areas = [(f[0], f[1:]) for l in open("cfg/owners.txt") for f in [l.split("#")[0].split()] if f and f[0] not in ("all", "lead")]
def entries(root):
    r = collections.defaultdict(list)
    for p in sorted(glob.glob(os.path.join(root, "c/*.c"))):
        area = next((n for n, pats in areas if any(fnmatch.fnmatch("c/" + os.path.basename(p), q) for q in pats)), "?")
        r[area] += [int(x, 16) for x in re.findall(r"^NATIVE\(0x(\w+),", open(p).read(), re.M)]
    return r
ext = ccheck.Extent()
def calls(o):
    name, mode = ext.ops[ext.rom[o]][:2]; v = int.from_bytes(ext.rom[o + 1:o + ext.size[o]], "little")
    return v & 0x3FFFFF if name == "jsl" else o & ~0xFFFF | v if name == "jsr" and mode == "abs" else None
def measure(root):
    e = entries(root); done = {}
    own = {x & 0x3FFFFF for l in e.values() for x in l}
    text = "\n".join(open(p).read() for p in glob.glob(os.path.join(root, "c/*.[ch]")))
    left = {int(x, 16) & 0x3FFFFF for x in re.findall(r"original\w*\(\s*0x(\w+)", text)} | {int(x, 16) & 0x3FFFFF for x in re.findall(r"^\s*(?:#define|enum)\b.*?0x([89A-F][0-9A-F]{5})\b", text, re.M)}
    for area, l in e.items():
        todo = list(l); been = set()
        while todo:
            x = todo.pop() & 0x3FFFFF
            if x in been: continue
            been.add(x)
            for o in ext.of(x):
                done.setdefault(o, area); t = calls(o)
                if ext.rom[o] == 0xFC: todo += [q for q in ext.targets(o, int.from_bytes(ext.rom[o + 1:o + 3], "little")) if q not in own and q not in left]          # jsr (table,x)
                if t is not None and t not in own and t not in left and t in size:
                    j = ext.rom[t]; v = int.from_bytes(ext.rom[t + 1:t + 4], "little")          # a list of jumps for other banks: a jump to a NATIVE belongs to nobody else
                    if (j == 0x4C and (t & ~0xFFFF | v & 0xFFFF) in own) or (j == 0x5C and (v & 0x3FFFFF) in own): done.setdefault(t, area)
                    else: todo.append(t)
    return e, done
whole = sum(size.values())
for root in ["build/good"] + (["."] if a.tree else []):
    e, done = measure(root)
    print("%s: %d routines, %d of %d instructions in C, %d of %d bytes (%.1f %%)" % ("published" if root != "." else "tree", sum(map(len, e.values())), len(done), len(size),
          sum(size[o] for o in done), whole, 100 * sum(size[o] for o in done) / whole))
    for n, _ in areas:
        d = [o for o in done if done[o] == n]
        if d: print("  %-8s %4d routines %6d instructions %7d bytes" % (n, len(e[n]), len(d), sum(size[o] for o in d)))
if a.banks:
    print("still the original's, by bank (bytes%s):" % (", with the tree" if a.tree else ""))
    for b in sorted({o >> 16 for o in size}):
        al = sum(s for o, s in size.items() if o >> 16 == b); lf = sum(s for o, s in size.items() if o >> 16 == b and o not in done)
        print("  $%02X %6d of %6d" % (b + 0x80 if b < 0x40 else b, lf, al))
dead = sorted(x for l in entries("." if a.tree else "build/good").values() for x in l if x & 0x3FFFFF not in named)
if dead: print("NOT CALLED: %d routines in C have no label in build/disasm.json, so the program runs the original there: %s. Add names in cfg/labels.d, then make disasm" % (len(dead), " ".join("$%06X" % x for x in dead)))
