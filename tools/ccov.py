#!/usr/bin/env python3
"""Which lines of the readable C has no comparison ever run? A routine is PASS in tools/ccheck.py when some of its calls were compared; a branch inside it may still never have been taken.
A fault in such a line is not noticed by anything, so its C is only read, not checked.

  tools/ccov.py build [PCB]            the program again with the C measured: PCB/cov/dkc3_headless (from PCB/obj and PCB/s, so run make pc first; PCB: build/pc)
  (then any number of runs:            tools/ccheck.py <area> --exe PCB/cov/dkc3_headless ..., they add up)
  tools/ccov.py show [PCB] [area] [-l] [-w]   lines never run, for each file; -l lists them; -w lists conditions that always went the same way
  tools/ccov.py reset [PCB]            forgets the runs

Lines of ASSUME are not counted. What is counted is the C while it is compared (NATIVE=check) or used (NATIVE=1): use ccheck only."""
import fnmatch, glob, gzip, json, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game

os.chdir(game.ROOT)
args = [a for a in sys.argv[1:] if not a.startswith("-")]
if not args: sys.exit(__doc__)
what = args.pop(0)
pcb = args.pop(0) if args and os.path.isdir(args[0]) else "build/pc"
out = os.path.abspath(os.path.join(pcb, "cov"))


def sh(cmd, **k): return subprocess.run(cmd, check=True, capture_output=True, text=True, **k).stdout


if what == "build":
    os.makedirs(out, exist_ok=True)
    for f in glob.glob(out + "/*"): os.remove(f)
    src = os.path.abspath(pcb + "/s")
    files = [os.path.basename(f)[:-2] for f in glob.glob(src + "/c/*.c")]
    inc = ["-I" + src + "/c", "-I" + src + "/pc/src", "-I" + os.path.abspath("pc/3rd/lakesnes")]
    def cc(n): sh(["gcc", "-O0", "--coverage", "-w", "-fno-strict-aliasing", "-fwrapv", *inc, "-c", "-o", "%s/c_%s.o" % (out, n), "%s/c/%s.c" % (src, n)], cwd=out)
    with ThreadPoolExecutor(4) as ex: list(ex.map(cc, files))
    rest = [o for o in glob.glob(pcb + "/obj/*.o") if not os.path.basename(o).startswith("c_") and not re.search(r"/(sdl_main|ui_\w+|settings|rewind)\.o$", o)]
    sh(["gcc", "--coverage", "-o", out + "/dkc3_headless", *rest, *glob.glob(out + "/c_*.o"), "-lm"])
    print("ccov: %s, %d files of C measured" % (os.path.relpath(out + "/dkc3_headless"), len(files)))
elif what == "reset":
    for f in glob.glob(out + "/*.gcda"): os.remove(f)
elif what == "show":
    pats = None
    if args:
        for l in open("cfg/owners.txt"):
            w = l.split("#")[0].split()
            if w and w[0] == args[0]: pats = [p for p in w[1:] if p.endswith(".c")]
        pats = pats or ["c/%s.c" % args[0]]
    total = never = conditions = oneway = 0
    for g in sorted(glob.glob(out + "/*.gcno")):
        name = "c/" + os.path.basename(g)[2:-5] + ".c"
        if pats and not any(fnmatch.fnmatch(name, p) for p in pats): continue
        if not os.path.exists(g[:-5] + ".gcda"): print("%-26s never run at all" % name); continue
        d = json.loads(sh(["gcov", "-b", "--json-format", "--stdout", g], cwd=out))
        lines, ways = {}, {}
        for f in d["files"]:
            if os.path.basename(f["file"]) != os.path.basename(name): continue
            for l in f["lines"]: lines[l["line_number"]] = lines.get(l["line_number"], 0) + l["count"]; ways.setdefault(l["line_number"], []).append([b["count"] for b in l.get("branches", []) if not b.get("throw")])
        text = open(os.path.join(pcb, "s", name)).read().split("\n")
        lines = {n: c for n, c in lines.items() if not text[n - 1].strip().startswith("ASSUME")}
        zero = sorted(n for n, c in lines.items() if not c)
        total += len(lines); never += len(zero)
        # a condition that always went the same way: what it guards is run, but nobody has compared the other case (a line can hold several; an inlined function's are added up)
        half = {}
        for n, sets in ways.items():
            if not lines.get(n) or text[n - 1].strip().startswith(("ASSUME", "NATIVE")): continue
            width = max(map(len, sets)); sums = [sum(x[i] for x in sets if len(x) == width) for i in range(width)]
            missing = sum(1 for c in sums if not c)
            if missing: half[n] = (missing, width)
        conditions += sum(1 for n, x in ways.items() if max(map(len, x)) and lines.get(n)); oneway += len(half)
        print("%-26s %4d of %4d lines never run" % (name, len(zero), len(lines)))
        if "-l" in sys.argv:
            for n in zero: print("   %s:%d: %s" % (name, n, text[n - 1].strip()[:150]))
        if "-w" in sys.argv:
            for n in sorted(half): print("   %s:%d: %d of %d ways never: %s" % (name, n, *half[n], text[n - 1].strip()[:150]))
    print("ccov: %d of %d lines never run in a comparison; %d of %d lines with a condition never went every way (-w lists them)" % (never, total, oneway, conditions))
    if not total: sys.exit(1)
else: sys.exit(__doc__)
