#!/usr/bin/env python3
# taken over from ../dkc1/tools/test.py (same author, MIT), its state of 2026-12-25 12:48, which leads: a change that is not about this game belongs there first
"""Every check of the project, one line for each result. docs/parity.md says what each one compares and what is left out.

  tools/test.py [--long] [--only name,...] [--jobs 2] [--list]         `make test`, `make test-long`
  tools/test.py --program FOLDER --only ...     the checks of the program with FOLDER/dkc3_headless (and FOLDER/dkc3): a copy with a planted fault
  tools/test.py --src FOLDER --only rom         the byte match with another listing

Each check is a command of its own, in a process group of its own, with a time limit that ends the whole group. The program is built first, in
build/tests, from what the areas have published (build/good); the checks themselves and what they read (tools/, cfg/, src/, c/ for results.py) are the tree's. At most --jobs checks at once, each told to run one process.

A line:  <name>  PASS|FAIL|SKIP  <the check's own last line, as printed>  [<seconds> s, computing <seconds of processor time of the check and all it started>]
  PASS  the command ended with 0 (tools/ccheck.py: see ccheck_ok) AND its last line has the form and the numbers that were asked for
  FAIL  anything else; "time" in front if the limit was hit: under load that says nothing about the game, and it is still not a pass
  SKIP  not run, with the reason: no ROM, no emulator, no emulator place free, a recording that is not there
The last line sums up. Exit code 1 unless every line is PASS: a SKIP is not a pass.
The lines known-<name>: failures that are known and documented (the table KNOWN). PASS there means: it failed exactly as the document says.
The short form runs fewer levels, seeds, recordings and invented calls than the long one; what is compared in a run is the same in both.
Output of every check: build/tests/log/<name>.out and .err; the lines of the last run: build/tests/last.txt."""
import argparse, fcntl, glob, hashlib, json, os, re, shutil, signal, subprocess, sys, threading, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PY = os.path.join(ROOT, ".venv/bin/python") if os.path.exists(os.path.join(ROOT, ".venv/bin/python")) else sys.executable
ROM = "baserom/game.sfc"
PCB = "build/tests"
LOG = os.path.join(PCB, "log")
AREAS = ["kernel", "engine", "kongs", "enemies", "things", "world", "scene", "menu", "sound", "items", "anims"]
NPY = next((p for p in (PY, sys.executable, "python3") if not subprocess.run([p, "-c", "import numpy"], stderr=subprocess.DEVNULL).returncode), PY) + " "      # the data tools need numpy

# Failures that are known and documented: name, tool, what it plays, what its lines must say then, why, where. The checks that take everything leave these out.
# Failing in another way, or not failing any more, is a FAIL of the line known-<name>: then this table or the program is wrong.
KNOWN = [
    ("par_anim3b37", "play", "par_anim3b37", r"^FAIL replay par_anim3b37: first difference at logic frame 6250:", "a planted animation, a state the game probably cannot make: the C need not follow", "docs/parity.md 9, 14"),
    ("par_anim3b40", "play", "par_anim3b40", r"^ASSUME BROKEN in play, .*anims_things\.c:11 .*; 1 of 1 plays identical", "the same in level 40: identical, but the planted state breaks an ASSUME", "docs/parity.md 9, 14"),
    ("par_anim1137", "lockstep", "par_anim11:37", r"HANG 5473 logic frames identical, then", "a planted animation runs a brk: the original and the program stop at the same frame", "docs/parity.md 9, 13"),
    ("par_anim1140", "lockstep", "par_anim11:40", r"HANG 7591 logic frames identical, then", "the same in level 40", "docs/parity.md 13"),
    ("par_anim1137-play", "play", "par_anim1137", r"^FAIL replay par_anim1137: the original's code alone: exit", "the same outside parity mode, without any C", "docs/parity.md 14"),
    ("par_anim1140-play", "play", "par_anim1140", r"^FAIL replay par_anim1140: the original's code alone: exit", "the same outside parity mode, without any C", "docs/parity.md 14"),
    ("m_lang2-enhanced", "play", "m_lang2", r"^FAIL replay m_lang2: the original's code alone: exit 3", "language 2, which the menu cannot choose, runs bytes that are no code (in lockstep it is identical)", "docs/runtime.md, m_lang2"),
    ("tkuold", "", "", "", "NOT RUN by anything: a discarded trial whose text is lost; the original's code itself ends there", "docs/PORT.md; docs/runtime.md, What was run"),
]

# tools/ccheck.py, short form: one run for each area, a level or a recording in which the area's code runs
C_SHORT = {"kernel": "--levels attract,58", "engine": "--levels 58", "kongs": "--levels 27", "enemies": "--levels 58", "things": "--levels 36", "world": "--levels 58",
           "scene": "--levels 104 --replays areasa", "menu": "--replays m_save,m_options", "sound": "--levels attract", "items": "--levels 58", "anims": "--levels 41"}
C_LONG_REPLAYS = "areasa,placesa,talka,bear3sale,th_side,th_throws,m_save,m_codes,m_winner,boss29,boss33,boss35,end_cast,two_contest,exitpause,k_charge"
REPLAY_SHORT = ["areasa", "m_save", "boss29", "two_team40"]
LOCK_SHORT = "attract,level:27,level:58,areasa,m_save,m_options,boss29,two_team:40,par_anim3b:37,par_anim3b:40,m_lang2"      # the last three: what KNOWN plays with the C is identical here
WINDOW_SHORT = "first_start old_copy rom_beside_program settings_restart pages_small menu_mouse menu_pad bindings two_players battery state_complete states_title damaged_states rewind_same as_headless"
LEVEL_PIECES = [(0, 40), (41, 80), (81, 120), (121, 160)]
# cfg/scenarios.json has "<name>:n" for these; the levels they were made for (docs/parity.md and the areas' documents)
NUMBERS = {"fr_level": [29, 37, 80, 81, 100], "two_team": [40], "animal": [37, 41, 58, 69], "an_kong": [37], "an_animal": [37, 41, 56, 67, 69, 70, 73, 136, 158, 159],
           "par_anim3b": [37, 40], "par_anim11": [37, 40, 43, 47], "an_visit": [38, 43, 47, 48, 52, 53, 56, 59, 65, 66, 69, 71, 109], "k_swap": [27, 39],
           "k_skip": [26, 27, 37, 38, 80], "k_past": [73], "k_vehicle": [45, 64]}
# recordings that no scenario makes any more: only on the computer the project was made on (docs/parity.md 14)
OLD_RECORDINGS = ["levelw_" + n for n in "again81 demo died died1 died2 done done23 done23again done23two exit1 exit2 exit4 over room room5 room6 roomban tomap".split()] + ["sign73"]


def last(text, pattern=None):
    lines = [l.rstrip() for l in text.splitlines() if l.strip()]
    if pattern: lines = [l for l in lines if re.search(pattern, l)]
    return lines[-1] if lines else ""


class Check:
    """cmd: the command; limit: seconds; line: which line of the output is the result (the last one that fits, default: the last); want: the form
    it must have, with numbers that must be there (a run that compared nothing has no differences either); ok: a function of (exit code, line)
    instead of "exit code 0"; needs: files without which it is skipped; emulator: runs Mesen2; lock: checks with the same word never run together
    (they write the same files); program: uses the built program; rec: the recordings in build/lockstep it reads, if not those of needs ("*": all)."""
    def __init__(self, name, cmd, limit, line=None, want=None, ok=None, needs=(), emulator=False, lock=None, program=True, procs=1, rec=None):
        self.name, self.cmd, self.limit, self.line, self.want, self.ok = name, cmd.split() if isinstance(cmd, str) else cmd, limit, line, want, ok
        self.needs, self.emulator, self.lock, self.program, self.procs = list(needs), emulator, lock, program, procs
        # tools/pclockstep.py writes build/lockstep/<name>_<seed>.replay again in every run, in place: nobody may read recordings meanwhile
        # (a fault of that tool; until it is mended, here: a recording that one running check writes is not read or written by another)
        self.reads = {os.path.basename(n)[:-7] for n in self.needs if n.startswith("build/lockstep/")} if rec is None else set(rec)
        self.writes = set()
        if "tools/pclockstep.py" in self.cmd:
            sc = self.cmd[self.cmd.index("--scenario") + 1]
            self.writes = {"*"} if "--rooms" in self.cmd else {n.replace(":", "") + "_1" for n in sc.split(",")}


def ccheck_ok(rc, line):
    """tools/ccheck.py ends with 1 for a FAIL, a broken run and for THIN and NODATA (a routine that the chosen runs never called, or that cannot be compared
    because it waits or never returns). With one level these cannot be 0, so here they do not decide: the line shows the numbers. Decided by:
    no FAIL, no broken run, at least one routine compared by real calls, comparisons made. A crash of the tool leaves no such line."""
    m = re.match(r"\S+: (\d+) PASS, (\d+) FORCED, (\d+) THIN, (\d+) WEAK, (\d+) FAIL, (\d+) NODATA of (\d+) routines; (\d+) runs, (\d+) broken; (\d+) comparisons", line)
    return bool(m) and int(m[5]) == 0 and int(m[9]) == 0 and int(m[1]) > 0 and int(m[10]) > 0 and int(m[8]) > 0


def same(n):                     # "<n> of <n> ..." with the number that was asked for
    return r"^%d of %d " % (n, n)


def replays(names):
    return ["build/lockstep/%s_1.replay" % n.replace(":", "") for n in names]


def pieces(names, n=12):
    return [names[i:i + n] for i in range(0, len(names), n)]


def checks(long, o):
    exe, win = o.program + "/dkc3_headless", o.program + "/dkc3"
    P = PY + " "

    def play(name, names, limit, **k):
        return Check(name, P + "tools/playcheck.py --replays %s --jobs 1 --timeout 600 --exe %s" % (",".join(names), exe), limit, needs=replays(names),
                     **(k or dict(want=same(len(names)) + r"plays identical, [1-9]\d* fingerprints, [1-9]\d* calls of C, 0 places")))

    def levels(name, which, seeds, n, limit):                        # n: the plays, with the attract mode, which the tool always plays
        return Check(name, P + "tools/playcheck.py --levels %s --seeds %s --jobs 1 --timeout 400 --exe %s" % (",".join(map(str, which)), seeds, exe), limit,
                     want=same(n) + r"plays identical, [1-9]\d* fingerprints, [1-9]\d* calls of C, 0 places")

    def lockstep(name, scenarios, limit, seed=1, **k):
        return Check(name, P + "tools/pclockstep.py --scenario %s --seeds %d --jobs 1 --exe %s" % (scenarios, seed, exe), limit, emulator="maybe",
                     **(k or dict(want=same(len(scenarios.split(","))) + "runs identical$")))

    def video(name, scenes, limit):
        return Check(name, P + "tools/check_video.py --scenes %s --every 200 --jobs 1 --exe %s" % (scenes, exe), limit, want=r"^[1-9]\d* pictures equal, 0 different$", emulator="maybe", lock="video")

    def ccheck(area, how, limit, name=""):
        return Check(name or "c-" + area, P + "tools/ccheck.py %s %s --timeout 900 --jobs 1 --exe %s" % (area, how, exe), limit, line=r"^\S+: \d+ PASS, ", ok=ccheck_ok,
                     needs=replays(how.split("--replays ")[1].split()[0].split(",")) if "--replays" in how else [])

    def known(name, tool, what, says, why, where):
        fits = lambda rc, line: rc == 1 and bool(re.search(says, line))
        if tool == "play": return play("known-" + name, [what], 1800, line=[r"^FAIL replay ", r"^ASSUME BROKEN in play, .*:11 ", r"plays identical"], ok=fits)
        return lockstep("known-" + name, what, 3600, line=r" seed 1: ", ok=fits)

    watched = ["build/assets/romwatch.npz"]                          # what plays read: without it fewer things are known as pictures, and the map is another one
    sister = ["../dkc2/baserom/game.sfc"]                            # tools/assets_account.py finds parts of that ROM in unused space here; without it cfg/assets.d comes out differently
    probe = ["build/assets/probe/dkc3_probe"]
    packages = sorted(os.path.relpath(p, ROOT) for p in glob.glob(os.path.join(ROOT, "build/packages/dkc3-*"))) or ["build/packages"]
    if not long: packages = [p for p in packages if "-translated" not in p] or packages      # 11 minutes with them; docs/release.md recommends to pass on the others only
    c = [
        Check("make", "make", 120, want=r"^OK: \S+ matches$", program=False),
        Check("rom", [PY, os.path.abspath(__file__), "--rom-from", o.src], 300, want=r"^rom: 4194304 of 4194304 bytes equal", program=False),
        Check("results", P + "tools/results.py", 120, line=r"^results: ", want=r"^results: 0 of [1-9]\d* routines", program=False),
        Check("assets-unpack", NPY + "tools/assets_check.py unpack", 1800, want=r": OK$", lock="assets", program=False, needs=probe),
        Check("assets-pack", NPY + "tools/assets_check.py pack", 1800, want=r": OK$", lock="assets", program=False, needs=probe),
        Check("assets-map", NPY + "tools/assets_check.py map", 1800, want=r": OK$", lock="assets", program=False, needs=watched + sister),
        Check("assets-extract", NPY + "tools/assets_check.py extract", 1800, want=r": OK$", lock="assets", program=False),
        Check("assets-wav", NPY + "tools/assets_check.py wav", 1800, want=r": OK$", lock="assets", program=False, needs=probe),
        Check("assets-load", NPY + "tools/check_assets_load.py --exe " + exe, 3600, want=r"OK$", lock="assets", needs=["build/assets/files/contents.txt"] + watched),
        *[Check("bus-" + n, P + "tools/check_bus.py --only %s --exe %s" % (n, exe), 900, want=r"^check_bus: 1 of 1 parts pass$", emulator="maybe") for n in ("reads", "dma", "hdma", "latch")],
        Check("start", NPY + "tools/check_start.py --exe %s%s" % (exe, "" if long else " --short --levels 58,26 --recordings attract,m_french"), 7200, want=r"^check_start: PASS: (\d+) of \1 parts$", lock="start",
              needs=watched + replays(["attract", "m_french"])),     # the first start from the ROM, later starts from the folder alone (docs/assets.md)
        Check("audit", NPY + "packaging/audit.py", 1800, line=r"^findings: ", want=r"^findings: (?!.*\b(ROM|GAME|TEXT|MEDIA|GAME FILE|PRIVATE) \d)", program=False, needs=watched),
        Check("packages-plant", NPY + "packaging/leak_check.py --plant " + packages[0], 1800, want=r"^leak_check --plant: PASS: (\d+) of \1 as they should be$", program=False, needs=packages[:1] + watched),
        Check("packages", NPY + "packaging/leak_check.py " + " ".join(packages), 1800, want=r"^leak_check: PASS: ", program=False, needs=packages + watched),
    ]
    if not long:
        c += [
            lockstep("lockstep", LOCK_SHORT, 3600),
            levels("play", [3, 27, 58, 104], "1", 5, 1800),
            play("replay", REPLAY_SHORT, 1800),
            Check("window", P + "tools/check_window.py --jobs 1 --program %s %s" % (win, WINDOW_SHORT), 3600, want=r"^check_window: all passed$", lock="window"),
            video("video", "title,level:40,areasa", 3600),
        ]
        c += [ccheck(a, C_SHORT[a], 1800) for a in AREAS]
        return c + [known(*k) for k in KNOWN if k[1]]
    # ---- the long form
    cfg = json.load(open(os.path.join(ROOT, "cfg/scenarios.json")))
    every = [x for k in cfg for x in ((["%s:%d" % (k[:-2], n) for n in NUMBERS.get(k[:-2], [])] or [k]) if k.endswith(":n") else [k])]
    apart, play_apart = {k[2] for k in KNOWN if k[1] == "lockstep"}, {k[2] for k in KNOWN if k[1] == "play"}
    for i, p in enumerate(pieces([x for x in every if x not in apart])): c.append(lockstep("lockstep-%02d" % (i + 1), ",".join(p), 14400))
    for i, p in enumerate(pieces([x.replace(":", "") for x in every if x.replace(":", "") not in play_apart])): c.append(play("replay-%02d" % (i + 1), p, 14400))
    c.append(play("replay-old", OLD_RECORDINGS, 7200))
    for i, (lo, hi) in enumerate(LEVEL_PIECES): c.append(levels("play-levels%d" % (i + 1), range(lo, hi + 1), "1-4", 1 + 4 * (hi - lo + 1), 21600))
    for a in AREAS: c += [ccheck(a, "--levels spread --seeds 1-2", 21600), ccheck(a, "--replays " + C_LONG_REPLAYS, 21600, "c-%s-rec" % a)]
    c.append(Check("window", P + "tools/check_window.py --jobs 1 --program %s" % win, 7200, want=r"^check_window: all passed$", lock="window"))
    c += [known(*k) for k in KNOWN if k[1]]
    # tools/check_video.py cannot start from another scenario's battery memory (SRAM_FROM); par_anim11 in levels 37 and 40 stands still in the original (KNOWN)
    shown = ["title", "intro"] + [x for x in every if x not in apart and "SRAM_FROM" not in cfg.get(x, {})]
    for i, p in enumerate(pieces(shown)): c.append(video("video-%02d" % (i + 1), ",".join(p), 14400))
    for seed in (1, 3):
        for i, (lo, hi) in enumerate(LEVEL_PIECES): c.append(lockstep("lockstep-levels%d-seed%d" % (i + 1, seed), ",".join("level:%d" % n for n in range(lo, hi + 1)), 28800, seed))
    for i, (lo, hi) in enumerate(LEVEL_PIECES): c.append(video("video-levels%d" % (i + 1), "levels:%d-%d" % (lo, hi), 28800))
    return c


# ---- the byte match, without the Makefile's folders: every bank assembled anew
def rom_from(src):
    out = os.path.join(ROOT, PCB, "rom")
    shutil.rmtree(out, ignore_errors=True); os.makedirs(out)
    banks = sorted(glob.glob(os.path.join(src, "bank*.s")))
    if not banks: sys.exit("rom: no listing in %s: make disasm" % src)
    objs = []
    for b in banks:
        objs.append(os.path.join(out, os.path.basename(b)[:-2] + ".o"))
        p = subprocess.run([os.path.join(ROOT, "tools/bin/ca65"), "-I", src, "-g", "-o", objs[-1], b], capture_output=True, text=True)
        if p.returncode: sys.exit("rom: %s: %s" % (os.path.basename(b), p.stderr.strip()[-300:]))
    p = subprocess.run([os.path.join(ROOT, "tools/bin/ld65"), "-C", os.path.join(ROOT, "cfg/snes.cfg"), "-o", os.path.join(out, "game.sfc")] + objs, capture_output=True, text=True)
    if p.returncode: sys.exit("rom: ld65: " + p.stderr.strip()[-300:])
    mine, rom = open(os.path.join(out, "game.sfc"), "rb").read(), open(os.path.join(ROOT, ROM), "rb").read()
    equal = sum(x == y for x, y in zip(mine, rom)) if mine != rom else len(rom)
    want = open(os.path.join(ROOT, "baserom/game.sha1")).read().split()[0]
    sha = hashlib.sha1(mine).hexdigest() == want and hashlib.sha1(rom).hexdigest() == want
    first = next((i for i, (x, y) in enumerate(zip(mine, rom)) if x != y), min(len(mine), len(rom)))
    print("rom: %d of %d bytes equal, %d banks assembled anew; SHA-1 %s%s" % (equal, len(rom), len(banks), "as baserom/game.sha1" if sha else "NOT as baserom/game.sha1",
                                                                              "" if mine == rom else "; first difference at file offset $%06X; %d bytes built" % (first, len(mine))))
    return 0 if mine == rom and sha else 1


# ---- running
def places_free():
    n = 0
    for k in range(int(os.environ.get("MESEN_SLOTS", "6"))):         # as tools/mesen.py counts them
        try:
            with open(os.path.join("/tmp", "mesen-slot-%d-%d" % (os.getuid(), k)), "a") as f:
                fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB); n += 1
        except OSError: pass
    return n


def skip_reason(c, wait):
    if not os.path.exists(os.path.join(ROOT, ROM)): return "no ROM (%s)" % ROM
    if c.name in ("make", "rom", "results") or c.cmd[1:2] == ["tools/ccheck.py"]:
        if not glob.glob(os.path.join(ROOT, "src/bank*.s")): return "no listing in src/ (make disasm)"
    for n in c.needs:
        if not os.path.exists(os.path.join(ROOT, n)): return "no " + n + (" (tools/pclockstep.py makes the recordings)" if n.startswith("build/lockstep/") else " (tools/assets_probe.py build)" if "probe" in n else
                                                                      " (tools/assets_extract.py)" if "assets/files" in n else " (tools/assets_map.py)" if "romwatch" in n else
                                                                      " (the user's ROM of the sister project)" if n.startswith("../") else " (packaging/make_packages.py)")
    if c.emulator:
        if not os.path.exists(os.path.join(ROOT, "tools/src/Mesen2/bin/linux-x64/Release/Mesen")): return "no emulator (tools/setup.sh)"
        end = time.time() + wait
        while not places_free():
            if time.time() > end: return "no emulator place free (waited %d s)" % wait
            time.sleep(2)
    return ""


running, lock = {}, threading.Lock()


def end_group(p):
    for sig in (signal.SIGTERM, signal.SIGKILL):
        try: os.killpg(p.pid, sig)
        except (ProcessLookupError, PermissionError): return
        try: p.wait(5)
        except subprocess.TimeoutExpired: pass
        time.sleep(0.2)


def run(c, env):
    """-> (word, line, seconds, seconds of computing)"""
    start = time.time()
    out, err = os.path.join(ROOT, LOG, c.name + ".out"), os.path.join(ROOT, LOG, c.name + ".err")
    with open(out, "w") as fo, open(err, "w") as fe:
        p = subprocess.Popen(["nice"] + c.cmd, cwd=ROOT, stdout=fo, stderr=fe, stdin=subprocess.DEVNULL, env=env, start_new_session=True)
        with lock: running[c.name] = p
        rc, late, cpu = None, False, 0.0
        while True:                                              # wait4: the computing time of the check with all it started and waited for
            pid, status, ru = os.wait4(p.pid, os.WNOHANG)
            if pid:
                rc = p.returncode = os.waitstatus_to_exitcode(status); cpu = ru.ru_utime + ru.ru_stime; break
            if time.time() - start > c.limit: late = True; break
            time.sleep(0.05)
        end_group(p)                                             # also what a finished check left behind
        with lock: del running[c.name]
    text = open(out, errors="replace").read()
    if isinstance(c.line, list): line = "; ".join(last(text, l) for l in c.line if last(text, l))      # a check that ends with a second tool: both results
    else: line = last(text, c.line)
    said = line or last(open(err, errors="replace").read()) or "(no output)"
    secs = time.time() - start
    if late: return "FAIL", "time (limit %d s): %s" % (c.limit, said), secs, cpu
    good = c.ok(rc, line) if c.ok else rc == 0
    if good and c.want and not re.search(c.want, line): return "FAIL", "the last line is not what was asked for (%s): %s" % (c.want, said), secs, cpu
    if not good: return "FAIL", ("exit %d: " % rc if rc and not c.ok else "") + said, secs, cpu
    return "PASS", line, secs, cpu


def staged():
    """the files the program is built from, with their fingerprints"""
    d = {}
    for p in glob.glob(os.path.join(ROOT, PCB, "s/c/*.[ch]")) + glob.glob(os.path.join(ROOT, PCB, "s/pc/src/*.[ch]")):
        d[os.path.relpath(p, os.path.join(ROOT, PCB, "s"))] = hashlib.sha1(open(p, "rb").read()).hexdigest()
    return d


def published_since(was):
    now = []
    for f, h in sorted(was.items()):
        p = os.path.join(ROOT, "build/good", f)
        if os.path.exists(p) and hashlib.sha1(open(p, "rb").read()).hexdigest() != h and not f.endswith("native_table.c") and not f.startswith("c/kernel."): now.append(f)
    return now


def load():
    return open("/proc/loadavg").read().split()[0] if os.path.exists("/proc/loadavg") else "?"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--long", action="store_true"); ap.add_argument("--only", default=""); ap.add_argument("--jobs", type=int, default=2); ap.add_argument("--list", action="store_true")
    ap.add_argument("--program", help="a build folder with dkc3_headless (and dkc3) that is used as it is, not built"); ap.add_argument("--src", default="src")
    ap.add_argument("--limit", type=int, help="this time limit in seconds for every check, to try the runner itself")
    ap.add_argument("--rom-from", help=argparse.SUPPRESS)
    o = ap.parse_args()
    if o.rom_from: return rom_from(os.path.abspath(o.rom_from))
    os.chdir(ROOT)
    build = not o.program
    o.program = o.program or PCB
    todo = checks(o.long, o)
    only = [n for n in o.only.split(",") if n]
    unknown = [n for n in only if not any(c.name == n or c.name.startswith(n + "-") or re.fullmatch(re.escape(n) + r"\d+", c.name) for c in todo)]
    if unknown: sys.exit("test: no such check: %s (--list)" % " ".join(unknown))
    if only: todo = [c for c in todo if any(c.name == n or c.name.startswith(n + "-") or re.fullmatch(re.escape(n) + r"\d+", c.name) for n in only)]   # c = all of ccheck, lockstep-rooms = its pieces
    if o.limit:
        for c in todo: c.limit = o.limit
    if o.list:
        for c in todo: print("%-18s %5d s  %s" % (c.name, c.limit, " ".join(os.path.relpath(x, ROOT) if os.path.isabs(x) else x for x in c.cmd)))
        return 0
    os.makedirs(LOG, exist_ok=True)
    env = dict(os.environ, SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy")
    for k in ("MAKEFLAGS", "MFLAGS", "MAKELEVEL"): env.pop(k, None)          # called by `make test`: the checks' own make is not a part of that one
    begun, load0, results, out = time.time(), load(), [], threading.Lock()

    def say(name, word, line, secs, cpu=0):
        with out:
            results.append((name, word, line, secs, cpu))
            print("%-18s %-4s  %s  [%.0f s, computing %.0f]" % (name, word, line, secs, cpu), flush=True)

    def stop(*_):
        with lock: ps = list(running.values())
        for p in ps: end_group(p)
        print("test: interrupted, %d checks ended" % len(ps), flush=True); os._exit(130)
    signal.signal(signal.SIGINT, stop); signal.signal(signal.SIGTERM, stop)

    # the program, from published files (kernel's are the lead's and are taken from the tree, as `make cover` does)
    was, program_ok = {}, True
    if any(c.program for c in todo):
        if not os.path.exists(ROM): program_ok = False; say("build", "SKIP", "no ROM (%s)" % ROM, 0)
        elif build:
            b = Check("build", "make -s -j2 pc window PCB=%s%s" % (PCB, " AREA=kernel" if os.path.isdir("build/good/c") else ""), 3600)      # a fresh checkout has no build/good: all from the tree
            word, line, secs, cpu = run(b, env)
            exes = [os.path.join(PCB, n) for n in ("dkc3_headless", "dkc3")]
            if word == "PASS" and not all(os.path.exists(e) for e in exes): word, line = "FAIL", "no program"
            was = staged()
            if word == "PASS":
                good = "build/good/" if os.path.isdir("build/good/c") else ""
                newest = max(os.path.getmtime(p) for p in glob.glob(good + "c/*.[ch]") + glob.glob(good + "pc/src/*.[ch]"))
                line = "%s, %s: %d %s files, the newest of %s" % (exes[0], exes[1], len(was), "published" if good else "of the tree's", time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(newest)))
            say("build", word, line, secs, cpu); program_ok = word == "PASS"
        else:
            program_ok = os.path.exists(os.path.join(o.program, "dkc3_headless"))
            print("program: %s, used as it is%s" % (o.program, "" if program_ok else ": NOT THERE"), flush=True)

    waiting, used, held, going = list(todo), [0], set(), []

    def meet(a, b): return bool(a and b and ("*" in a or "*" in b or a & b))
    def free(c): return not any(meet(c.writes, g.reads | g.writes) or meet(c.reads, g.writes) for g in going)
    cond = threading.Condition()

    def work(c):
        try:
            if c.program and not program_ok: word, line, secs, cpu = ("SKIP", "no ROM (%s)" % ROM, 0, 0) if not os.path.exists(ROM) else ("FAIL", "no program: the build failed", 0, 0)
            else:
                why = skip_reason(c, 600 if o.long else 30)
                word, line, secs, cpu = ("SKIP", why, 0, 0) if why else run(c, env)
        except Exception as e: word, line, secs, cpu = "FAIL", "tools/test.py itself: %s: %s" % (type(e).__name__, e), 0, 0
        say(c.name, word, line, secs, cpu)
        with cond:
            used[0] -= c.procs; held.discard(c.lock); going.remove(c); cond.notify_all()

    threads = []
    with cond:
        while waiting:
            c = next((c for c in waiting if used[0] + min(c.procs, o.jobs) <= o.jobs and c.lock not in held and free(c)), None)
            if not c: cond.wait(); continue
            waiting.remove(c); used[0] += min(c.procs, o.jobs); c.procs = min(c.procs, o.jobs)
            if c.lock: held.add(c.lock)
            going.append(c)
            threads.append(threading.Thread(target=work, args=(c,))); threads[-1].start()
    for t in threads: t.join()

    n = {w: sum(1 for r in results if r[1] == w) for w in ("PASS", "FAIL", "SKIP")}
    newer = published_since(was) if was else []
    if newer: print("note: published while the checks ran, not in this program: %s" % " ".join(newer), flush=True)
    final = "test%s: %d checks: %d PASS, %d FAIL, %d SKIP; not passed: %d; %d s (computing %d, the longest check %d); load %s before, %s after" % (
        "-long" if o.long else "", len(results), n["PASS"], n["FAIL"], n["SKIP"], n["FAIL"] + n["SKIP"], time.time() - begun, sum(r[4] for r in results),
        max(r[3] for r in results) if results else 0, load0, load())
    print(final, flush=True)
    with open(os.path.join(PCB, "last.txt"), "w") as f:
        f.write("%s\n" % time.strftime("%Y-%m-%d %H:%M:%S"))
        order = {c.name: i for i, c in enumerate(todo)}
        for r in sorted(results, key=lambda r: order.get(r[0], -1)): f.write("%-18s %-4s  %s  [%.0f s, computing %.0f]\n" % r)
        f.write(final + "\n")
    return 0 if n["PASS"] == len(results) and results else 1


if __name__ == "__main__":
    sys.exit(main())
