#!/usr/bin/env python3
"""Makes the packages for players in build/packages (ignored by git; nothing is uploaded).   packaging/make_packages.py [--no-build] [--skip-windows] ...
                                                                                            packaging/make_packages.py --stale

  dkc3-linux-x86_64.tar.gz, dkc3-windows-x86_64.zip                the program WITHOUT the game's code: every instruction of the
                                                                   game is taken from the player's own files and run by the interpreter
  dkc3-linux-x86_64-translated.tar.gz, ...-translated.zip          the program as the project builds it: the game's code translated to
                                                                   C and compiled in. Whether such a package may be passed on is the
                                                                   user's decision (docs/release.md, "The game's code")

Each holds dkc3 (the window program), dkc3_headless, README.txt and licences/, and nothing else. The game's data is in none: the program takes it out of the
player's own ROM at the first start, into a folder "assets" with the player's files, and needs no ROM after that (docs/assets.md, "The first start"). Steps:
  1. a clean copy of what git would take (tracked files and untracked ones that are not ignored; --list FILE: the names in that file instead, for a private
     tree that git does not see) in build/scratch/release/tree, plus the ROM; `make disasm` and tools/recomp.py there. A file that exists only on this machine
     is so noticed: the build fails;
  2. the programs are built there with the tree's own Makefile and pc/window.mk: for
     Linux with gcc, a static SDL2 (packaging/linux/build_sdl2.sh) and packaging/linux/old_glibc.c; for Windows with MinGW-w64 and SDL2's MinGW
     release (unpacked, no root: --mingw, --sdl-windows; ../dkc2 has both);
  3. refused, NOT PACKAGED, if: a file is not on the list or a licence is missing; packaging/leak_check.py finds anything (bytes of the ROM or its contents
     in another form, also inside deflated streams and numbers written out; a line of the game's texts; a picture or sound; a path, a name or an address);
     the Linux programs need more than glibc up to GLIBC or any other library; the exes import a DLL that Windows lacks; a program is older than a source
     file, or the copy differs from the tree;
  4. each package is unpacked into a folder with a space and an accent in its name. dkc3_headless --import makes the asset files of the ROM; then the ROM is
     taken away and it plays the replays (build/lockstep) from the files: what it prints must be, byte for byte, what --reference (build/pc/dkc3_headless)
     prints with the ROM. dkc3 runs without a display (SDL's offscreen and dummy drivers), takes the ROM once, writes its folder "assets" (which must give the
     ROM back and be the same files in all packages), keeps no copy of the ROM, plays, and starts a second time without any ROM: the same memory in all
     packages. The exes under Wine if there is one: that is a test under Wine, NOT a test on Windows.
--plant NAME, the test of this script's own refusals (the leaks have their own: packaging/leak_check.py --plant): see PLANTS; each must end in NOT PACKAGED.

This project's tools/package.py of 2026-12-25 (after ../dkc2/packaging/make_packages.py, same author, MIT), moved here beside ../dkc1's leak check and adapted
to the first start from the ROM; --plant after ../dkc1/packaging/make_packages.py."""
import argparse, glob, gzip, hashlib, io, json, os, re, shutil, subprocess, sys, tarfile, tempfile, time, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import leak_check

GIT_TOP = TOP                        # where git is asked what it ignores: a private tree inside build/ has no repository of its own (--list), the one above is asked
while not os.path.exists(os.path.join(GIT_TOP, ".git")) and os.path.dirname(GIT_TOP) != GIT_TOP:
    GIT_TOP = os.path.dirname(GIT_TOP)
REL = os.path.join(TOP, "build/scratch/release")
TREE = os.path.join(REL, "tree")
OUT = os.path.join(TOP, "build/packages")
os.makedirs(os.path.join(REL, "tmp"), exist_ok=True)
os.environ["TMPDIR"] = tempfile.tempdir = os.path.join(REL, "tmp")     # /tmp can be memory, and small
LINUX, WINDOWS = "build/rel-linux", "build/rel-windows"                # inside the copy
WINE = os.path.join(REL, "wine")     # a prefix of its own
GLIBC = (2, 34)                      # Ubuntu 22.04, Debian 12, Fedora 35
WRAPS = """fmod fmodf hypot hypotf acosf asinf atan2f log10f sqrtf __isoc23_strtol __isoc23_strtoul __isoc23_strtoll __isoc23_strtoull
           __isoc23_vsscanf __isoc23_vfscanf __isoc23_sscanf __isoc23_fscanf""".split()
WINDOWS_DLLS = set("""advapi32 comdlg32 comctl32 gdi32 imm32 kernel32 msvcrt ole32 oleaut32 opengl32 setupapi shell32 user32
                      version winmm ws2_32 dbghelp cfgmgr32""".split())
WHEN = (2026, 1, 1, 0, 0, 0)         # the same input gives the same package
VARIANTS = {"interpreted": "package_table", "translated": None}      # GEN of the Makefile; None: as it is there
REPLAYS = "attract_1,level58_3,toa_1"
PLANTS = {"leak": "40 bytes of a sample in the Linux program", "path": "a path of this computer in the Windows program (or the Linux one)", "old-program": "a program older than its source",
          "no-licence": "a package without LakeSnes's licence", "foreign-file": "a file that is not on the list", "kept-rom": "a copy of the ROM left in the player's folder after the first start"}


def fail(text):
    sys.exit("NOT PACKAGED: " + text)


def run(*command, cwd=TOP, env=None, limit=590):
    try:
        p = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", cwd=cwd, env=env, timeout=limit)
    except subprocess.TimeoutExpired:
        fail("%s: still running after %d s" % (" ".join(command)[:200], limit))
    if p.returncode:
        fail("%s\n%s" % (" ".join(command)[:600], p.stdout[-3000:]))
    return p.stdout


LIST = None                          # --list: a file with the names to take, for a tree that git does not see
def listed():
    """what a repository of this tree would hold"""
    if LIST:
        return sorted({f for f in open(LIST).read().split("\n") if f and os.path.isfile(os.path.join(TOP, f))})
    out = run("git", "ls-files", "-z") + run("git", "ls-files", "-z", "--others", "--exclude-standard")
    return sorted({f for f in out.split("\0") if f and os.path.isfile(os.path.join(TOP, f))})


def sync(change=True):
    """the copy becomes what `listed()` is; with change=False only says what differs"""
    files, differ = listed(), []
    for f in files:
        data, there = open(os.path.join(TOP, f), "rb").read(), os.path.join(TREE, f)
        if not os.path.exists(there) or open(there, "rb").read() != data:
            differ.append(f)
            if change:
                os.makedirs(os.path.dirname(there), exist_ok=True)
                open(there, "wb").write(data)
                shutil.copymode(os.path.join(TOP, f), there)
    keep, extra = set(files), []
    for at, folders, names in os.walk(TREE):
        rel = os.path.relpath(at, TREE)
        if rel == ".":
            folders[:] = [d for d in folders if d != "build"]
        extra += [os.path.normpath(os.path.join(rel, n)) for n in names if os.path.normpath(os.path.join(rel, n)) not in keep]
    if extra:                                         # what the build made there and git ignores (src/bank*.s, the ROM) may stay
        p = subprocess.run(["git", "check-ignore", "--no-index", "-z", "--stdin"], input="\0".join(extra), stdout=subprocess.PIPE, text=True, cwd=GIT_TOP)
        ignored = set(p.stdout.split("\0"))
        for f in extra:
            if f not in ignored:
                differ.append(f + " (only in the copy)")
                if change:
                    os.remove(os.path.join(TREE, f))
    return differ


def newest(paths):
    return max(os.path.getmtime(p) for p in paths)


def generate(rom):
    """the ROM into the copy; its code map, disassembly and translated C, if anything they are made from is newer"""
    there = os.path.join(TREE, "baserom/game.sfc")
    if not os.path.exists(there) or open(there, "rb").read() != rom:
        open(there, "wb").write(rom)
    stamp = os.path.join(TREE, "build/pc/gen/stamp.package")
    made_from = [there] + glob.glob(os.path.join(TREE, "cfg/**"), recursive=True) + [p for p in glob.glob(os.path.join(TREE, "tools/*.py")) if not os.path.basename(p).startswith("package")] + glob.glob(os.path.join(TREE, "packaging/interp_table.c"))
    if not os.path.exists(stamp) or os.path.getmtime(stamp) < newest(made_from):
        os.makedirs(os.path.join(TREE, "build"), exist_ok=True)
        said = run("make", "disasm", "PY=python3", cwd=TREE)
        print("copy: make disasm: " + said.strip().splitlines()[-1])
        run("python3", "tools/recomp.py", cwd=TREE)
        open(stamp, "w").write("made by packaging/make_packages.py\n")
    # the interpreter-only program: the places where the translated code calls the program, from the copy's own translator
    ends = json.load(open(os.path.join(TREE, "build/logic_done.json")))
    hooks = re.search(r"^HOOKS = \{(.*?)\}", open(os.path.join(TREE, "tools/recomp.py")).read(), re.M)
    pairs = re.findall(r'(0x[0-9A-Fa-f]+): "([^"]+)"', hooks[1]) if hooks else []
    if not ends or not pairs or len(pairs) != hooks[1].count(":"):
        fail("tools/recomp.py's HOOKS or build/logic_done.json are not as packaging/make_packages.py expects")
    lines = ["    if (%s) hook_logic_done(a_); \\" % " || ".join("a_ == 0x%06X" % a for a in ends)]
    lines += ["    if (a_ == %s) { %s } \\" % (a, c) for a, c in pairs]
    text = open(os.path.join(HERE, "interp_table.c")).read().replace("@HOOKS@", "\n".join(lines))
    there = os.path.join(TREE, "build/pc/gen/package_table.c")
    if not os.path.exists(there) or open(there).read() != text:
        open(there, "w").write(text)
    text = open(os.path.join(TREE, "Makefile")).read()
    if "$(HEADLESS_LDFLAGS)" not in text:
        fail("the Makefile's link line of the headless program does not take $(HEADLESS_LDFLAGS): without it dkc3_headless would want this computer's glibc")


def build(jobs, mingw, sdl_linux, sdl_windows):
    flags = "-fno-strict-aliasing -fwrapv -ffile-prefix-map=%s=." % TREE
    common = ["nice", "make", "-j%d" % jobs, "pc", "window", "PY=python3",
              "PC_CFLAGS=-O2 -Wall -Wno-unused " + flags, "PC_GENFLAGS=-O1 -w " + flags]
    systems = [("Linux", LINUX, ["dkc3", "dkc3_headless"])]
    os.makedirs(os.path.join(TREE, LINUX), exist_ok=True)
    run("gcc", "-std=c11", "-O2", "-U_FORTIFY_SOURCE", "-fno-builtin", "-c", "-o", os.path.join(TREE, LINUX, "old_glibc.o"), os.path.join(TREE, "packaging/linux/old_glibc.c"))
    old = "-s %s/old_glibc.o %s" % (LINUX, " ".join("-Wl,--wrap=" + w for w in WRAPS))
    more = {LINUX: ["PCB=" + LINUX, "SDL_CONFIG=packaging/linux/sdl_config.sh", "PC_LDFLAGS=" + old, "HEADLESS_LDFLAGS=" + old]}
    env = dict(os.environ, SDL2_LINUX=sdl_linux)
    if mingw:
        tools = mingw + "/bin/x86_64-w64-mingw32-"
        os.makedirs(os.path.join(TREE, WINDOWS), exist_ok=True)
        systems.append(("Windows", WINDOWS, ["dkc3.exe", "dkc3_headless.exe"]))
        env["SDL2_WIN"] = sdl_windows
        more[WINDOWS] = ["PCB=" + WINDOWS, "PC_CC=" + tools + "gcc-posix", "SDL_CONFIG=tools/win_sdl_config.sh", "PC_DEFS=-D__USE_MINGW_ANSI_STDIO=1",
                         "HEADLESS_LDFLAGS=-s -static"]
    for system, folder, programs in systems:
        for variant, gen in VARIANTS.items():
            start = time.time()
            extra = list(more[folder])
            if folder == WINDOWS:
                res = "%s/resources_%s.o" % (WINDOWS, variant)
                run(tools + "windres", "--preprocessor=" + tools + "cpp-posix", "--preprocessor-arg=-xc", "--preprocessor-arg=-DRC_INVOKED",
                    *(["-DTRANSLATED"] if variant == "translated" else []), "-I", "packaging/windows", "-o", res, "packaging/windows/dkc3.rc", cwd=TREE)
                extra.append("PC_LDFLAGS=-s -static -mwindows " + res)
            for p in programs:                        # make does not know of the flags, old_glibc.o, the resources or GEN: link anew
                if os.path.exists(os.path.join(TREE, folder, p)):
                    os.remove(os.path.join(TREE, folder, p))
            run(*common, *extra, *(["GEN=" + gen] if gen else []), cwd=TREE, env=env, limit=7200)      # by the clock: on a busy computer the translated kind alone took 17 minutes
            os.makedirs(os.path.join(TREE, folder, variant), exist_ok=True)
            for p in programs:
                os.replace(os.path.join(TREE, folder, p), os.path.join(TREE, folder, variant, p))
            print("built: %s, %s (%d s)" % (system, variant, time.time() - start))


def check_fresh(programs, moving):
    """moving: the tree is being worked on while this runs. Then the packages are of the copy as it was taken, and that is said"""
    differ = sync(change=False)
    if differ and not moving:
        fail("the copy the programs were built from is not the tree any more (%s%s): build again, without --no-build"
             % (", ".join(differ[:5]), " ..." if len(differ) > 5 else ""))
    if differ:
        print("STALE ALREADY: the packages are of the copy taken %s; since then the tree has changed in %d files (%s%s)"
              % (time.strftime("%Y-%m-%d %H:%M", time.localtime(os.path.getmtime(os.path.join(REL, "copied")))), len(differ), ", ".join(differ[:6]), " ..." if len(differ) > 6 else ""))
    sources = [os.path.join(TREE, f) for f in listed() if f.startswith(("c/", "pc/", "packaging/", "tools/recomp.py", "tools/disasm.py", "cfg/", "Makefile"))]
    sources += glob.glob(os.path.join(TREE, "build/pc/gen/*.c"))
    for p in programs:
        late = [s for s in sources if os.path.getmtime(s) > os.path.getmtime(p)]
        if late:
            fail("%s is older than %s: build again, without --no-build" % (os.path.relpath(p, TREE), os.path.relpath(late[0], TREE)))


def readme(variant, linux_name, windows):
    code = {"interpreted": "This package holds nothing of the game: the program reads the game's own\nprogram code from your ROM, too, and carries it out step by step.",
            "translated": "This package holds one thing made from the game: its program code, translated\nby a tool into code for the PC. Pictures, music, levels and texts are not in it."}[variant]
    text = open(os.path.join(HERE, "README-players.txt"), encoding="utf-8").read()
    # a block "[GAME_X ... ]" stands only if pc/src/game_port.h has that feature, "[!GAME_X" only if not (as ../dkc1/packaging/make_packages.py)
    port = dict(re.findall(r"^#define (GAME_\w+) +([01])\b", open(os.path.join(TREE, "pc/src/game_port.h")).read(), re.M))
    text = re.sub(r"(?ms)^\[(!?)(GAME_\w+)\n(.*?)^\]\n", lambda m: m[3] if (port[m[2]] == "1") != bool(m[1]) else "", text)
    if "GAME_" in text:
        fail("packaging/README-players.txt: a block was not read")
    for a, b in (("@CODE@", code), ("@LINUX@", linux_name), ("@GLIBC@", "%d.%d" % GLIBC), ("@HEADLESS@", "dkc3_headless.exe" if windows else "dkc3_headless"),
                 ("@MINGW@", ", MinGW-w64 (the C library)" if windows else "")):
        text = text.replace(a, b)
    if "@" in text:
        fail("packaging/README-players.txt has a place nobody filled in")
    return text


def licences(mingw, sdl_linux, sdl_windows, windows):
    """name in the package -> text, for everything that is linked in and not written for this project"""
    out = {}
    for folder in sorted(glob.glob(os.path.join(TREE, "pc/3rd/*/"))):
        name, texts = os.path.basename(folder[:-1]), [f for f in os.listdir(folder) if re.match(r"(?i)(licen[cs]e|copying)", f)]
        if not texts:
            fail("pc/3rd/%s has no licence file" % name)
        for t in texts:
            out[name + ("" if len(texts) == 1 else "-" + os.path.splitext(t)[0]) + ".txt"] = os.path.join(folder, t)
    for f in sorted(glob.glob(os.path.join(TREE, "licences/*.txt"))):     # code taken over from the same author's other projects, under their licence
        out[os.path.basename(f)] = f
    out["dkc3.txt"] = os.path.join(TREE, "LICENSE")       # this program's own code
    out["SDL2.txt"] = os.path.join(sdl_windows, "../LICENSE.txt") if windows else os.path.join(sdl_linux, "LICENSE.txt")
    if windows:
        out["MinGW-w64.txt"] = os.path.join(mingw, "share/doc/mingw-w64-common/copyright")
    for name, path in out.items():
        if not os.path.exists(path):
            fail("the licence %s was not found at %s" % (name, path))
    return {"licences/" + n: open(f, "rb").read() for n, f in out.items()}


def collect(variant, windows, mingw, sdl_linux, sdl_windows, linux_name):
    folder = os.path.join(TREE, WINDOWS if windows else LINUX, variant)
    files = {p: open(os.path.join(folder, p), "rb").read() for p in (("dkc3.exe", "dkc3_headless.exe") if windows else ("dkc3", "dkc3_headless"))}
    files.update(licences(mingw, sdl_linux, sdl_windows, windows))
    text = readme(variant, linux_name, windows)
    files["README.txt"] = text.replace("\n", "\r\n").encode("utf-8-sig") if windows else text.encode()      # Notepad of older Windows
    if windows:
        for f in files:
            if f.startswith("licences/"):
                files[f] = files[f].replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
    return files


def check_list(files, windows):
    programs = {"dkc3.exe", "dkc3_headless.exe"} if windows else {"dkc3", "dkc3_headless"}
    wanted = programs | {"README.txt", "licences/SDL2.txt", "licences/lakesnes.txt", "licences/umihara-kawase.txt", "licences/dkc3.txt"} | ({"licences/MinGW-w64.txt"} if windows else set())
    for name in files:
        if name not in programs | {"README.txt"} and not re.fullmatch(r"licences/[\w.-]+\.txt", name):
            fail("%s does not belong into a package" % name)
    for name in sorted(wanted - set(files)):
        fail("%s is missing in the package" % name)


def check_linux(files):
    said = []
    with tempfile.TemporaryDirectory() as d:
        for name in "dkc3", "dkc3_headless":
            open(os.path.join(d, name), "wb").write(files[name])
            dynamic = run("objdump", "-p", "-T", os.path.join(d, name))
            needed = re.findall(r"NEEDED\s+(\S+)", dynamic)
            odd = [n for n in needed if not re.match(r"(libc|libm|libdl|libpthread|librt|ld-linux.*)\.so", n)]
            if odd:
                fail("%s needs %s" % (name, ", ".join(odd)))
            versions = [tuple(map(int, v.split("."))) for v in re.findall(r"GLIBC_(\d+(?:\.\d+)+)", dynamic)]
            if max(versions) > GLIBC:
                late = sorted({l.split()[-1] for l in dynamic.splitlines() if "GLIBC_%s" % ".".join(map(str, max(versions))) in l})
                fail("%s needs glibc %s (for %s)" % (name, ".".join(map(str, max(versions))), ", ".join(late[:12])))
            if re.search(r"\b(RPATH|RUNPATH)\b", dynamic):
                fail("%s has a search path for libraries in it" % name)
            said.append("%s needs %s, glibc up to %s" % (name, " ".join(needed), ".".join(map(str, max(versions)))))
    return "; ".join(said)


def check_windows(files, mingw):
    said = []
    with tempfile.TemporaryDirectory() as d:
        for name, subsystem in ("dkc3.exe", 2), ("dkc3_headless.exe", 3):
            open(os.path.join(d, name), "wb").write(files[name])
            dlls = re.findall(r"DLL Name: (\S+)", run(mingw + "/bin/x86_64-w64-mingw32-objdump", "-p", os.path.join(d, name)))
            odd = [n for n in dlls if n.lower().removesuffix(".dll") not in WINDOWS_DLLS]
            if odd or not dlls:
                fail("%s imports %s" % (name, ", ".join(odd or ["nothing?"])))
            pe = int.from_bytes(files[name][0x3C:0x40], "little")
            if int.from_bytes(files[name][pe + 0x5C:pe + 0x5E], "little") != subsystem:
                fail("%s: wrong subsystem (dkc3.exe must not open a console window, dkc3_headless.exe must print)" % name)
            said.append("%s imports %s" % (name, " ".join(sorted({n.lower() for n in dlls}))))
    return "; ".join(said)


def write(path, files, windows):
    programs = ("dkc3", "dkc3_headless")
    if windows:
        with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            for name, data in sorted(files.items()):
                m = zipfile.ZipInfo("dkc3/" + name, WHEN)
                m.compress_type, m.external_attr = zipfile.ZIP_DEFLATED, 0o644 << 16
                z.writestr(m, data)
    else:
        raw = io.BytesIO()
        with tarfile.open(fileobj=raw, mode="w") as t:
            for name, data in sorted(files.items()):
                m = tarfile.TarInfo("dkc3/" + name)
                m.size, m.mode, m.mtime = len(data), 0o755 if name in programs else 0o644, 1767225600
                t.addfile(m, io.BytesIO(data))
        with open(path, "wb") as f, gzip.GzipFile("", "wb", 9, f, 0) as g:
            g.write(raw.getvalue())


def play(name, command, folder, env, limit):
    start = time.time()
    try:
        p = subprocess.run(command, cwd=folder, env=env, timeout=limit, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    except subprocess.TimeoutExpired:
        fail("%s: still running after %d s: %s" % (name, limit, " ".join(command)[-200:]))
    if p.returncode:
        fail("%s: exit status %d\n%s\n%s" % (name, p.returncode, p.stdout.decode(errors="replace")[-1500:], p.stderr.decode(errors="replace")[-1500:]))
    return p.stdout.replace(b"\r\n", b"\n"), time.time() - start       # a Windows program ends its lines with CR LF


def plain_env(home):
    env = {k: v for k, v in os.environ.items() if not k.startswith("DKC3_") and k not in ("DISPLAY", "WAYLAND_DISPLAY", "NATIVE", "INTERPRET")}
    env.update(SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="offscreen", SDL_RENDER_DRIVER="software", WINEDEBUG="-all", WINEPREFIX=WINE,
               XDG_DATA_HOME=os.path.join(home, "data"), HOME=home)
    return env


def reference(program, rom_path, replays, limit, d):
    """what the project's own headless program prints for each replay: (SHA-1, logic frames)"""
    out = {}
    for name, path in replays:
        text, _ = play("reference", ["nice", program, "--parity", rom_path, path], d, plain_env(d), limit)
        out[name] = hashlib.sha1(text).hexdigest(), text.count(b"\nLS ") + text.startswith(b"LS ")
        if out[name][1] < 100:
            fail("the reference plays only %d logic frames of %s" % (out[name][1], name))
    return out


def try_out(package, windows, rom, replays, expected, limit, ticks, plant=None):
    """as a player would, but without a display. Returns the lines for the report, and what must be the same in all packages: the window program's memory and its asset files"""
    lines = []
    system = "Windows (under Wine, not on Windows)" if windows else "Linux"
    with tempfile.TemporaryDirectory(prefix="dkc3 é ") as d:
        if windows:
            with zipfile.ZipFile(package) as z:
                z.extractall(d)
        else:
            with tarfile.open(package) as t:
                t.extractall(d, filter="data")
        at, home = os.path.join(d, "dkc3"), os.path.join(d, "home")
        os.mkdir(home)
        env, wine = plain_env(home), []
        if windows:
            wine = ["wine"]
            env["HOME"] = os.environ["HOME"]          # Wine wants the prefix's owner's home
            if not os.path.exists(os.path.join(WINE, "system.reg")):
                print("making the Wine prefix build/scratch/release/wine")
                subprocess.run(["wineboot", "--init"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
        copy = os.path.join(d, "game é.sfc")
        open(copy, "wb").write(rom)
        exe = ".exe" if windows else ""
        headless = ["nice"] + wine + [os.path.join(at, "dkc3_headless" + exe)]
        # the window program first: it takes the ROM once, writes its folder "assets" and keeps no copy
        files, later = os.path.join(d, "my files"), max(ticks, 1500) + 100
        common = dict(env, DKC3_FAST="1", DKC3_LOG="1", DKC3_NO_DIALOG="1")
        first, took = play(system, ["nice"] + wine + [os.path.join(at, "dkc3" + exe), "--folder", files, copy], at, dict(common, DKC3_ACTIONS="%d:memory,%d:quit" % (ticks, ticks)), limit)
        os.unlink(copy)                               # from here on there is no ROM anywhere
        if plant == "kept-rom":
            open(os.path.join(files, "dkc3.sfc"), "wb").write(rom)
        assets = os.path.join(files, "assets")
        if not os.path.exists(os.path.join(assets, "contents.txt")):
            fail("%s, %s: the window program wrote no folder assets:\n%s" % (os.path.basename(package), system, first.decode(errors="replace")[-1200:]))
        kept = [os.path.relpath(os.path.join(r, f), files) for r, _, fs in os.walk(files) for f in fs if os.path.getsize(os.path.join(r, f)) in (len(rom), len(rom) + 512)]
        if kept:
            fail("%s, %s: a file of the ROM's size is left in the player's folder after the first start: %s" % (os.path.basename(package), system, ", ".join(kept)))
        image = os.path.join(d, "image.bin")
        play(system, headless + ["--image", assets, image], at, env, limit)
        if open(image, "rb").read() != rom:
            fail("%s, %s: the folder assets that the window program wrote does not give the ROM back" % (os.path.basename(package), system))
        os.unlink(image)
        sums = hashlib.sha1("".join("%s %s\n" % (os.path.relpath(os.path.join(r, f), assets).replace(os.sep, "/"), hashlib.sha1(open(os.path.join(r, f), "rb").read()).hexdigest())
                                    for r, _, fs in sorted(os.walk(assets)) for f in sorted(fs)).encode()).hexdigest()
        count = sum(len(fs) for _, _, fs in os.walk(assets))
        second, _ = play(system, ["nice"] + wine + [os.path.join(at, "dkc3" + exe), "--folder", files], at,
                         dict(common, DKC3_ACTIONS="%d:memory,1300:key=Return,1400:key=Return,%d:memory,%d:quit" % (ticks, later, later)), limit)
        again = re.search(rb"memory: (\w+), frame (\d+)", second)
        found = [re.search(rb"memory: (\w+), frame (\d+)", first), re.search(rb"memory: (\w+), frame (\d+)", second[again.end():] if again else b"")]
        if all(found) and again.groups() != found[0].groups():
            fail("%s, %s: the second start is not the same game at tick %d: %s, the first %s" % (os.path.basename(package), system, ticks, again.groups(), found[0].groups()))
        if not all(found) or int(found[0][2]) < ticks // 2 or b"trouble" in first + second or b"failure" in first + second:
            fail("%s, %s: the window program does not play:\n%s\n%s" % (os.path.basename(package), system, first.decode(errors="replace")[-1200:], second.decode(errors="replace")[-1200:]))
        memory = found[0][1].decode(), found[0][2].decode(), found[1][1].decode(), found[1][2].decode()
        lines.append("%s: dkc3 without a display: took the ROM, wrote assets (%d files, together %s, give the ROM back), kept no copy; %d ticks: frame %s, memory %s (%.0f s); second start with no ROM anywhere: "
                     "the same there, then two presses of Start, %d ticks: frame %s, memory %s" % (system, count, sums[:12], ticks, memory[1], memory[0], took, later, memory[3], memory[2]))
        # the headless program: its own import gives the same files, and it plays the recordings from them as the reference does from the ROM
        copy2, folder = os.path.join(d, "again é.sfc"), os.path.join(d, "assets é")
        open(copy2, "wb").write(rom)
        play(system, headless + ["--import", copy2, folder], at, env, limit)
        os.unlink(copy2)
        sums2 = hashlib.sha1("".join("%s %s\n" % (os.path.relpath(os.path.join(r, f), folder).replace(os.sep, "/"), hashlib.sha1(open(os.path.join(r, f), "rb").read()).hexdigest())
                                     for r, _, fs in sorted(os.walk(folder)) for f in sorted(fs)).encode()).hexdigest()
        if sums2 != sums:
            fail("%s, %s: dkc3_headless --import writes other files than the window program" % (os.path.basename(package), system))
        same, frames, seconds = 0, 0, 0.0
        for name, path in replays:
            text, took = play(system, headless + ["--parity", folder, path], at, env, limit)
            got = hashlib.sha1(text).hexdigest()
            if got != expected[name][0]:
                keep = os.path.join(REL, "differs_%s_%s.txt" % (os.path.basename(package), name))
                open(keep, "wb").write(text)
                fail("%s, %s: dkc3_headless prints something else from the asset files than the reference from the ROM, for the replay %s (%s, expected %s; kept in %s)"
                     % (os.path.basename(package), system, name, got[:12], expected[name][0][:12], os.path.relpath(keep, TOP)))
            same, frames, seconds = same + 1, frames + expected[name][1], seconds + took
        lines.append("%s: dkc3_headless: --import writes the same files; from them, with no ROM, %d of %d replays print what the reference prints from the ROM (%d logic frames, %.0f s)" % (system, same, len(replays), frames, seconds))
        left = sorted(os.listdir(at))
        lines.append("%s: in the program's folder afterwards: %s" % (system, " ".join(left)))
    return lines, memory + (sums,)


def stale():
    packages = sorted(glob.glob(os.path.join(OUT, "dkc3-*")))
    sources = [os.path.join(TOP, f) for f in listed() if f.startswith(("c/", "pc/", "packaging/", "tools/recomp.py", "tools/disasm.py", "cfg/", "Makefile"))]
    late = max(sources, key=os.path.getmtime)
    if not packages:
        print("no packages in build/packages")
        return 1
    old = [p for p in packages if os.path.getmtime(p) < os.path.getmtime(late)]
    for p in packages:
        print("%s  %s  %s" % (time.strftime("%Y-%m-%d %H:%M", time.localtime(os.path.getmtime(p))), "STALE" if p in old else "up to date", os.path.relpath(p, TOP)))
    print("newest source: %s  %s" % (time.strftime("%Y-%m-%d %H:%M", time.localtime(os.path.getmtime(late))), os.path.relpath(late, TOP)))
    return 1 if old else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rom", default=os.path.join(TOP, "baserom/game.sfc"), help="to build from, to check that nothing of it is in the packages, and to play")
    ap.add_argument("--no-build", action="store_true", help="package what the copy holds; refused if the tree has changed since")
    ap.add_argument("--as-copied", action="store_true", help="with --no-build: package the copy although the tree has changed since; says what differs")
    ap.add_argument("--skip-windows", action="store_true")
    ap.add_argument("--jobs", type=int, default=2)
    ap.add_argument("--limit", type=int, default=500, help="seconds for each start of a program")
    ap.add_argument("--ticks", type=int, default=600, help="how long the window program plays")
    ap.add_argument("--replays", default=REPLAYS, help="names in build/lockstep, without .replay")
    ap.add_argument("--reference", default=os.path.join(TOP, "build/pc/dkc3_headless"))
    ap.add_argument("--mingw", default=next(iter(glob.glob(os.path.join(TOP, "build/mingw-root/usr")) + glob.glob(os.path.join(TOP, "../dkc2/build/mingw-root/usr"))), ""))
    ap.add_argument("--sdl-linux", default=os.path.join(REL, "sdl2-linux"))
    ap.add_argument("--sdl-windows", default=next(iter(glob.glob(os.path.join(TOP, "build/sdl2-mingw/SDL2-*/x86_64-w64-mingw32"))
                                                       + glob.glob(os.path.join(TOP, "../dkc2/build/sdl2-mingw/SDL2-*/x86_64-w64-mingw32"))), ""))
    ap.add_argument("--stale", action="store_true", help="only say whether the packages are older than the newest source file")
    ap.add_argument("--list", help="a file with the names to take into the clean copy, one a line (for a private tree that git does not see)")
    ap.add_argument("--plant", choices=sorted(PLANTS), help="the test of this script: " + "; ".join("%s: %s" % kv for kv in sorted(PLANTS.items())))
    a = ap.parse_args()
    global LIST
    LIST = os.path.abspath(a.list) if a.list else None
    sys.stdout.reconfigure(line_buffering=True)
    if a.stale:
        sys.exit(stale())
    game = leak_check.Game(a.rom)                     # also checks that it is the ROM
    rom = game.rom
    mingw, sdl_windows = (os.path.abspath(a.mingw), os.path.abspath(a.sdl_windows)) if a.mingw and a.sdl_windows and not a.skip_windows else ("", "")
    if not mingw:
        print("Windows: NOT BUILT (%s)" % ("--skip-windows" if a.skip_windows else "no MinGW-w64 or no SDL2 for it: --mingw, --sdl-windows"))
    if not os.path.exists(os.path.join(a.sdl_linux, "lib/libSDL2.a")):
        fail("no static SDL2 in %s: run packaging/linux/build_sdl2.sh first" % a.sdl_linux)
    replays = [(n, os.path.join(TOP, "build/lockstep", n + ".replay")) for n in a.replays.split(",")]
    for n, p in replays:
        if not os.path.exists(p):
            fail("no replay %s (tools/pclockstep.py makes them)" % os.path.relpath(p, TOP))
    if not os.path.exists(a.reference):
        fail("no reference program %s" % a.reference)
    if not a.no_build:
        changed = sync()
        open(os.path.join(REL, "copied"), "w").write("the moment packaging/make_packages.py last made build/scratch/release/tree equal to the tree\n")
        print("copy: %d files that git would take, %d of them new or changed since the last time" % (len(listed()), len(changed)))
        generate(rom)
        build(a.jobs, mingw, a.sdl_linux, sdl_windows)
    systems = [(False, LINUX, ("dkc3", "dkc3_headless"))] + ([(True, WINDOWS, ("dkc3.exe", "dkc3_headless.exe"))] if mingw else [])
    programs = [os.path.join(TREE, folder, v, p) for _, folder, names in systems for v in VARIANTS for p in names]
    for p in programs:
        if not os.path.exists(p):
            fail("there is no %s" % os.path.relpath(p, TOP))
    if a.plant == "old-program":
        was = os.stat(programs[0])
        os.utime(programs[0], (1, 1))
        try: check_fresh(programs, not a.no_build or a.as_copied)
        finally: os.utime(programs[0], ns=(was.st_atime_ns, was.st_mtime_ns))       # the plant is gone again, whatever was said
        fail("--plant old-program was NOT noticed")
    check_fresh(programs, not a.no_build or a.as_copied)
    os.makedirs(OUT, exist_ok=True)
    made = []
    for windows, folder, _ in systems:
        for variant in VARIANTS:
            name = "dkc3-%s-x86_64%s.%s" % ("windows" if windows else "linux", "" if variant == "interpreted" else "-" + variant, "zip" if windows else "tar.gz")
            files = collect(variant, windows, mingw, a.sdl_linux, sdl_windows, name if not windows else name.replace("windows", "linux").replace(".zip", ".tar.gz"))
            if a.plant == "no-licence": del files["licences/lakesnes.txt"]
            if a.plant == "foreign-file": files["notes.txt"] = b"remember the milk\n"
            if a.plant == "leak" and not windows:
                sample = game.entry("sample", "sound/sample_", 2000)[1]
                files["dkc3"] = files["dkc3"] + sample[90:130]        # behind the program's end: it still loads, and only the leak check can refuse it
            if a.plant == "path" and windows == bool(mingw):
                program = "dkc3.exe" if windows else "dkc3"
                files[program] = files[program] + (TOP + "/pc/src/main.c").encode()
            check_list(files, windows)
            said = check_windows(files, mingw) if windows else check_linux(files)
            path = os.path.join(OUT, name)
            write(path, files, windows)
            made.append((path, windows, variant, said))
    with tempfile.TemporaryDirectory() as d:
        expected = reference(a.reference, a.rom, replays, a.limit, d)
    report, memories = [], {}
    try:
        for path, windows, variant, said in made:
            lines = []
            if leak_check.check_files(game, leak_check.contents(path), tell=lines.append):
                print("\n".join(re.sub(r"(/home/|Users.)[A-Za-z0-9_.-]+", r"\1<cut>", l) for l in lines))
                fail("the leak check found something in %s, see above" % os.path.basename(path))
            lines = [l for l in lines if not l.startswith("NOTE")]
            if windows and not shutil.which("wine"):
                lines.append("Windows: NOT RUN, there is no Wine here")
            else:
                more, memories[path] = try_out(path, windows, rom, replays, expected, a.limit, a.ticks, a.plant)
                lines += more
            report.append((path, variant, [said] + lines))
            print("checked: " + os.path.basename(path))
        if len(set(memories.values())) > 1:
            fail("the window programs of the packages do not end with the same memory, or do not write the same asset files: %s" % sorted(set(memories.values())))
        if a.plant:
            fail("--plant %s (%s) was NOT noticed: the packages are deleted all the same" % (a.plant, PLANTS[a.plant]))
    except BaseException:
        for path, *_ in made:
            if os.path.exists(path):
                os.unlink(path)                       # nothing that failed a check stays in build/packages
        raise
    for path, variant, lines in report:
        data = open(path, "rb").read()
        print("\n%s, %d bytes\n  SHA-1 %s\n  SHA-256 %s" % (os.path.relpath(path, TOP), len(data), hashlib.sha1(data).hexdigest(), hashlib.sha256(data).hexdigest()))
        print("  the game's code: %s" % ("NOT inside; run from the player's ROM by the interpreter" if variant == "interpreted"
                                           else "INSIDE, translated to machine code: to be passed on only if the user decides so (docs/release.md)"))
        for name, inside in sorted(leak_check.contents(path).items()):
            print("  %9d  %s" % (len(inside), name))
        for line in lines:
            print("  " + line)
    print("\nreference: %s; replays: %s" % (os.path.relpath(a.reference, TOP), ", ".join("%s (%d logic frames, SHA-1 %s)" % (n, expected[n][1], expected[n][0][:12]) for n, _ in replays)))
    print("Played by scripts under Linux here%s. Not tested: a person playing, a real display, sound by ear, a real controller, Windows itself, "
          "other Linux systems, macOS." % (" and under Wine" if mingw and shutil.which("wine") else ""))


if __name__ == "__main__":
    main()
