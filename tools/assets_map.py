#!/usr/bin/env python3
"""The map of the ROM's data: what lies where, of which kind, and who reads it. docs/assets.md.

  tools/assets_map.py watch [--levels all] [--seeds 1] [--replays all] [--minutes 8] [--jobs 2] [--fresh]
        plays with the probe (tools/assets_probe.py build) and notes every byte of the ROM that is read, the instruction that read it and
        where a DMA sent it: build/assets/romwatch.npz; every call of an unpacker: build/assets/calls.txt. Adds to what is there; plays that
        were watched already are left out, so it can be run in pieces
  tools/assets_map.py          writes cfg/assets.d/*.txt (addresses, sizes, kinds, readers: no contents) and prints how much of the ROM is accounted for
  tools/assets_map.py --holes 64    lists the stretches of 64 bytes and more that nobody identified

A byte belongs to the first of: an instruction of the listing (build/disasm.json); a stretch that a reader of tools/assets.py follows from the game's
own tables; a stretch that a watched play read (kind by who read it and where it was sent); zeros; the rest is `open`."""
import argparse, glob, json, os, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game, assets_probe

SIZE = 0x400000
BUILD = os.path.join(game.ROOT, "build/assets")
WATCH = os.path.join(BUILD, "romwatch.npz")
CALLS = os.path.join(BUILD, "calls.txt")
CPU, DMA, HDMA = 1, 2, 4
HOOKS = "BB8632:3,BB862F:3,BB861E:3,BB8615:3,BB8A6F:3,BB8A73:2,B79D35:3"      # the unpackers: docs/compression.md
LEVELS = list(range(161))


def load_watch():
    if not os.path.exists(WATCH): return np.zeros(SIZE, np.uint8), np.full(SIZE, 0xFFFFFFFF, np.uint32), np.zeros(SIZE, np.uint8), []
    z = np.load(WATCH)
    return z["who"], z["reader"], z["sent"], list(z["runs"])


def load_calls():
    return set(open(CALLS).read().splitlines()) if os.path.exists(CALLS) else set()


def plays(levels, seeds, replays, frames):
    """-> [(name, environment, arguments behind the ROM)]"""
    out = []
    lo, _, hi = seeds.partition("-")
    for s in range(int(lo), int(hi or lo) + 1):
        for l in (LEVELS if levels == "all" else [int(x) for x in levels.split(",") if x]):
            out.append(("level %d seed %d" % (l, s), dict(FRAMES=str(frames), LEVEL=str(l), SEED=str(s), RIGHT="1"), []))
        if levels == "all": out.append(("attract %d" % s, dict(FRAMES="12000"), []))
    for p in sorted(glob.glob(os.path.join(game.ROOT, "build/lockstep/*.replay"))):
        n = os.path.basename(p)[:-7]
        if replays == "all" or n in replays.split(","): out.append(("replay " + n, {}, [p]))
    # recordings in English played again with the language byte written (POKE 0 6D6 01 behind the LEVEL line): what they read of the French texts is read in a play,
    # though the pads were recorded for the English one, so the play may go another way after the first text
    for p in sorted(glob.glob(os.path.join(BUILD, "french/*.replay"))):
        n = os.path.basename(p)[:-7]
        if replays == "all" or n in replays.split(","): out.append(("replay " + n, {}, [p]))
    return out


def watch(a):
    exe = assets_probe.need()
    who, reader, sent, runs = (np.zeros(SIZE, np.uint8), np.full(SIZE, 0xFFFFFFFF, np.uint32), np.zeros(SIZE, np.uint8), []) if a.fresh else load_watch()
    calls = set() if a.fresh else load_calls()
    jobs = [j for j in plays(a.levels, a.seeds, a.replays, a.frames) if j[0] not in runs]
    began, done, failed = time.time(), 0, []
    clean = {k: v for k, v in os.environ.items() if k not in ("FRAMES", "LEVEL", "SEED", "RIGHT", "NATIVE", "HASH_EVERY")}

    def one(job):
        name, env, behind = job
        if time.time() - began > a.minutes * 60: return name, None, None, "not begun"
        with tempfile.NamedTemporaryFile(dir=BUILD, prefix="watch") as f:
            try:
                p = subprocess.run(["nice", exe, "--parity", assets_probe.ROM] + behind, env=dict(clean, **env, PROBE_WATCH=f.name, PROBE_HOOKS=HOOKS),
                                   capture_output=True, text=True, timeout=300)
            except subprocess.TimeoutExpired: return name, None, None, "time limit"
            rec = np.fromfile(f.name, np.uint32).reshape(-1, 4)
            return name, rec, [l for l in p.stdout.splitlines() if l.startswith("U ")], "" if p.returncode == 0 else "ended with %d: %s" % (p.returncode, p.stderr.strip()[:200])
    with ThreadPoolExecutor(a.jobs) as ex:
        for name, rec, lines, err in ex.map(one, jobs):
            if err == "not begun": continue
            if rec is None or not len(rec): failed.append((name, err or "nothing was read")); print("  %s: %s" % (name, err or "nothing was read")); continue
            if err: print("  %s: %s (what it read until then is kept)" % (name, err))
            at = np.repeat(rec[:, 0], rec[:, 1]) + (np.arange(int(rec[:, 1].sum()), dtype=np.uint32) - np.repeat(np.cumsum(rec[:, 1]) - rec[:, 1], rec[:, 1])).astype(np.uint32)
            w, r = np.repeat(rec[:, 2], rec[:, 1]), np.repeat(rec[:, 3], rec[:, 1])
            new = int((who[at] == 0).sum())
            who[at] |= (w & 0xFF).astype(np.uint8)
            reader[at] = np.minimum(reader[at], r)
            by_dma = (w & DMA) > 0
            sent[at[by_dma]] = (w[by_dma] >> 8).astype(np.uint8)
            calls.update(lines)
            runs.append(name); done += 1
            if new: print("  %s: %d bytes new" % (name, new), flush=True)
    os.makedirs(BUILD, exist_ok=True)
    np.savez_compressed(WATCH, who=who, reader=reader, sent=sent, runs=np.array(runs))
    open(CALLS, "w").write("\n".join(sorted(calls)) + "\n")
    left = len(jobs) - done - len(failed)
    print("%d plays now, %d in all, %d failed, %d still to do; bytes of the ROM read so far: %d (%d by the CPU, %d by DMA, %d by HDMA); %d different calls of unpackers"
          % (done, len(runs), len(failed), left, (who > 0).sum(), (who & CPU > 0).sum(), (who & DMA > 0).sum(), (who & HDMA > 0).sum(), len(calls)))


COLOURS = os.path.join(BUILD, "colours.npz")


def load_colours():
    """-> ({(CRC-32 of a tile, bits a dot, CRC-32 of its colours): how often}, {CRC-32: the colours' bytes}, [plays])"""
    if not os.path.exists(COLOURS): return {}, {}, []
    z = np.load(COLOURS)
    seen = {(int(t), int(b), int(c)): int(n) for (t, b, c), n in zip(z["keys"], z["counts"])}
    return seen, {int(k): bytes(v[:n]) for k, v, n in zip(z["set_keys"], z["set_bytes"], z["set_sizes"])}, list(z["runs"])


def colours(a):
    """plays as `watch` does, with PROBE_COLOURS: which tile was shown with which colours, and with how many bits a dot"""
    exe = assets_probe.need()
    seen, sets, runs = ({}, {}, []) if a.fresh else load_colours()
    jobs = [j for j in plays(a.levels, a.seeds, a.replays, a.frames) if j[0] not in runs]
    began, done, failed = time.time(), 0, 0
    clean = {k: v for k, v in os.environ.items() if k not in ("FRAMES", "LEVEL", "SEED", "RIGHT", "NATIVE", "HASH_EVERY")}

    def one(job):
        name, env, behind = job
        if time.time() - began > a.minutes * 60: return name, None
        with tempfile.NamedTemporaryFile(dir=BUILD, prefix="colours") as f:
            try: subprocess.run(["nice", exe, "--parity", assets_probe.ROM] + behind, env=dict(clean, **env, PROBE_COLOURS=f.name), capture_output=True, text=True, timeout=300)
            except subprocess.TimeoutExpired: pass      # what it wrote at its end is missing then
            return name, open(f.name).read()
    with ThreadPoolExecutor(a.jobs) as ex:
        for name, text in ex.map(one, jobs):
            if text is None: continue
            if not text: failed += 1; print("  %s: nothing was written" % name); continue
            for line in text.splitlines():
                f = line.split()
                if f[0] == "C": sets[int(f[1], 16)] = bytes.fromhex(f[2])
                else:
                    k = (int(f[1], 16), int(f[2]), int(f[3], 16))
                    seen[k] = seen.get(k, 0) + int(f[4])
            runs.append(name); done += 1
    os.makedirs(BUILD, exist_ok=True)
    sb = np.zeros((len(sets), 30), np.uint8)
    for i, v in enumerate(sets.values()): sb[i, :len(v)] = list(v)
    np.savez_compressed(COLOURS, keys=np.array(list(seen), np.int64).reshape(-1, 3), counts=np.array(list(seen.values()), np.int64), set_keys=np.array(list(sets), np.int64),
                        set_bytes=sb, set_sizes=np.array([len(v) for v in sets.values()], np.int64), runs=np.array(runs))
    print("%d plays now, %d in all, %d failed, %d still to do; %d pairs of tile and colours, %d sets of colours" % (done, len(runs), failed, len(jobs) - done - failed, len(seen), len(sets)))


def main():
    ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
    ap.add_argument("what", nargs="?", choices=["watch", "colours"])
    ap.add_argument("--levels", default="all"); ap.add_argument("--seeds", default="1"); ap.add_argument("--replays", default="all")
    ap.add_argument("--frames", type=int, default=3400); ap.add_argument("--minutes", type=float, default=8); ap.add_argument("--jobs", type=int, default=2)
    ap.add_argument("--fresh", action="store_true"); ap.add_argument("--holes", type=int)
    a = ap.parse_args()
    if a.what == "watch": return watch(a)
    if a.what == "colours": return colours(a)
    import assets_account
    assets_account.main(a)


if __name__ == "__main__":
    main()
