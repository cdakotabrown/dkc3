#!/usr/bin/env python3
"""tools/playcheck.py FAILs: which routine is it? Halves the set of C routines that are in place until one is left that alone makes the play differ.

  tools/culprit.py <area> --level 58|attract, or --replay tov [--seed 1] [--frames 2600] [--exe build/<area>/dkc3_headless] [--no-poison]

Prints the smallest set found (more than one: only together do they fail). --no-poison: without random values in the registers and flags that the C does not name;
if the play is then right, a result is missing in the NATIVE line (tools/results.py)."""
import argparse, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game
from ccheck import only
ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
ap.add_argument("area"); ap.add_argument("--level", default=""); ap.add_argument("--replay", default="", help="a scenario of build/lockstep in place of a level"); ap.add_argument("--timeout", type=int, default=60); ap.add_argument("--seed", default="1"); ap.add_argument("--frames", default="2600")
ap.add_argument("--exe", default="build/lead/dkc3_headless"); ap.add_argument("--no-poison", action="store_true"); a = ap.parse_args()
if not a.level and not a.replay: ap.error("--level or --replay")
exe = os.path.join(game.ROOT, a.exe)
if a.replay: from pads import pads; replay = pads(exe, a.replay)
def play(names):
    env = dict(os.environ, HASH_EVERY="10", NATIVE="1" if names else "0", NATIVE_ONLY=",".join(names), FRAMES="9000" if a.level == "attract" else a.frames)
    if a.replay: env.update(FRAMES="99999", REPLAY_PADS="1")
    elif a.level != "attract": env.update(LEVEL=a.level, SEED=a.seed, RIGHT="1")
    if not a.no_poison: env["NATIVE_POISON"] = "1"
    try: p = subprocess.run([exe, "--enhanced", os.path.join(game.DIR, game.ROM)] + ([replay] if a.replay else []), env=env, capture_output=True, text=True, timeout=a.timeout)
    except subprocess.TimeoutExpired: return "time limit", p_err("")
    return ("exit %d" % p.returncode if p.returncode else [l for l in p.stdout.splitlines() if l.startswith("LS ")]), p_err(p.stderr)
def p_err(t): return t.strip()[-160:]
def what(names):
    r, err = play(names)
    if r == right: return None
    if isinstance(r, str): return r + " " + err
    n = next((x.split()[1] for x, y in zip(right, r) if x != y), "?")
    return "first difference at logic frame " + n
stage = os.path.join(os.path.dirname(exe), "s/c"); pats = only(a.area).split(",") if a.area != "all" else ["*"]
import fnmatch
names = []
for f in sorted(os.listdir(stage)):
    if f.endswith(".c") and any(fnmatch.fnmatch(f[:-2], p) for p in pats): names += re.findall(r"^NATIVE\(0x\w+, (\w+),", open(os.path.join(stage, f)).read(), re.M)
right = play([])[0]
if isinstance(right, str): sys.exit("the original's code alone: " + right)
bad = what(names)
if not bad: print("culprit: %d routines of %s, level %s: no difference" % (len(names), a.area, a.replay or a.level)); sys.exit(0)
parts = 2
while len(names) > 1:                                    # delta debugging: a part alone, else everything but a part, else smaller parts
    size = (len(names) + parts - 1) // parts; cut = [names[i:i + size] for i in range(0, len(names), size)]
    with ThreadPoolExecutor(2) as ex:
        hit = next(((c, w) for c, w in zip(cut, ex.map(what, cut)) if w), None)
        if not hit and len(cut) > 2:
            rest = [[n for n in names if n not in c] for c in cut]; hit = next(((c, w) for c, w in zip(rest, ex.map(what, rest)) if w), None)
    if hit: names, bad = hit; parts = 2
    elif size == 1: break
    else: parts = min(len(names), parts * 2)
print("culprit: %s | %s" % (", ".join(names), bad))
sys.exit(1)
