#!/usr/bin/env python3
"""Compares the program's pictures with the original's in Mesen2, every pixel, at the same logic frames.

  tools/check_video.py [--scenes title,levels:0-9,attract,random] [--every 20] [--frames 3600] [--seeds 1] [--exe ...] [--jobs 2]

Scenes: a name from cfg/scenarios.json, those with SRAM_FROM excepted (with STEPS, TOUR or RULE: their writes are given to the program as tools/pclockstep.py does; <name>:<n> for one called "<name>:n");
level:<n> (a new game sent to that level, input leaning right); levels:<a>-<b> (of the 161); title (no input, from power-on: logos, title); intro (the first frames of a new game, seed's input).
Mesen runs the ROM (tools/lua/video.lua), the program follows the pads the game read (parity mode, with its pictures in the console's order).
Mesen's pictures are kept in build/video_ref/, so after a change of the program only the program runs again; --fresh makes them anew.
Every pixel of 256 x 224 (512 x 224 if either side has hi-res lines) is compared; the black rows that Mesen puts above and below must be black.
A picture that is missing on one side counts as different, except those of the last logic frame,
for which the run can end too early: their number is printed.
What differs is written to build/scratch/video/diff/ as PNG. Exit code 1 if anything differs, or if nothing was compared."""
import argparse, hashlib, json, os, re, shutil, subprocess, sys, tempfile, zlib
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mesen, rgbpng
from cdl import SCENARIOS
from pclockstep import two_pads, tour

ROOT = mesen.ROOT
REF = os.path.join(ROOT, "build/video_ref")
DIFF = os.path.join(ROOT, "build/scratch/video/diff")
PROBE = os.path.join(ROOT, "tools/lua/video.lua")
STEPS = os.path.join(ROOT, "tools/lua/steps.lua")
LEVELS = list(range(161))


def settings(scene, a):
    """what the scene sets in the prelude; from which logic frame pictures are taken; how many video frames"""
    if scene.startswith("level:"):
        return {"LEVEL": int(scene[6:], 0), "RIGHT": 1}, a.start if a.start >= 0 else 1500, a.frames or 3600
    if scene == "title": return {"INPUT": 0}, max(a.start, 0), a.frames or 1300
    if scene == "intro": return {}, max(a.start, 0), a.frames or 2600
    kind, _, n = scene.partition(":")
    cfg = dict(SCENARIOS[kind + ":n"], LEVEL=int(n, 0)) if n else dict(SCENARIOS[scene])
    cfg.pop("ABOUT", None)
    limit = cfg.pop("LIMIT", 30000)
    frames = a.frames or (limit if "STEPS" in cfg else 4000)
    if "TOUR" in cfg: frames = tour(cfg)                # puts WRITES in place of TOUR
    if "RULE" in cfg: frames = max(frames, cfg.pop("FRAMES", 0))
    return cfg, max(a.start, 0), frames


def original(scene, seed, a):
    """-> pads, {(logic frame, how many pictures later): (width, rgb of 224 rows, hash)}, logic frames"""
    cfg, start, frames = settings(scene, a)
    cfg = dict(cfg, SHOT_FROM=start, SHOT_EVERY=a.every, SHOT_SPAN=a.span,
               WAITS=",".join("%06X" % x for x in json.load(open(a.logic_done))))
    lua = {k: (json.dumps(v) if isinstance(v, str) else v) for k, v in cfg.items()}      # as tools/pclockstep.py: a RULE has quotes and line ends ('"%s"' made Lua that does not read, and Mesen ran to its time limit)
    probe = open(PROBE).read()
    if "STEPS" in cfg:                                  # a scenario with steps of parity's: their script runs behind ours
        while "@" in cfg["STEPS"]: cfg["STEPS"] = re.sub(r"@(\w+)", lambda m: SCENARIOS[m.group(1)]["STEPS"], cfg["STEPS"])
        if "SRAM_FROM" in cfg: sys.exit("%s: a scenario with battery memory from another one is not supported here" % scene)
        lua.update(STEPS=json.dumps(cfg["STEPS"]), INPUT=0)
        probe += open(STEPS).read()
    if "WRITES" in cfg: probe += open(os.path.join(ROOT, "tools/lua/writes.lua")).read()
    if "RULE" in cfg: probe += open(os.path.join(ROOT, "tools/lua/rule.lua")).read()
    key = hashlib.sha1((repr((scene, seed, frames, sorted(lua.items()))) + probe + open(mesen.PRELUDE).read()).encode()).hexdigest()[:16]
    path = os.path.join(REF, "%s_%d_%s.z" % (scene.replace(":", ""), seed, key))
    m = two_pads() if cfg.get("PADS") == 2 else mesen
    if a.fresh or not os.path.exists(path):
        with tempfile.NamedTemporaryFile("w", suffix=".lua") as f:
            f.write(probe); f.flush()
            out = m.run(f.name, seed, frames, lua, timeout=max(100, frames // 25))
        if "STEPS" in cfg and "\nSTEPS DONE " not in out and "\nSTEPFAIL" not in out and "\nLOGIC " in out: sys.exit("%s seed %d: --frames ended before the steps did" % (scene, seed))
        if ("\nSTEPS DONE " if "STEPS" in cfg else "\nLOGIC ") not in out:
            sys.exit("%s seed %d: Mesen did not reach the end: %s" % (scene, seed, "; ".join(l for l in out.split("\n") if re.match("STEP|SAY|LUAERR|LOGIC", l))[-600:] or "nothing printed"))
        os.makedirs(REF, exist_ok=True)
        open(path + ".tmp%d" % os.getpid(), "wb").write(zlib.compress(out.encode(), 1))
        os.replace(path + ".tmp%d" % os.getpid(), path)
    joys, pokes, pics, logic, cur, pad2 = [], [], {}, 0, None, 0
    for l in zlib.decompress(open(path, "rb").read()).decode().split("\n"):
        if l[:2] == "R ": cur[1].append(bytes.fromhex(l[2:]))
        elif l == "=": cur[1].append(cur[1][-1])
        elif l[:4] == "JOY ": joys.append("J " + l[4:])
        elif l[:5] == "JOY2 ":                              # what the game really got from port 2 (steps.lua), for the reads of port 1 before it
            while pad2 < len(joys): joys[pad2] = joys[pad2][:7] + l[5:]; pad2 += 1
        elif l[:3] == "LP ": pokes.append(l)
        elif l[:5] == "SHOT ":
            f = l.split()
            cur = (int(f[2]), [], f[4])
            pics[int(f[1]), int(f[5])] = cur
        elif l[:6] == "LOGIC " or l[:11] == "STEPS DONE ": logic = int(l.split()[-1])
    done = {}
    for n, (w, rows, h) in pics.items():
        twice = 2 if w == 512 else 1                    # hi-res pictures have every row twice
        assert len(rows) == 239 * twice, (n, len(rows))
        if twice == 2 and any(rows[i] != rows[i + 1] for i in range(0, 478, 2)): sys.exit("%s: picture %d_%d is interlaced" % ((scene,) + n))
        rows = rows[::twice]
        if any(any(r) for r in rows[:7] + rows[231:]): sys.exit("%s: picture %d_%d has something outside its 224 rows" % ((scene,) + n))
        done[n] = (w, b"".join(rows[7:231]), h)
    return pokes + joys, done, logic


def program(scene, seed, a, joys, logic, wanted, folder):
    cfg, start, _ = settings(scene, a)
    replay = os.path.join(folder, "replay.txt")
    pokes = ["POKE %d %s %s" % (cfg.get("POKE_FROM", 0), *kv.split("=")) for kv in cfg.get("POKES", "").split(",") if "=" in kv]
    open(replay, "w").write("\n".join(["LOGIC %d" % (logic - (a.span == 1)), "LEVEL %d" % cfg.get("LEVEL", -1)] + pokes + ["CONTROLLERS %d" % cfg.get("PADS", 1)] + joys) + "\n")
    env = dict(os.environ, SHOT_DIR=folder, SHOT_SPAN=str(a.span))
    if len(wanted) <= 256: env["SHOT_AT"] = ",".join(map(str, wanted))      # main.c has room for so many
    elif a.span == 1: env["SHOT_EVERY"] = str(a.every)
    else: sys.exit("%s: more than 256 places with --span: use a larger --every" % scene)
    try: p = subprocess.run([a.exe, "--parity", mesen.ROM, replay], capture_output=True, text=True, env=env, timeout=400)
    except subprocess.TimeoutExpired:                   # it stops at the original's last logic frame, even where that one hangs
        return None, "the program did not come to its end (a wait that --logic-done does not have?)"
    state = {}
    for l in p.stdout.splitlines():
        if l.startswith("LS "): f = l.split(); state[int(f[1])] = f[3]
    return state, p.stderr


def wide(b):                                            # 256 -> 512
    return b"".join(b[i:i + 3] * 2 for i in range(0, len(b), 3))


def scene_check(scene, seed, a):
    joys, ref, logic = original(scene, seed, a)
    folder = tempfile.mkdtemp(prefix="shots_", dir=os.path.join(ROOT, "build/scratch/video"))
    try:
        state, err = program(scene, seed, a, joys, logic, sorted({n for n, k in ref}), folder)
        stuck, state = state is None, state or {}
        same, missing, wrong, hires, colors, last = 0, 0, [], 0, 0, max(ref)[0] if ref else 0
        for n, k in sorted(ref):
            w, m, h = ref[n, k]
            name = "%d_%d" % (n, k) if k else str(n)
            path = os.path.join(folder, name + ".ppm")
            if not os.path.exists(path):
                if n != last or a.span > 1 and not k: wrong.append((name, -1, ""))
                else: missing += 1
                continue
            pw, ph, pc = rgbpng.read_ppm(open(path, "rb").read())
            if ph != 224: sys.exit("the program's picture has %d rows" % ph)
            if pw != w:
                if pw == 256: pc = wide(pc)
                else: m = wide(m)
                w = 512
            hires += w == 512
            colors += len(set(m)) > 2                   # not a blank screen
            if m == pc: same += 1; continue
            bad = [i // 3 for i in range(0, len(m), 3) if m[i:i + 3] != pc[i:i + 3]]
            rows = sorted({i // w for i in bad})
            wrong.append((name, len(bad), "rows %d-%d%s" % (rows[0], rows[-1], "" if state.get(n) == h else ", and the game's memory differs")))
            os.makedirs(DIFF, exist_ok=True)
            tag = os.path.join(DIFF, "%s_%d_%s_" % (scene.replace(":", ""), seed, name))
            rgbpng.write_png(tag + "mesen.png", w, 224, m); rgbpng.write_png(tag + "pc.png", w, 224, pc)
    finally:
        shutil.rmtree(folder)
    if stuck: wrong.append((str(logic), -1, ""))           # counts as a difference, whatever pictures there are
    msg = "%-10s seed %d: %4d pictures equal, %3d different (%d hi-res, %d not blank)" % (scene, seed, same, len(wrong), hires, colors)
    if missing: msg += ", %d after the program's end not compared" % missing
    if wrong: msg += "\n    " + "; ".join("%s: %s" % (n, "no picture" if k < 0 else "%d pixels, %s" % (k, r)) for n, k, r in wrong[:6]) + (" ..." if len(wrong) > 6 else "")
    if wrong and err.strip(): msg += "\n    " + err.strip()[-300:]
    return same, len(wrong), msg


def main():
    ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
    ap.add_argument("--scenes", default="title,level:3,level:10,level:27")
    ap.add_argument("--every", type=int, default=20, help="a picture every so many logic frames")
    ap.add_argument("--span", type=int, default=1, help="also the pictures that follow, this many in all, whether the logic runs or not (loading)")
    ap.add_argument("--start", type=int, default=-1, help="from this logic frame on (levels: 1500, shortly before a level has loaded)")
    ap.add_argument("--frames", type=int, default=0, help="video frames (levels 3600, intro 2600, title 1300, others 4000)")
    ap.add_argument("--seeds", default="1")
    ap.add_argument("--jobs", type=int, default=2)
    ap.add_argument("--fresh", action="store_true")
    ap.add_argument("--exe", default=os.path.join(ROOT, "build/pc/dkc3_headless"))
    ap.add_argument("--logic-done", default=os.path.join(ROOT, "build/logic_done.json"), help="where a frame's logic ends, as the program was built with it (tools/recomp.py)")
    a = ap.parse_args()
    a.exe = os.path.abspath(a.exe)
    scenes = []
    for s in a.scenes.split(","):
        if s.startswith("levels:"):
            lo, _, hi = s[7:].partition("-")
            scenes += ["level:%d" % n for n in LEVELS if int(lo) <= n <= int(hi or lo)]
        else: scenes.append(s)
    mesen.ensure_controller()
    os.makedirs(os.path.join(ROOT, "build/scratch/video"), exist_ok=True)
    same = wrong = 0
    with ThreadPoolExecutor(a.jobs) as ex:
        for s, w, msg in ex.map(lambda j: scene_check(j[0], j[1], a), [(sc, s) for sc in scenes for s in mesen.parse_seeds(a.seeds)]):
            print(msg, flush=True)
            same += s; wrong += w
    print("%d pictures equal, %d different" % (same, wrong))
    sys.exit(0 if same and not wrong else 1)


if __name__ == "__main__":
    main()
