#!/usr/bin/env python3
# taken over from https://github.com/cdakotabrown/umihara-kawase, commit b417c6f (MIT, licences/umihara-kawase.txt)
"""Run Lua scripts in headless Mesen2 with the shared seeded random-input prelude.

  tools/mesen.py <script.lua> [--seeds 1-4] [--frames 20000] [--set NAME=VALUE ...]

Prints each seed's stdout with a "SEED <n>" header line. As a library: run(script, seed, frames, extra)
returns stdout text, and run_many() runs seeds in parallel."""
import argparse, contextlib, fcntl, glob, json, os, subprocess, sys, tempfile, time, uuid
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game

ROOT = game.ROOT
MESEN = os.path.join(ROOT, "tools/mesen/Mesen")
ROM = os.path.join(game.DIR, game.ROM)
PRELUDE = os.path.join(ROOT, "tools/lua/random_input.lua")

HOME = os.path.join(ROOT, "tools/src/Mesen2/bin/linux-x64/Release")   # Mesen's own folder: with a settings.json beside it, it is "portable"
LINKS = os.path.join(game.DIR, "build/run")

def ensure_controller():
    """Settings of this project alone, beside the Mesen that was built here (the ones in ~/.config belong to the whole user and are only
    read, once, as a start). Mesen's default has no SNES controller plugged in, which makes emu.setInput a silent no-op, fills RAM randomly
    at power-on, which makes runs differ, and skips frames when it runs fast, which leaves stale pictures."""
    cfg = os.path.join(HOME, "settings.json")
    if not os.path.exists(cfg):
        old = os.path.expanduser("~/.config/Mesen2/settings.json")
        # nobody has used Mesen on this computer: only what is set below; Mesen takes its defaults for the rest
        d = json.load(open(old, encoding="utf-8-sig")) if os.path.exists(old) else {"Snes": {"Port1": {}, "Port2": {}}}
        for k in d.get("Preferences", {}):          # no folder of the user's, whatever they chose
            if k.startswith("Override") and k.endswith("Folder"):
                d["Preferences"][k] = False
        if "RecentFiles" in d: d["RecentFiles"] = {"Items": []} if isinstance(d["RecentFiles"], dict) else []     # a wrong type here: Mesen drops the whole file
    else:
        d = json.load(open(cfg, encoding="utf-8-sig"))
    before = json.dumps(d)
    d["Snes"]["Port1"]["Type"] = "SnesController"
    d["Snes"]["RamPowerOnState"] = "AllZeros"
    d["Snes"]["EnableRandomPowerOnState"] = False
    d["Snes"]["DisableFrameSkipping"] = True
    if json.dumps(d) != before or not os.path.exists(cfg):
        tmp = cfg + ".tmp%d" % os.getpid()
        json.dump(d, open(tmp, "w", encoding="utf-8"), indent=2)
        os.replace(tmp, cfg)
        print("Mesen config written: " + os.path.relpath(cfg, ROOT), file=sys.stderr)

@contextlib.contextmanager
def private_rom(rom):
    """A link to the ROM with a name of its own for one run. Mesen names battery RAM and coverage log after the ROM's file and loads them
    again at the next start: with one name for all, a run would depend on the runs before it and beside it."""
    name = "run-%s" % uuid.uuid4().hex
    os.makedirs(LINKS, exist_ok=True)
    link = os.path.join(LINKS, name + ".sfc")
    os.symlink(os.path.abspath(rom), link)
    try:
        yield link
    finally:
        for p in [link] + glob.glob(os.path.join(HOME, "*", name + "*")):
            os.unlink(p)

@contextlib.contextmanager
def slot():
    """Wait for one of MESEN_SLOTS (default 6) machine-wide places, so parallel tools don't exhaust memory."""
    n = int(os.environ.get("MESEN_SLOTS", "6"))
    files = [open(os.path.join("/tmp", "mesen-slot-%d-%d" % (os.getuid(), k)), "w") for k in range(n)]
    try:
        while True:
            for f in files:
                try:
                    fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
                    yield
                    return
                except BlockingIOError:
                    pass
            time.sleep(0.1)
    finally:
        for f in files:
            f.close()

def run(script, seed=1, frames=20000, extra=None, timeout=None, rom=None):
    head = f"SEED={seed}\nFRAMES={frames}\n" + "".join(f"{k}={v}\n" for k, v in (extra or {}).items())
    src = head + open(PRELUDE).read() + "\n" + open(script).read()
    with tempfile.NamedTemporaryFile("w", suffix=".lua", delete=False) as f:
        f.write(src)
    env = dict(os.environ, DOTNET_ROOT=os.path.join(ROOT, "tools/dotnet"))
    timeout = timeout or max(60, frames // 300 + 60)
    try:
        with slot(), private_rom(rom or ROM) as link:
            p = subprocess.run([MESEN, "--testrunner", f"--timeout={timeout}", link, f.name],
                               capture_output=True, text=True, env=env)
    finally:
        os.unlink(f.name)
    for line in p.stdout.splitlines():
        if line.startswith("LUAERR"):
            print(f"seed {seed}: {line}", file=sys.stderr)
            break
    if "[CPU] Uninit" in p.stdout:                # Mesen's own remarks, millions of them
        return "".join(l for l in p.stdout.splitlines(True) if not l.startswith("[CPU] Uninit"))
    return p.stdout

def parse_seeds(s):
    lo, _, hi = s.partition("-")
    return range(int(lo), int(hi or lo) + 1)

def run_many(script, seeds, frames, extra=None, jobs=None):
    ensure_controller()
    with ThreadPoolExecutor(jobs or os.cpu_count()) as ex:
        return list(zip(seeds, ex.map(lambda s: run(script, s, frames, extra), seeds)))

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("script")
    ap.add_argument("--seeds", default="1")
    ap.add_argument("--frames", type=int, default=20000)
    ap.add_argument("--set", action="append", default=[])
    a = ap.parse_args()
    extra = dict(kv.split("=", 1) for kv in a.set)
    for seed, out in run_many(a.script, parse_seeds(a.seeds), a.frames, extra):
        print(f"SEED {seed}")
        sys.stdout.write(out)

if __name__ == "__main__":
    main()
