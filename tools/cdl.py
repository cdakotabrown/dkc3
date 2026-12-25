#!/usr/bin/env python3
# taken over from https://github.com/cdakotabrown/umihara-kawase, commit b417c6f (MIT, licences/umihara-kawase.txt)
"""Run Mesen2 headless with tools/lua/cdl_capture.lua over several seeds and scenarios and OR the
resulting code/data logs into build/game.cdl (raw Mesen CDL bytes, one per PRG-ROM byte; no header).
Usage: tools/cdl.py [--scenario all|name,...] [--seeds 1-8] [--frames 20000] [--jobs N]

Scenarios (cfg/scenarios.json) drive the game into places random input never reaches. Afterwards: tools/code_map.py pack, make disasm."""
import argparse, json, os, sys
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mesen

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(mesen.game.DIR, mesen.game.CDL)

SCENARIOS = json.load(open(os.path.join(mesen.game.DIR, "cfg/scenarios.json")))

def run(seed, frames, scenario="random"):
    extra = {k: ('"%s"' % v if isinstance(v, str) else v) for k, v in SCENARIOS[scenario].items()}
    out = mesen.run(os.path.join(ROOT, "tools/lua/cdl_capture.lua"), seed, frames, extra)
    buf, blocks, end = None, {}, None
    for line in out.splitlines():
        if line.startswith("CDL "):
            _, off, hx = line.split(" ", 2)
            blocks[int(off, 16)] = bytes.fromhex(hx)
        elif line.startswith("CDLEND "):
            end = line.split()
    if not end or int(end[1]) != len(blocks) or any(len(b) != 4096 for b in blocks.values()):
        sys.exit(f"{scenario} seed {seed}: incomplete CDL output ({len(blocks)} blocks, end {end})\n{out[-300:]}")
    buf = bytearray(int(end[2], 16))
    for off, b in blocks.items():
        buf[off:off + 4096] = b
    return buf

def main():
    mesen.ensure_controller()
    ap = argparse.ArgumentParser()
    ap.add_argument("--scenario", default="random", help="comma-separated names, or all: " + ", ".join(SCENARIOS))
    ap.add_argument("--seeds", default="1-8")
    ap.add_argument("--frames", type=int, default=20000)
    ap.add_argument("--jobs", type=int, default=os.cpu_count())
    a = ap.parse_args()
    names = list(SCENARIOS) if a.scenario == "all" else a.scenario.split(",")
    jobs = [(n, s) for n in names for s in mesen.parse_seeds(a.seeds)]
    acc = bytearray(open(OUT, "rb").read()) if os.path.exists(OUT) else None
    with ThreadPoolExecutor(a.jobs) as ex:
        for (name, seed), buf in zip(jobs, ex.map(lambda j: run(j[1], a.frames, j[0]), jobs)):
            before = sum(1 for b in acc if b & 1) if acc else 0
            acc = buf if acc is None else bytearray(x | y for x, y in zip(acc, buf))
            print(f"{name} seed {seed}: {sum(1 for b in buf if b & 1)} code bytes, "
                  f"{sum(1 for b in acc if b & 1) - before} new")
    open(OUT, "wb").write(acc)
    code = sum(1 for b in acc if b & 1); data = sum(1 for b in acc if b & 2 and not b & 1)
    print(f"{OUT}: code {code} ({code*100/len(acc):.1f}%), data {data}, untouched {sum(1 for b in acc if not b & 3)}")

if __name__ == "__main__":
    main()
