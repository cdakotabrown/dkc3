#!/usr/bin/env python3
"""What the game asks of the picture chip, over all levels (the tables of docs/video.md).

  tools/video_stats.py [--exe ...] [--levels 0-195] [--frames 3000] [--seeds 1] [--jobs 2] [--by-level]

Runs the headless program alone with VIDEO_STATS (pc/src/video_stats.c), random input leaning right, without Mesen, and the title and the
demonstrations once without input. Prints for each register the values seen, with how many scenes and lines had them."""
import argparse, collections, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game
from check_video import LEVELS


def run(job):
    exe, scene, frames, seed = job
    with tempfile.NamedTemporaryFile(suffix=".stats") as f:
        env = dict(os.environ, VIDEO_STATS=f.name, FRAMES=str(frames))
        if scene != "attract": env.update(LEVEL=str(scene), RIGHT="1", SEED=str(seed))
        p = subprocess.run([exe, "--parity", os.path.join(game.DIR, game.ROM)], capture_output=True, text=True, env=env, timeout=300)
        return scene, open(f.name).read(), p.stderr


def main():
    ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
    ap.add_argument("--exe", default=os.path.join(game.ROOT, "build/pc/dkc3_headless"))
    ap.add_argument("--levels", default="0-195")
    ap.add_argument("--frames", type=int, default=3000)
    ap.add_argument("--seeds", default="1")
    ap.add_argument("--jobs", type=int, default=2)
    ap.add_argument("--by-level", action="store_true", help="also one line for each level: modes, layers, maths, HDMA targets")
    a = ap.parse_args()
    lo, _, hi = a.levels.partition("-")
    jobs = [(a.exe, n, a.frames, s) for s in a.seeds.split(",") for n in LEVELS if int(lo) <= n <= int(hi or lo)] + [(a.exe, "attract", 4 * a.frames, 1)]
    reg = collections.defaultdict(lambda: collections.defaultdict(lambda: [0, set()]))
    other = collections.defaultdict(lambda: [0, 999, 0, set()])
    total = collections.Counter()
    with ThreadPoolExecutor(a.jobs) as ex:
        for scene, text, err in ex.map(run, jobs):
            if not text: print("%s: nothing came back: %s" % (scene, err[-200:])); continue
            line = {}
            for l in text.splitlines():
                f = l.split()
                if f[0] == "REG":
                    for v in f[2:]:
                        v, n = v.split(":")
                        reg[f[1]][v][0] += int(n); reg[f[1]][v][1].add(scene)
                    line[f[1]] = [v.split(":")[0] for v in f[2:]]
                elif f[0] in ("HDMA", "CPU"):
                    o = other[f[0], f[1]]
                    x, y = map(int, f[3].split("-"))
                    o[0] += int(f[2]); o[1] = min(o[1], x); o[2] = max(o[2], y); o[3].add(scene)
                    if f[0] == "HDMA": line.setdefault("HDMA", []).append(f[1])
                elif f[0] == "BLANK":
                    if a.by_level: print("%s: $2100 = %s inside the picture: frame %s line %s dot %s" % (scene, f[4], f[1], f[2], f[3]))
                else:
                    total.update({f[i]: int(f[i + 1]) for i in range(0, len(f), 2)})
                    for i in range(2, len(f), 2):
                        if int(f[i + 1]): other["SCENES", f[i]][3].add(scene)
            if a.by_level:
                print("%s: " % scene + "  ".join("%s=%s" % (k, ",".join(line[k])) for k in ("2105", "2106", "212C", "212D", "2130", "2131", "HDMA") if k in line))
    short = lambda s: ",".join(map(str, sorted(s, key=str)[:8])) + (" ..." if len(s) > 8 else "")
    for r in sorted(reg):
        print("%s  " % r + "  ".join("%s(%d scenes, %d lines%s)" % (v, len(s), n, "" if len(s) > 4 else ": " + short(s)) for v, (n, s) in sorted(reg[r].items())))
    for (kind, r), (n, x, y, s) in sorted(other.items()):
        print("%s %s: %s%d scenes: %s" % (kind, r, "" if kind == "SCENES" else "%d writes, dots %d-%d, " % (n, x, y), len(s), short(s)))
    print("  ".join("%s %d" % kv for kv in total.items()))


if __name__ == "__main__":
    main()
