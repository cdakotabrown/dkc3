#!/usr/bin/env python3
"""Compares the readable C (c/) with the original's code while the game is played: pc/src/native.c does it, this starts the runs and adds up.

  tools/ccheck.py <area, file or routine> [--exe build/pc/dkc3_headless] [--levels 3,10 | --levels all | spread] [--seeds 1-2] [--frames 2500]
                  [--fuzz 8] [--samples 400] [--force 10] [--jobs 3] [-v]

--levels attract,3: the attract mode and level 3. "spread" (default): the attract mode and 12 levels of different kinds. One line for each routine:
  PASS     at least one real call compared and at least one that changed memory or hardware, no difference
  FAIL     a difference: the first ones are printed (original/C)
  FORCED   never met in these runs, but compared in invented calls on real memory (--force n: routines met less than n times); most of them must not
           have been "impossible". Better than nothing, and worth a scenario that gets there
  THIN     like FORCED, but more than half of the invented calls were impossible, or more than a tenth of its instructions never ran: close to nothing, not
           a pass. Run it in a level that uses it (tools/objtypes.py <bank>: the levels of each object type), or plant the object
  WEAK     compared, but nothing was ever changed by it in any call (right for pure functions: look at the results it names)
  NODATA   never called in these runs, or cannot be checked (waits, does not return): not a pass
At the end of a line: how many of the routine's own instructions the comparisons have run in the original, and (-v) where the others are.
What was not run is not compared: more levels, seeds, --fuzz, or a scenario that gets there.
Exit code 1 unless every routine is PASS, WEAK or FORCED."""
import argparse, collections, fnmatch, json, os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game
from pads import pads
from cover import LEVELS

def only(what):
    """An area (cfg/owners.txt) means all its files in c/; anything else is the name of a file or a routine. Commas between several."""
    items = []
    for w in what.split(","):
        own = [p for l in open(os.path.join(game.ROOT, "cfg/owners.txt")) for f in [l.split("#")[0].split()] if f and f[0] == w for p in f[1:]]
        mine = [os.path.basename(p)[:-2] for p in own if p.startswith("c/") and p.endswith(".c")]
        items += mine or [w]
    return ",".join(items)


SPREAD = [0, 9, 21, 27, 36, 41, 48, 58, 66, 72, 88, 104, 133, 149]


class Extent:
    """The instructions of a routine: all that can be reached from its start without a call. A `jmp (table,x)` leads to all the table's entries."""
    def __init__(self):
        from disasm import OPS
        self.rom = open(os.path.join(game.DIR, game.ROM), "rb").read()
        d = json.load(open(os.path.join(game.ROOT, "build/disasm.json")))
        self.size = {i[0]: i[1] for i in d["insns"]}
        self.table = {int(k): v[1] for k, v in d["tables"].items()}
        self.ops = OPS
        self.computed, self.back = {}, set()                        # cfg/computed_jumps.txt: jmp (dp), addresses pushed and taken by rts (world, 2026-12-24)
        path = os.path.join(game.ROOT, "cfg/computed_jumps.txt")
        for line in open(path) if os.path.exists(path) else []:
            f = line.split("#")[0].split()
            if not f: continue
            if f[1] == "list": to = [int(x, 16) & 0x3FFFFF for x in f[2].split(",") if x != "-"]          # the addresses themselves; "-": none
            else:
                first, count, step = int(f[2], 16) & 0x3FFFFF, int(f[3]), int(f[4])
                to = [first + step * k for k in range(count)]
            if f[1] == "words": to = [first & ~0xFFFF | self.rom[t] | self.rom[t + 1] << 8 for t in to]
            for d in f[0].split(","):
                d = int(d, 16) & 0x3FFFFF; self.computed[d] = to
                if "returns" in f: self.back.add(d)
                bad = [x for x in to + [d] if x not in self.size]
                if bad: sys.exit("%s: no instruction at %s" % (path, " ".join("%06X" % (x | 0x800000) for x in bad)))

    def jumps(self, own):
        """a `jmp (...)` or `jml [...]` in it: where it goes is not known here"""
        return any(self.ops[self.rom[o]][0] in ("jmp", "jml") and self.ops[self.rom[o]][1] not in ("abs", "long") and not (self.rom[o] == 0x7C and self.targets(o, int.from_bytes(self.rom[o + 1:o + 3], "little")))
                   for o in own if self.rom[o] != 0xDC or int.from_bytes(self.rom[o + 1:o + 3], "little") != 0x04F5)

    def targets(self, o, v):
        return self.table.get(o & ~0xFFFF | v & 0xFFFF, [])

    def of(self, addr):
        todo, seen = [addr & 0x3FFFFF], set()
        while todo:
            o = todo.pop()
            while o in self.size and o not in seen:
                seen.add(o)
                name, mode = self.ops[self.rom[o]][:2]
                n = self.size[o]
                v = int.from_bytes(self.rom[o + 1:o + n], "little")
                if mode == "rel8": todo.append(o + n + ((v ^ 0x80) - 0x80))
                if mode == "rel16" and name == "brl": todo.append(o & ~0xFFFF | (o + n + v) & 0xFFFF)
                if name == "jmp" and mode == "abs": todo.append(o & ~0xFFFF | v)
                if name == "jmp" and mode == "absix": todo += self.targets(o, v)
                todo += self.computed.get(o, [])
                if o in self.back: todo.append(o + n)
                if name in ("bra", "brl", "jmp", "jml", "rts", "rtl", "rti", "stp"): break
                o += n
        return seen


def main():
    ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
    ap.add_argument("what"); ap.add_argument("--exe", default="build/pc/dkc3_headless"); ap.add_argument("--levels", default="spread")
    ap.add_argument("--seeds", default="1"); ap.add_argument("--frames", type=int, default=2500); ap.add_argument("--fuzz", type=int, default=8)
    ap.add_argument("--force", type=int, default=10)
    ap.add_argument("--samples", type=int, default=400); ap.add_argument("--jobs", type=int, default=3); ap.add_argument("-v", action="store_true")
    ap.add_argument("--replays", default="", help="scenarios of cfg/scenarios.json instead of levels (both: name --levels, too); tools/pclockstep.py --scenario makes the replays in build/lockstep/")
    ap.add_argument("--timeout", type=int, default=100)
    a = ap.parse_args()
    lo, _, hi = a.seeds.partition("-")
    names = "" if a.what == "all" else only(a.what)
    levels = LEVELS if a.levels == "all" else SPREAD if a.levels == "spread" else [int(x) for x in a.levels.split(",") if x and x != "attract"]
    base = dict(NATIVE="check", NATIVE_ONLY=names, NATIVE_FUZZ=str(a.fuzz), NATIVE_SAMPLES=str(a.samples), NATIVE_FORCE=str(a.force))
    if a.what == "all": del base["NATIVE_ONLY"]
    jobs = [("attract", dict(base, FRAMES="5000"))] if a.levels in ("spread", "all") or "attract" in a.levels.split(",") else []
    jobs += [("level %d seed %d" % (l, s), dict(base, FRAMES=str(a.frames), LEVEL=str(l), SEED=str(s), RIGHT="1", NATIVE_SEED=str(s * 1000 + l)))
             for s in range(int(lo), int(hi or lo) + 1) for l in levels]
    if a.replays:
        if not any(x.split("=")[0] == "--levels" for x in sys.argv): jobs = []
        want = a.replays.split(",")
        if a.replays == "all": want = sorted(n[:-9] for n in os.listdir("build/lockstep") if n.endswith("_1.replay") and (not n.startswith("level") or n.startswith("levelw_")))
        for i, r in enumerate(want):
            path = os.path.join(game.ROOT, "build/lockstep/%s_1.replay" % r.replace(":", "_"))
            if not os.path.exists(path): sys.exit("ccheck: no replay of %s: run tools/pclockstep.py --scenario %s first" % (r, r))
            jobs.append(("replay " + r, dict(base, NATIVE_SEED=str(i + 1), REPLAY_PADS="1"), path))

    cover = [0]

    def run(j):
        try:
            if len(j) > 2: j = (j[0], j[1], pads(os.path.join(game.ROOT, a.exe), j[0][7:].replace(":", "_")))
            with tempfile.NamedTemporaryFile(dir=os.path.join(game.ROOT, "build"), prefix="ccov") as f:
                p = subprocess.run([os.path.join(game.ROOT, a.exe), "--enhanced", os.path.join(game.DIR, game.ROM), *j[2:]], env=dict(os.environ, NATIVE_COVER=f.name, LEVEL_LOG="1", **j[1]), capture_output=True, text=True, timeout=a.timeout)
                f.seek(0); c = f.read()
            if c: cover[0] |= int.from_bytes(c, "little")
            return j[0], p.stdout, p.stderr.strip(), p.returncode
        except subprocess.TimeoutExpired:
            return j[0], "", "time limit", -1
        except RuntimeError as e: return j[0], "", str(e), -1
    tot, order, shown, broken, nocheck = collections.defaultdict(lambda: [0] * 7), {}, collections.Counter(), [], set()
    with ThreadPoolExecutor(a.jobs) as ex:
        for name, out, err, rc in ex.map(run, jobs):
            if rc: broken.append("%s: exit %d %s" % (name, rc, err[-300:]))
            lines = out.splitlines()
            played = re.search(r"^PLAYED (\d+)", out, re.M)
            if name.startswith("level") and not rc and (not played or int(played.group(1)) < 60):
                broken.append("%s: %s frames of the level were played (tools/played.py --mode enhanced); another seed gets out of the menu" % (name, played.group(1) if played else "no"))
            last = re.search(r"^LOGIC last in video frame (\d+) of (\d+)", out, re.M)          # a load takes some dozens of frames; more: the play hangs, and what follows was never run
            if last and int(last.group(2)) - int(last.group(1)) > 200: broken.append("%s: the play hangs, last logic frame in video frame %s of %s" % (name, last.group(1), last.group(2)))
            if name.startswith("replay") and not any(l.startswith("LS ") for l in lines): broken.append(name + ": no logic frame was run")
            for i, l in enumerate(lines):
                if l.startswith("NFAIL"):
                    k = l.split()[1]; shown[k] += 1
                    if shown[k] <= 3: print("  %s\n    %s\n    (%s)" % (l[:900], lines[i + 1].strip() if i + 1 < len(lines) else "", name))
                    if shown[k] <= 3 and i + 2 < len(lines) and lines[i + 2].startswith("STATE"): print("    " + lines[i + 2][:3000])         # NATIVE_STATE=1
                m = re.match(r"NATIVE (\w+) (\w+) \$(\w+) calls (\d+) checked (\d+) changed (\d+) fuzzed (\d+) impossible (\d+) fails (\d+) forced (\d+)(.*)", l)
                if not m or (names and not any(fnmatch.fnmatch(m.group(1), n) or m.group(2) == n for n in names.split(","))): continue
                k = (m.group(1), m.group(3), m.group(2)); t = tot[k]
                for n in range(7): t[n] += int(m.group(4 + n))
                if "NOCHECK" in m.group(11): nocheck.add(k)
    count = collections.Counter()
    ran = cover[0].to_bytes(0x400000, "little")
    ext, all_n, all_ran = Extent(), 0, 0
    for k in sorted(tot):
        calls, checked, changed, fuzzed, impossible, fails, forced = tot[k]
        r = "FAIL" if fails else "FORCED" if not checked and fuzzed - impossible >= 10 and changed else "NODATA" if not checked else "PASS" if changed else "WEAK"
        own = ext.of(int(k[1], 16)); open_ = sorted(o for o in own if not ran[o]); all_n += len(own); all_ran += len(own) - len(open_)
        if r == "FORCED" and (impossible * 2 > fuzzed or len(open_) * 10 > len(own)): r = "THIN"
        count[r] += 1
        if a.v or r != "PASS" or open_:
            print("%-6s %s $%s %s: %d calls, %d compared, %d changed something, %d with invented values (%d impossible), %d differences, %d forced%s"
                  % (r, k[0], k[1], k[2], calls, checked, changed, fuzzed, impossible, fails, forced, " NOCHECK" if k in nocheck else "") + " | %d of %d instructions" % (len(own) - len(open_), len(own)) + (", more behind a jump through a pointer, not counted" if ext.jumps(own) else "")
                  + ("" if not a.v or not open_ else ", not: " + " ".join("%04X" % (o & 0xFFFF) for o in open_[:40])))
    print("files: " + " ".join("%s.c (%d)" % f for f in sorted(collections.Counter(k[0] for k in tot).items())))
    for b in broken: print("RUN BROKEN " + b)
    print("%s: %d PASS, %d FORCED, %d THIN, %d WEAK, %d FAIL, %d NODATA of %d routines; %d runs, %d broken; %d comparisons; %d of %d instructions run" % (a.what, count["PASS"], count["FORCED"], count["THIN"], count["WEAK"], count["FAIL"], count["NODATA"],
          len(tot), len(jobs), len(broken), sum(t[1] + t[3] - t[4] for t in tot.values()), all_ran, all_n))
    sys.exit(1 if count["FAIL"] or count["NODATA"] or count["THIN"] or broken or not tot else 0)


if __name__ == "__main__":
    main()
