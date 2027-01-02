#!/usr/bin/env python3
"""What a hand should feel in a recording, counted in the game's memory apart from the program: dkc3_headless prints the bytes (PEEK) after each frame of logic, and the
rules of docs/frontend.md ("Rumble") are applied here, written anew and apart from pc/src/game_front.c. tools/check_window.py's test `rumble` holds the counts.
tools/rumble_count.py [--video] <recording or file> ...   prints  <name> {event: [frames of logic, or with --video the pictures' numbers]}"""
import subprocess, sys, os, json
T = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HEADLESS = os.environ.get("HEADLESS", T + "/build/pc/dkc3_headless")
WATCH = dict(mode=(0x4E, 3), demo=(0x523, 2), level=(0xC0, 2), flags=(0x5AF, 2), s1=(0x878 + 0x38, 1), s2=(0x8E6 + 0x38, 1), mount=(0x7C, 2), b1=(0x1494, 2), b2=(0x14E6, 2),
             hits=(0x1B75, 2), shx=(0x4B2, 2), shy=(0x4B4, 2), active=(0x4F9, 2), water=(0x50F, 2), k1=(0x878, 0x30), k2=(0x8E6, 0x30))
def frames(name):
    env = dict(os.environ, PEEK=",".join("%x:%d" % v for v in WATCH.values()))
    path = name if os.path.exists(name) else T + "/build/lockstep/%s_1.replay" % name        # a name in build/lockstep, or a file
    out = subprocess.run([HEADLESS, T + "/baserom/game.sfc", path], capture_output=True, text=True, env=env, timeout=600).stdout
    for l in out.splitlines():
        if not l.startswith("F "): continue
        _, n, video, h = l.split()
        raw, at, v = bytes.fromhex(h), 0, {"n": int(n), "video": int(video)}
        for k, (a, size) in WATCH.items():
            v[k] = raw[at:at + size] if size > 3 else int.from_bytes(raw[at:at + size], "little"); at += size
        yield v
def signed(x): return x - 0x10000 if x & 0x8000 else x
def word(b, at): return b[at] | b[at + 1] << 8
def events(name, video=False):
    found, old, top, who = {}, None, None, None
    def felt(what, n): found.setdefault(what, []).append(f["video"] if video else n)
    for f in frames(name):
        in_level = f["mode"] == 0xB38076 and f["demo"] == 0
        if not in_level: old = None; continue
        kong = f["k2"] if f["active"] == 0x8E6 else f["k1"]
        y, stands, rises = signed(word(kong, 0x16)), kong[0x28] & 1, signed(word(kong, 0x2E)) < 0
        if old is None or who != f["active"]: top = y
        if old is not None:
            entered = lambda s: any(f[k] == s and old[k] != s for k in ("s1", "s2"))
            if f["flags"] & 0x2000 and not old["flags"] & 0x2000: felt("life lost", f["n"])
            elif entered(0x36) or entered(0x5E): felt("Kong lost", f["n"])
            elif old["mount"] and not f["mount"] and (f["b1"] > old["b1"] or f["b2"] > old["b2"]): felt("animal lost", f["n"])
            elif entered(0x21) or entered(0x31): felt("thrown back", f["n"])
            elif 29 <= f["level"] <= 36 and f["hits"] + 1 == old["hits"]: felt("boss hit", f["n"])
            elif entered(0x1D): felt("barrel", f["n"])
            elif max(f["shx"], f["shy"]) > max(old["shx"], old["shy"]) and max(f["shx"], f["shy"]) >= 0x200: felt("ground shakes", f["n"])
            elif stands and who == f["active"] and y - top >= 176 and not (signed(f["water"]) >= 0 and y >= signed(f["water"])): felt("hard landing", f["n"])
        if stands or rises or y < top: top = y
        old, who = f, f["active"]
    return found
if __name__ == "__main__":
    for name in [a for a in sys.argv[1:] if a != "--video"]:
        try: print(name, json.dumps(events(name, "--video" in sys.argv)), flush=True)
        except Exception as e: print(name, "FAILED", e, flush=True)
