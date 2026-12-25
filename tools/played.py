#!/usr/bin/env python3
"""Is a level really played after the jump (LEVEL=n)? For each level: logic frames in the mode $B38076 and the video frame of the last one; what stopped it.
Without this, "identical" can mean that both sides hang alike (docs/TRAPS.md).
Usage: tools/played.py [--levels all|0,41] [--seed 1] [--frames 3400] [--jobs 4] [--mode parity|enhanced] [--exe build/pc/dkc3_headless]"""
import argparse, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game
from cover import LEVELS
def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--levels", default="all"); ap.add_argument("--seed", default="1"); ap.add_argument("--frames", type=int, default=3400)
    ap.add_argument("--jobs", type=int, default=4); ap.add_argument("--mode", default="parity"); ap.add_argument("--exe", default="build/pc/dkc3_headless"); a = ap.parse_args()
    levels = LEVELS if a.levels == "all" else [int(x) for x in a.levels.split(",")]
    def one(l):
        env = dict(os.environ, LEVEL=str(l), SEED=a.seed, RIGHT="1", FRAMES=str(a.frames), LEVEL_LOG="1")
        p = subprocess.run(["timeout", "90", os.path.join(game.ROOT, a.exe), "--" + a.mode, os.path.join(game.DIR, game.ROM)], env=env, capture_output=True, text=True)
        m = re.search(r"PLAYED (\d+) level frames, last in video frame (\d+) of (\d+)", p.stdout); j = re.search(r"^LEVEL \d+ at frame (\d+)", p.stdout, re.M)
        modes = re.findall(r"^MODE (\$\w+)", p.stdout, re.M)
        return l, j and int(j.group(1)), m and tuple(map(int, m.groups())), modes[-1] if modes else "-", p.stderr.strip().splitlines()[-1:] or ""
    few = 0
    with ThreadPoolExecutor(a.jobs) as ex:
        for l, at, m, mode, err in ex.map(one, levels):
            n, last, end = m or (0, 0, 0); bad = n < 60; few += bad
            hang = mode == "$B38076" and end - last > 120
            print("%s level %3d: jump at %s, %4d level frames, last at %d of %d, last mode %s%s %s" % ("FEW " if bad else "HANG" if hang else "ok  ", l, at, n, last, end, mode, "", err or ""), flush=True)
    print("%d of %d levels with at least 60 frames played" % (len(levels) - few, len(levels))); sys.exit(few != 0)
main()
