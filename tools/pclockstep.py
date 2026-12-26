#!/usr/bin/env python3
"""Compares the PC program (build/pc/dkc3_headless) with the original in Mesen, logic frame by logic frame. After snes-libble (same author).

  tools/pclockstep.py [--scenario random,attract,level:27] [--seeds 1-2] [--frames 4000] [--shots every:200] [--jobs 4]

Mesen runs the ROM with tools/lua/lockstep.lua. The joypad values the game read become a replay file; the program follows it and prints the same
fingerprints: all of low WRAM (the stack included) after every logic frame; the rest of WRAM, VRAM, CGRAM, OAM and SRAM every 30. NOTHING is
left out. The beam position at the end of the logic is compared, too. Mesen's logs are kept in build/lockstep/, tied to scenario, seed, length
and the probe's text, so that after a change in the program only the program runs again.
A scenario is a name from cfg/scenarios.json, or level:<n> (a new game sent to that level, input leaning right), or <name>:<n> for one that is
called "<name>:n" there: the new game goes to level n, then its steps.
Scenarios with STEPS (tools/lua/steps.lua) must get to their last step, otherwise they FAIL; --frames is only a limit for them (at least 30000).
RULE, FRAMES: Lua that writes to memory when something is reached (tools/lua/rule.lua). TOUR, STEP, FIRST: jumps from place to place of the map (tour() here), TAPS, PERIOD, HOLD: buttons during them (tools/lua/writes.lua); --frames does not count for them.
SRAM_FROM names the scenario whose battery memory at its end is there at the start; PADS 2 plugs a second pad in; LIMIT: video frames that
it may take (default 30000).
--apu N: every N video frames, when line 225 begins (tools/lua/apu_log.lua), also the sound CPU's memory, all 128 registers of the sound chip and the
echo buffer. A difference there, a sample the program lacks, or no sample at all, is a FAIL like any other (dkc1's rule)."""
import argparse, glob, hashlib, importlib.util, json, os, re, shutil, subprocess, sys, uuid
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mesen
from cdl import SCENARIOS

ROOT = mesen.ROOT
LOGS = os.environ.get("LOCK_DIR") or os.path.join(ROOT, "build/lockstep")       # LOCK_DIR: logs and replays of a private trial
APU_LUA = os.environ.get("APU_LOG_LUA") or os.path.join(ROOT, "tools/lua/apu_log.lua")      # APU_LOG_LUA: a trial version of the probe
PROBE = os.path.join(ROOT, "tools/lua/lockstep.lua")
STEPS = os.path.join(ROOT, "tools/lua/steps.lua")
WAITS = os.path.join(ROOT, "build/logic_done.json")
AREAS = ["low WRAM", "WRAM $7E2000+", "VRAM", "CGRAM", "OAM", "SRAM"]


def settings(sc):
    kind, _, n = sc.partition(":")
    if kind == "level": return {"LEVEL": int(n, 0), "RIGHT": 1}
    if n: return dict(SCENARIOS[kind + ":n"], LEVEL=int(n, 0))
    return dict(SCENARIOS[sc])


def tour(cfg):
    """TOUR (map and what lies in it) -> the writes for tools/lua/writes.lua and the video frames it needs. One target every STEP logic frames from FIRST on:
    a<area>.<place>  a part of the map ($B4B087)      s<screen>.<bear>  a screen inside a place ($B4807B)      w<hex address>=<hex word>  with the next target.
    The jumps are not possible in the game; both sides make the same. Before the map has loaded (logic frame 1516 with seed 1) a jump kills the sound driver: docs/TRAPS.md."""
    at, step, lines, now = cfg.pop("FIRST", 1700), cfg.pop("STEP", 420), [], []
    def word(a, v): now.append("%X=%02X" % (a, v & 255)); now.append("%X=%02X" % (a + 1, v >> 8))
    for t in cfg.pop("TOUR").split():
        if t[0] == "w": word(*(int(x, 16) for x in t[1:].split("="))); continue
        n, _, m = t[1:].partition("."); n, m = int(n), int(m or 0)
        if t[0] == "s": word(0x5E3, n * 2 | m << 8); mode = 0xB4807B
        else: word(0x5E3, 0); word(0x5E5, n); word(0x5E7, m); word(0x5E9, n + 1); mode = 0xB4B087
        word(0x4E, mode & 0xFFFF); now.append("50=%02X" % (mode >> 16))
        lines.append("%d:%s" % (at, ",".join(now))); now = []; at += step
    cfg["WRITES"] = " ".join(lines)
    return at * 13 // 10 + 600


def two_pads():
    """tools/mesen.py for a second Mesen (hard links, settings of its own) that has a pad in port 2"""
    home = os.path.join(ROOT, "build/mesen2p")
    spec = importlib.util.spec_from_file_location("mesen_two_pads", mesen.__file__)
    m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
    m.HOME, m.MESEN = home, os.path.join(home, "Mesen")
    cfg = os.path.join(home, "settings.json")
    if not os.path.exists(cfg):
        part = home + ".tmp%d" % os.getpid()
        shutil.copytree(mesen.HOME, part, copy_function=os.link, ignore=shutil.ignore_patterns("settings.json", "run-*", "*.tmp*"))
        d = json.load(open(os.path.join(mesen.HOME, "settings.json"), encoding="utf-8-sig"))
        d["Snes"]["Port2"]["Type"] = "SnesController"
        json.dump(d, open(os.path.join(part, "settings.json"), "w", encoding="utf-8"), indent=2)
        try: os.rename(part, home)
        except OSError: shutil.rmtree(part)                 # another thread was faster
    return m


# Mesen got to the last frame asked for: without this line a log that ends early was cut off (time limit, crash) and says nothing about the game
END_MARK = """
local say, said = print, {LS = 0, TM = 0, JOY = 0, LP = 0}
function print(t)
  local k = string.match(t, "^%u+")
  if said[k] then said[k] = said[k] + 1 end
  say(t)
end
emu.addEventCallback(function()
  if frame == FRAMES - 1 then print("LOGEND " .. frame .. " LS " .. said.LS .. " TM " .. said.TM .. " JOY " .. said.JOY .. " LP " .. said.LP) end
end, emu.eventType.endFrame)
"""


def lost_lines(out):
    """Mesen's output can lose lines (tour thc, 2026-12-24: LS and TM of one frame, 1 log of 221). Such a log says nothing: it is made again. -> what is missing, or ''"""
    ls = [int(l.split()[1]) for l in out.splitlines() if re.match(r"LS \d+ ", l)]
    gap = next((a + 1 for a, b in zip(ls, ls[1:]) if b != a + 1), None)
    if gap is not None: return "logic frame %d" % gap
    m = re.search(r"^LOGEND \d+ LS (\d+) TM (\d+) JOY (\d+) LP (\d+)", out, re.M)
    if not m: return ""                                      # an older log, or one of steps.lua
    for k, want in zip(("LS", "TM", "JOY", "LP"), m.groups()):
        have = len(re.findall(r"^%s " % k, out[:m.start()], re.M))
        if have != int(want): return "%d of %s lines %s" % (int(want) - have, want, k)
    return ""


def original(sc, seed, frames, extra=None):
    """Mesen's log, from build/lockstep/ if it is there"""
    cfg = dict(settings(sc), **(extra or {}))
    cfg["WAITS"] = ",".join("%06X" % a for a in json.load(open(WAITS)))
    cfg.pop("ABOUT", None)
    probe, m = open(PROBE).read(), mesen
    if "STEPS" in cfg:
        while "@" in cfg["STEPS"]: cfg["STEPS"] = re.sub(r"@(\w+)", lambda m: SCENARIOS[m.group(1)]["STEPS"], cfg["STEPS"])
        cfg["INPUT"] = 0
        probe += open(STEPS).read()
        frames = max(frames, cfg.pop("LIMIT", 30000))
        if "SRAM_FROM" in cfg:
            end = [l.split()[1] for l in original(cfg.pop("SRAM_FROM"), seed, frames).splitlines() if l.startswith("SRAMEND ")]
            cfg["SRAM_HEX"] = end[0] if end else "00" * 2048
    if "TOUR" in cfg: frames = tour(cfg); probe += open(os.path.join(ROOT, "tools/lua/writes.lua")).read()
    if "RULE" in cfg: frames = max(frames, cfg.pop("FRAMES", 0)); probe += open(os.path.join(ROOT, "tools/lua/rule.lua")).read()
    if "APU_LOG" in cfg:
        probe += open(APU_LUA).read()
        if os.environ.get("APU_POKE"): cfg["APU_POKE"] = os.environ["APU_POKE"]      # a constructed case: the same writes on both sides (main.c)
    if cfg.get("PADS") == 2: m = two_pads()
    lua = {k: (json.dumps(v) if isinstance(v, str) else v) for k, v in cfg.items()}
    key = hashlib.sha1((repr((sc, seed, frames, sorted(lua.items()))) + probe + open(mesen.PRELUDE).read()).encode()).hexdigest()[:16]
    path = os.path.join(LOGS, "%s_%d_%d_%s.log" % (sc.replace(":", ""), seed, frames, key))
    if os.path.exists(path) and lost_lines(open(path).read()): os.unlink(path)
    for again in range(3):
        if os.path.exists(path): break
        os.makedirs(LOGS, exist_ok=True)
        script = "%s.%s.lua" % (path[:-4], uuid.uuid4().hex[:8])     # two runs may want the same log at the same time
        open(script, "w").write(probe + END_MARK)
        out = m.run(script, seed, frames, lua, timeout=max(300, frames // 10) * (4 if cfg.get("APU_LOG", 99) < 10 else 1))    # the probe reads 64 KiB for each look
        os.unlink(script)
        if "STEPS" in cfg and not re.search(r"^(STEPS|STEPFAIL|LUAERR)", out, re.M): return out          # cut off: not kept
        if "STEPS" not in cfg and not re.search(r"^LOGEND", out, re.M): return out + "\nCUTOFF\n"                  # the same
        if lost_lines(out):
            print("%s seed %d: Mesen's log has lost %s, made again" % (sc, seed, lost_lines(out)), flush=True)
            if again == 2: return out + "\nCUTOFF\n"
            continue
        if "SRAM_HEX" in cfg: out += "\nSRAMSTART %s\n" % cfg["SRAM_HEX"]
        open(script + ".tmp", "w").write(out)
        os.replace(script + ".tmp", path)
    return open(path).read()


def program(exe, replay, env=None):
    p = subprocess.run([exe, "--parity", os.path.join(mesen.game.DIR, mesen.game.ROM), replay], capture_output=True, text=True,
                       env=dict(os.environ, **(env or {})), timeout=1200)
    return p.stdout, p.stderr


def beam(t):                    # Mesen's frame counter ticks at line 225, the program's at line 0: count lines from 225
    return (t[2] * 262 + (t[0] - 225) % 262) * 1364 + t[1]


def compare(sc, seed, frames, shots, exe, apu=0):
    extra, env = {}, {}
    if "TOUR" in settings(sc): frames = tour(settings(sc))
    if "RULE" in settings(sc): frames = max(frames, settings(sc).get("FRAMES", 0))
    tag = "%s_%d" % (sc.replace(":", ""), seed)
    if shots:
        shot_dir = os.path.join(ROOT, "build/lockstep/shots", tag)
        os.makedirs(shot_dir, exist_ok=True)
        for f in os.listdir(shot_dir):
            os.unlink(os.path.join(shot_dir, f))
        env["SHOT_DIR"] = shot_dir
        k = "SHOT_EVERY" if shots.startswith("every:") else "SHOT_AT"
        env[k] = shots[6:] if k == "SHOT_EVERY" else shots
        extra[k] = int(shots[6:]) if k == "SHOT_EVERY" else shots
    if apu: extra["APU_LOG"] = apu; env["APU_LOG"] = str(apu)
    out = original(sc, seed, frames, extra)
    spc = {l.split()[1]: l.split()[2:] for l in out.splitlines() if l.startswith("APU ")}
    ref, joys, tm, pics, writes, sram, end, said = [], [], {}, {}, [], [], "", []
    pad2 = 0
    for l in out.splitlines():
        f = l.split()
        if not f: continue
        if f[0] == "JOY": joys.append("J %s %s" % (f[1], f[2]))
        elif f[0] == "JOY2":                                  # what the game got from port 2 (steps.lua), for the reads of port 1 before it
            while pad2 < len(joys): joys[pad2] = joys[pad2][:7] + f[1]; pad2 += 1
        elif f[0] == "LS": ref.append(f[1:])
        elif f[0] == "TM": tm[f[1]] = (int(f[2]), int(f[3]), int(f[4]))
        elif f[0] == "LP": writes.append(l)
        elif f[0] == "SRAMSTART": sram = ["SRAM " + f[1]]
        elif f[0] in ("STEPS", "STEPFAIL", "LUAERR"): end = l
        elif f[0] == "SAY": said.append(l[4:])
        elif f[0] == "SHOT": pics[int(f[1])] = (int(f[2]), bytes.fromhex(f[3]))
    if len(ref) < 100:
        return False, "%-14s seed %d: FAIL the original's log has only %d logic frames" % (sc, seed, len(ref))
    cfg = settings(sc)
    if "STEPS" in cfg and not end.startswith("STEPS DONE"):
        return False, "%-14s seed %d: FAIL the scenario did not get to its end: %s | reached: %s" % (sc, seed, end or "the log ends early (time or video frames used up)", "; ".join(said) or "nothing")
    pokes = ["POKE %d %s %s" % (cfg.get("POKE_FROM", 0), *kv.split("=")) for kv in cfg.get("POKES", "").split(",") if "=" in kv]
    replay = os.path.join(LOGS, tag + ".replay")
    # no logic frames for the rest of the log: the game is loading, or it hangs. Then the program has to stand still until the same frame
    last = tm[ref[-1][0]][2] if ref[-1][0] in tm else 0
    still = "STEPS" not in cfg and last < frames - 30
    if "CUTOFF" in out.splitlines() or still and "LOGEND" not in out:
        return False, "%-14s seed %d: FAIL Mesen was cut off at video frame %d of %d (time limit?): nothing compared, run it again" % (sc, seed, last, frames)
    if still: env.update(STILL="1", FRAMES=str(frames))
    open(replay, "w").write("\n".join(["LOGIC %d" % (len(ref) + 5 * still), "LEVEL %d" % cfg.get("LEVEL", -1)] + pokes + ["CONTROLLERS %d" % cfg.get("PADS", 1)] + sram + writes + joys) + "\n")
    out, err = program(exe, replay, env)
    got = [l.split()[1:] for l in out.splitlines() if l.startswith("LS ")]
    tmg = {}
    for l in out.splitlines():
        if l.startswith("TM "):
            f = l.split(); ln = int(f[2]); tmg[f[1]] = (ln, int(f[3]), int(f[4]) + (1 if ln >= 225 else 0))
    n = min(len(ref), len(got))
    bad = next((k for k in range(n) if ref[k][2:] != got[k][2:]), None)
    late = [k for k in range(n) if ref[k][0] in tmg and beam(tmg[ref[k][0]]) != beam(tm[ref[k][0]])]
    timing = "beam identical" if not late else "beam differs in %d, first at logic frame %s by %+d clocks" % (
        len(late), ref[late[0]][0], beam(tmg[ref[late[0]][0]]) - beam(tm[ref[late[0]][0]]))
    pic = ""
    if shots:
        import rgbpng
        from check_video import wide
        same, wrong = 0, []
        for k in sorted(pics):
            pp = os.path.join(shot_dir, "%d.ppm" % k)
            if not os.path.exists(pp):                   # only the last one may be missing: the run can end before its picture is complete
                if k != max(pics): wrong.append((k, -1))
                continue
            count, m = pics[k]
            w = 512 if count > 256 * 239 else 256
            if w == 512: m = b"".join(m[y * w * 3:(y + 1) * w * 3] for y in range(0, 478, 2))      # every row is there twice
            m = m[7 * w * 3:231 * w * 3]
            pw, ph, pc = rgbpng.read_ppm(open(pp, "rb").read())
            if pw != w:                                  # one side has hi-res lines, the other has not: widen that one
                if w == 256: m = wide(m)
                else: pc = wide(pc)
                w = 512
            diff = sum(1 for i in range(0, len(m), 3) if m[i:i + 3] != pc[i:i + 3]) if m != pc else 0
            if not diff: same += 1
            else:
                wrong.append((k, diff))
                rgbpng.write_png(os.path.join(shot_dir, "%d_mesen.png" % k), w, 224, m)
                rgbpng.write_png(os.path.join(shot_dir, "%d_pc.png" % k), w, 224, pc)
        pic = " | pictures %d/%d identical" % (same, same + len(wrong)) + ("; wrong pixels: " + ", ".join("%d:%d" % x for x in wrong[:8]) if wrong else "")
    sound = []                      # why the sound CPU is not identical: it decides like memory, beam and pictures
    if apu:
        mine = {l.split()[1]: l.split()[2:] for l in out.splitlines() if l.startswith("APU ")}
        want = [k for k in spc if int(k) <= tm[ref[n - 1][0]][2]] if n else []
        pairs = [(k, spc[k], mine[k]) for k in want if k in mine]
        k3 = [sum(a[i] == b[i] for _, a, b in pairs) for i in range(4)]
        first = [next((k for k, a, b in pairs if a[i] != b[i]), "-") for i in range(4)]
        pic += " | sound CPU, %d samples identical: RAM without the present echo buffer %d, registers %d, echo buffer %d, RAM that was never echo buffer %d; first difference in video frame %s" % (len(pairs), *k3, "/".join(first))
        if not pairs: sound.append("no sample of the sound CPU was compared")
        elif len(pairs) < len(want): sound.append("the program has only %d of the %d samples of the sound CPU" % (len(pairs), len(want)))
        if pairs and min(k3) < len(pairs): sound.append("the sound CPU differs")
    head = "%-14s seed %d: " % (sc, seed)
    if said: pic += " | reached: " + "; ".join(said)
    if still:
        if bad is None and len(got) != len(ref):
            return False, head + "FAIL the original's log ends at video frame %d, the program has %d logic frames until frame %d | %s%s" % (last, len(got), frames, timing, pic)
        pic += " | no logic frame in the original from video frame %d to the end at %d, and none in the program (loading, or it hangs)" % (last + 1, frames)
        if frames - last > 600:          # both hang alike: that says nothing about what the scenario was made for
            return False, head + "HANG %d logic frames identical, then%s" % (n, pic) if bad is None else head + "FAIL first difference at logic frame %s, and%s" % (ref[bad][0], pic)
    if bad is None and n >= len(ref) - 1:
        if sound: return False, head + "FAIL %s; %d logic frames identical (%d of all memory) | %s%s" % (", ".join(sound), n, n // 30, timing, pic)
        return not (shots and wrong), head + "OK   %d logic frames identical (%d of all memory) | %s%s" % (n, n // 30, timing, pic)
    if bad is None:
        return False, head + "FAIL the program stopped after %d of %d logic frames | %s%s\n    %s" % (n, len(ref), timing, pic, err.strip()[-900:])
    areas = [AREAS[i] for i, (x, y) in enumerate(zip(ref[bad][2:], got[bad][2:])) if x != y]
    msg = head + "FAIL first difference at logic frame %s: %s | %s%s" % (ref[bad][0], ", ".join(areas), timing, pic)
    k = int(ref[bad][0])
    full = areas[0] != "low WRAM"
    mo = original(sc, seed, frames, dict(extra, DUMP_AT=k, **({"FULL_DUMP": 1} if full else {})))
    po, _ = program(exe, replay, dict(env, DUMP_AT=str(k), **({"FULL_DUMP": "1"} if full else {})))

    def dumps(text):
        d = {}
        for l in text.splitlines():
            if l.startswith("DUMP "):
                _, area, at, hx = l.split()
                b = bytes.fromhex(hx)
                for i, v in enumerate(b): d[area, int(at, 16) + i] = v
        return d
    a, b = dumps(mo), dumps(po)
    diffs = [q for q in sorted(a) if q in b and a[q] != b[q]]
    msg += "\n    %d bytes differ (original/program): " % len(diffs) + " ".join("%s%04X:%02X/%02X" % (q[0], q[1], a[q], b[q]) for q in diffs[:28])
    if err.strip(): msg += "\n    " + err.strip()[-600:]
    return False, msg


def main():
    ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
    ap.add_argument("--scenario", default="random,attract")
    ap.add_argument("--seeds", default="1")
    ap.add_argument("--frames", type=int, default=4000)
    ap.add_argument("--shots", default="")
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--exe", default=os.path.join(ROOT, "build/pc/dkc3_headless"))
    ap.add_argument("--apu", type=int, default=0, help="compare the sound CPU's RAM, all registers of the sound chip and the echo buffer, too, every so many video frames, as they are when line 225 begins; a difference is a FAIL")
    ap.add_argument("--waits", default=WAITS, help="where a frame's logic ends: the file tools/recomp.py wrote when the program was made")
    a = ap.parse_args()
    globals()["WAITS"] = os.path.abspath(a.waits)
    mesen.ensure_controller()
    jobs = [(sc, s) for sc in a.scenario.split(",") for s in mesen.parse_seeds(a.seeds)]
    ok = 0
    with ThreadPoolExecutor(a.jobs) as ex:
        for good, msg in ex.map(lambda j: compare(j[0], j[1], a.frames, a.shots, a.exe, a.apu), jobs):
            print(msg, flush=True); ok += good
    print("%d of %d runs identical" % (ok, len(jobs)))
    sys.exit(0 if ok == len(jobs) else 1)


if __name__ == "__main__":
    main()
