#!/usr/bin/env python3
"""Coverage from the PC program (build/pc-cover/dkc3_headless, `make cover`), which runs the original's code many times faster than Mesen.

  tools/cover.py [--levels all|0,5,27] [--seeds 1-2] [--frames 4000] [--jobs 6]

Plays every level (LEVEL=n, input leaning right) and the attract mode, ORs what ran (with register widths) into build/cover.bin and from there into
build/game.cdl, and says how much was new and which addresses had never been decoded. Then: tools/code_map.py pack; make disasm; make.
Worth something only as long as tools/pclockstep.py says that program and original are identical."""
import argparse, os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game
from disasm import OPS, MODE_LEN

ROOT = game.ROOT
EXE = os.path.join(ROOT, "build/pc-cover/dkc3_headless")
LEVELS = list(range(161))      # found by trying 0-255: docs/kernel.md


def play(job):
    env, n = job
    with tempfile.NamedTemporaryFile(dir=os.path.join(ROOT, "build"), prefix="cov") as f:
        try:
            p = subprocess.run([EXE, os.path.join(game.DIR, game.ROM)], capture_output=True, text=True, timeout=120,
                               env=dict(os.environ, COVER=f.name, MISSED="1", **env))
            err = p.stderr
        except subprocess.TimeoutExpired:
            return n, None, "", "time limit"
        return n, open(f.name, "rb").read(), p.stdout, err


def main():
    ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
    ap.add_argument("--levels", default="all"); ap.add_argument("--seeds", default="1"); ap.add_argument("--frames", type=int, default=4000)
    ap.add_argument("--jobs", type=int, default=6)
    a = ap.parse_args()
    lo, _, hi = a.seeds.partition("-")
    levels = LEVELS if a.levels == "all" else [int(x, 0) for x in a.levels.split(",") if x]
    jobs = [({"FRAMES": "9000"}, "attract")] if a.levels == "all" else []
    jobs += [({"FRAMES": str(a.frames), "SEED": str(s), "RIGHT": "1", "LEVEL": str(l)}, "level %d seed %d" % (l, s))
             for s in range(int(lo), int(hi or lo) + 1) for l in levels]
    rom = open(os.path.join(game.DIR, game.ROM), "rb").read()
    path = os.path.join(ROOT, "build/cover.bin")
    acc = int.from_bytes(open(path, "rb").read(), "little") if os.path.exists(path) else 0
    before = acc
    missed, bad = {}, []
    with ThreadPoolExecutor(a.jobs) as ex:
        for name, cov, out, err in ex.map(play, jobs):
            if cov: acc |= int.from_bytes(cov, "little")
            if err.strip() or not cov: bad.append((name, err.strip().splitlines()[0][:150] if err.strip() else "no coverage"))
            for m in re.finditer(r"^MISSED (\w+) (\w+ \w+)", out, re.M): missed.setdefault((m.group(1), m.group(2)), name)
    cov = acc.to_bytes(len(rom), "little"); old = before.to_bytes(len(rom), "little")
    open(path, "wb").write(cov)
    cdl_path = os.path.join(game.DIR, game.CDL)
    cdl = bytearray(open(cdl_path, "rb").read())
    for off, f in enumerate(cov):
        if f & 1:
            mode = OPS[rom[off]][1]; n = MODE_LEN[mode]
            if mode == "immM": n = 1 if f & 0x20 else 2
            if mode == "immX": n = 1 if f & 0x10 else 2
            for k in range(off, off + 1 + n): cdl[k] |= f
    open(cdl_path, "wb").write(cdl)
    print("%d runs; instructions seen: %d, new: %d" % (len(jobs), sum(1 for x in cov if x), sum(1 for x, y in zip(cov, old) if x and not y)))
    print("never decoded before, but run: %d%s" % (len(missed), "".join("\n  $%s %s (%s)" % (k[0], k[1], v) for k, v in sorted(missed.items())[:60])))
    print("runs that stopped with an error: %d%s" % (len(bad), "".join("\n  %s: %s" % b for b in bad[:20])))


if __name__ == "__main__":
    main()
