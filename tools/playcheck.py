#!/usr/bin/env python3
"""Whole play with the readable C in place (NATIVE=1) against the same play by the original's code (NATIVE=0): same input, no console timing.
Every 10th logic frame a fingerprint of all of WRAM, VRAM, CGRAM, OAM and SRAM must be equal (HASH_EVERY).

  tools/playcheck.py [--exe build/pc/dkc3_headless] [--only area] [--levels spread|all|3,10] [--seeds 1] [--frames 4000] [--jobs 3]
An ASSUME of the C that the game itself breaks is printed, too ("ASSUME BROKEN in play"), and counts as a failure, even when the play is identical: the C says something wrong about the game there.

Registers and flags that the C does not name as results are filled with random values after each call (NATIVE_POISON), so that a forgotten result shows.
Input and length count the waits for a frame (`wai`), so both plays must have the same number of fingerprints. A level that was asked for and ran fewer than 60 frames of the mode $B38076 is a FAIL.
$5A/$5B, the count of NMIs, differs with the length of loads (evidence: docs/kernel.md), and light that flickers by its lowest bit differs with it ($7EA19A, levels
100 and 135): both plays get the number of the logic frame there, after each logic frame, so what hangs on it is compared (pc/src/main.c). Not compared: the stack page below what is in use is the only memory where C and original may differ ($0100-$01FF is left out: the C pushes no return
addresses, and nothing reads them again; tools/ccheck.py compares the stack pointer after each call)."""
import argparse, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game
from pads import pads
from cover import LEVELS
from ccheck import SPREAD, only


def main():
    ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
    ap.add_argument("--exe", default="build/pc/dkc3_headless"); ap.add_argument("--only"); ap.add_argument("--levels", default="spread"); ap.add_argument("--seeds", default="1")
    ap.add_argument("--replays", default="", help="scenarios of cfg/scenarios.json (build/lockstep/<name>_1.replay, made by tools/pclockstep.py), in place of levels and attract; both: name --levels, too")
    ap.add_argument("--timeout", type=int, default=100); ap.add_argument("--frames", type=int, default=4000); ap.add_argument("--jobs", type=int, default=3)
    a = ap.parse_args()
    lo, _, hi = a.seeds.partition("-")
    levels = LEVELS if a.levels == "all" else SPREAD if a.levels == "spread" else [int(x) for x in a.levels.split(",") if x]
    jobs = [("attract", dict(FRAMES="9000"))] + [("level %d seed %d" % (l, s), dict(FRAMES=str(a.frames), LEVEL=str(l), SEED=str(s), RIGHT="1")) for s in range(int(lo), int(hi or lo) + 1) for l in levels]

    assumed = {}

    if a.replays:
        if "--levels" not in " ".join(sys.argv): jobs = []
        want = a.replays.split(",")
        if a.replays == "all": want = sorted(n[:-9] for n in os.listdir(os.path.join(game.ROOT, "build/lockstep")) if n.endswith("_1.replay") and not n.startswith("level") or n.startswith("levelw_") and n.endswith("_1.replay"))
        for r in want:
            path = os.path.join(game.ROOT, "build/lockstep/%s_1.replay" % r)
            if not os.path.exists(path): sys.exit("no %s: run tools/pclockstep.py --scenario %s first" % (path, r))
            jobs.append(("replay " + r, dict(FRAMES="99999", REPLAY_PADS="1"), path))

    def one(j):
        out = []
        if len(j) > 2:
            try: j = (j[0], j[1], pads(os.path.join(game.ROOT, a.exe), j[0][7:]))
            except (RuntimeError, subprocess.TimeoutExpired) as e: return j[0], 0, str(e)[-300:], 0
        for native in "01":
            env = dict(os.environ, HASH_EVERY="10", NATIVE=native, NATIVE_POISON="1", **j[1])
            if a.only: env["NATIVE_ONLY"] = only(a.only)
            try: p = subprocess.run([os.path.join(game.ROOT, a.exe), "--enhanced", os.path.join(game.DIR, game.ROM), *j[2:]], env=env, capture_output=True, text=True, timeout=a.timeout)
            except subprocess.TimeoutExpired: return j[0], 0, "time limit (NATIVE=%s)" % native, 0
            if p.returncode: return j[0], 0, "NATIVE=%s: exit %d %s" % (native, p.returncode, p.stderr.strip()[-300:]), 0
            out.append([l for l in p.stdout.splitlines() if l.startswith("LS ")])
            reached = "LEVEL FRAMES" in p.stdout or len(j) > 2
            if native == "1": assumed[j[0]] = [l[8:] for l in p.stdout.splitlines() if l.startswith("ASSUMED ")]
            if native == "1": calls = sum(int(l.split()[5]) for l in p.stdout.splitlines() if l.startswith("NATIVE "))
        for x, y in zip(*out):
            if x != y: return j[0], int(x.split()[1]), "first difference at logic frame %s: %s | %s" % (x.split()[1], x, y), calls
        o, c = len(out[0]), len(out[1])
        if c != o: return j[0], 0, "%d fingerprints without the C, %d with it" % (o, c), calls
        if not reached: return j[0], 0, "was in the level for fewer than 60 frames", calls
        return j[0], o, "", calls
    bad = total = c = 0
    with ThreadPoolExecutor(a.jobs) as ex:
        for name, n, err, calls in ex.map(one, jobs):
            c += calls
            if err: bad += 1; print("FAIL %s: %s" % (name, err))
            else: total += n
    places = {}
    for name, lines in sorted(assumed.items()):
        for l in lines: places.setdefault(l.split()[0], []).append((name, l))
    for place, l in sorted(places.items()): print("ASSUME BROKEN in play, %d plays, first %s: %s" % (len(l), l[0][0], l[0][1]))
    print("%d of %d plays identical, %d fingerprints, %d calls of C, %d places where the game itself breaks an ASSUME" % (len(jobs) - bad, len(jobs), total, c, len(places)))
    sys.exit(bad != 0 or c == 0 or bool(places))


if __name__ == "__main__":
    main()
