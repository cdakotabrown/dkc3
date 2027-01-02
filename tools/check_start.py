#!/usr/bin/env python3
"""The first start and the starts after it (docs/assets.md, "The first start"): the program writes its asset files out of the ROM once and then plays from them alone.
After ../dkc1/tools/check_start.py (same author); what differs is this game's rule for changed files (taken if they read, and named).

  tools/check_start.py [--exe build/pc/dkc3_headless] [--jobs 3] [--short] [part...]

parts, all without a name:
  table    pc/src/assets_table.h is what tools/asset_files.py makes today, and holds nothing but names and places
  same     the files the program writes are those of tools/assets_extract.py: the same names, the same bytes, in a PNG the same dots and colours; the list's lines the same
  image    --import writes the folder; the 4 MiB the program makes of it again are the ROM (SHA-1), and tools/assets_forms.py build() makes the same; a second import writes the same files
  play     with every file in baserom/ covered up (a mount of its own, unshare -rm): levels and recorded tours played from the folder print, line for line, what the same program prints
           with the ROM: all memory in every logic frame and the sound chip in every video frame, once with the original's code and once with the readable C
  spoiled  each file with one byte changed, then each file missing (--short: every 10th). Missing: refused, the file named. Changed: either refused with the file named, or taken with the
           file named as changed, and then the image differs from the ROM only in that file's places (or not at all: a remark, a colour for the eye)
  together a file and its line in contents.txt changed together, so that they agree with each other: refused, or the game is whole (--short: every 10th)
  wrong    another edition, another game, a changed byte, a short file: refused with a sentence, nothing written; a copier's header is taken off
  changed  a changed picture and a changed sample are seen in a play: the picture on the screen and the sound chip's memory differ, the game's own memory does not
  older    a folder whose list is of version 1 (tools/assets_extract.py's): nothing is called changed, a missing file is named

What a player sees of it (the window, the ROM dropped on it, kills at each step, a full disk) is tools/check_window.py first_start rom_beside_program killed disk_full files_*.
Last line: check_start: PASS or FAIL and the numbers."""
import argparse, hashlib, json, os, re, shutil, subprocess, sys, zlib
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game

ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
ap.add_argument("--exe", default=os.path.join(game.ROOT, "build/pc/dkc3_headless")); ap.add_argument("--rom", default=os.path.join(game.ROOT, "baserom/game.sfc"))
ap.add_argument("--out", help="work folder (default: check_start beside the program)"); ap.add_argument("--jobs", type=int, default=3); ap.add_argument("--short", action="store_true")
ap.add_argument("--levels", default="58,41,84,7,113,26"); ap.add_argument("--recordings", default="attract,placesa,areasa,end_cast,m_french,m_save,boss29")
ap.add_argument("--frames", type=int, default=3400)
ap.add_argument("parts", nargs="*")
args = ap.parse_args()
EXE, ROM = os.path.abspath(args.exe), os.path.abspath(args.rom)
OUT = os.path.abspath(args.out or os.path.join(os.path.dirname(EXE), "check_start"))
FOLDER = os.path.join(OUT, "assets")
SHA1 = open(os.path.join(game.ROOT, "baserom/game.sha1")).read().split()[0]
HIDE = 'for f in "$0"/*; do mount --bind /dev/null "$f" || exit 97; done; exec "$@"'
SIZE = 0x400000


class Failed(Exception): pass
def need(ok, text):
    if not ok: raise Failed(text)
def run(*command, hide=False, env={}, timeout=900):
    if hide: command = ("unshare", "-rm", "sh", "-c", HIDE, os.path.realpath(os.path.dirname(ROM))) + command
    clean = {k: v for k, v in os.environ.items() if k not in ("FRAMES", "LEVEL", "SEED", "RIGHT", "NATIVE", "HASH_EVERY", "ROM_OUT", "APU_LOG", "SHOT_AT", "SHOT_DIR")}
    p = subprocess.run(("nice",) + command, capture_output=True, text=True, errors="replace", timeout=timeout, cwd=game.ROOT, env=dict(clean, **env))
    need(p.returncode != 97, "the ROM cannot be covered up here (unshare -rm, mount --bind): " + p.stderr[-300:])
    return p
def files(folder): return {os.path.relpath(os.path.join(d, f), folder): os.path.join(d, f) for d, _, fs in os.walk(folder) for f in fs}
def sums(folder): return {n: hashlib.sha1(open(p, "rb").read()).hexdigest() for n, p in files(folder).items()}
def install(folder, rom=ROM):
    shutil.rmtree(folder, ignore_errors=True)
    return run(EXE, "--import", rom, folder)
def ready():
    if not os.path.exists(FOLDER + "/contents.txt"):
        p = install(FOLDER); need(p.returncode == 0, "--import: " + p.stderr)
def listed(folder):
    """-> {file: the places of its entry}, companions included"""
    import assets_forms as F
    out = {}
    for name, form, places, extra in F.contents(folder):
        out[name] = places
        if form == "pictures": out[name[:-5] + ".png"] = places
        if form == "packed": out[name[:-5] + F.INNER[json.load(open(os.path.join(folder, name)))["data"]][2]] = places
    return out
def image_of(folder, to):
    """-> (the 4 MiB or None, what the program said)"""
    if os.path.exists(to): os.remove(to)
    p = run(EXE, "--image", folder, to)
    if p.returncode: return None, p.stderr.strip()
    data = open(to, "rb").read(); os.remove(to)
    return data, p.stderr.strip()


def table():
    p = run(sys.executable, os.path.join(game.ROOT, "tools/asset_files.py"), "--check")
    need(p.returncode == 0, (p.stdout + p.stderr).strip()[-300:])
    return p.stdout.strip().split(": ", 2)[-1]


def same():
    import assets_extract as X, assets_forms as F
    p = install(FOLDER); need(p.returncode == 0, "--import: " + p.stderr)
    out = X.make()
    want = {file: body for *_, made in out for file, body in made.items()}
    have = files(FOLDER)
    need(set(have) - {"contents.txt"} == set(want), "other files than tools/assets_extract.py makes: %s" % sorted(set(have) ^ set(want) ^ {"contents.txt"})[:5])
    exact = png = 0
    for name, body in want.items():
        got = open(have[name], "rb").read()
        if got == body: exact += 1
        else:
            need(name.endswith(".png") and F.png_read(got) == F.png_read(body), "%s is not what tools/assets_extract.py makes" % name)
            png += 1
    lines = [l for l in open(FOLDER + "/contents.txt").read().splitlines() if not l.startswith(("#", "= "))][1:-1]
    need(lines == ["%s %s %s%s" % (name, form, ",".join("%X+%X" % p for p in places), " " + extra if extra else "") for name, form, places, extra, made in out], "the list's lines are not the Python tool's")
    return "%d files as tools/assets_extract.py makes them: %d byte for byte, %d PNG by dots and colours; %d lines of the list equal" % (exact + png, exact, png, len(lines))


def image():
    import assets_forms as F
    p = install(FOLDER)
    need(p.returncode == 0, "--import: " + p.stderr)
    first, back = sums(FOLDER), os.path.join(OUT, "image.bin")
    p = run(EXE, "--image", FOLDER, back, hide=True)
    need(p.returncode == 0 and hashlib.sha1(open(back, "rb").read()).hexdigest() == SHA1, "the folder does not give the ROM back: " + p.stderr)
    need(not p.stderr.strip(), "the program has something to say about its own fresh files: " + p.stderr)
    os.remove(back)
    need(hashlib.sha1(F.build(FOLDER)).hexdigest() == SHA1, "tools/assets_forms.py build() does not make the ROM of the program's files")
    need(run(EXE, "--import", ROM, FOLDER).returncode == 0 and sums(FOLDER) == first, "a second import wrote other files")
    need(not [n for n in os.listdir(OUT) if n.startswith("assets.")], "left beside the folder: %s" % os.listdir(OUT))
    covered = bytearray(SIZE)
    for name, form, places, extra in F.contents(FOLDER):
        for o, n in places:
            need(not any(covered[o:o + n]), "%s: a byte in two files" % name)
            covered[o:o + n] = b"\1" * n
    need(all(covered), "%d bytes of the ROM are in no file" % covered.count(0))
    return "%d files give the ROM back, SHA-1 %s; every byte in exactly one" % (len(first), SHA1[:8])


def play():
    ready()
    need(run(EXE, ROM, hide=True, env={"FRAMES": "10"}).returncode != 0, "the ROM is not covered up: the program still reads it")
    todo = []
    for mode in ("0", "1"):
        for l in args.levels.split(","): todo.append(("level %s" % l, mode, {"LEVEL": l, "SEED": "1", "FRAMES": str(args.frames)}, []))
        for n in args.recordings.split(","): todo.append((n, mode, {}, ["build/lockstep/%s_1.replay" % n]))
    for name, mode, env, more in todo:
        for m in more: need(os.path.exists(os.path.join(game.ROOT, m)), "no recording %s" % m)
    def one(job):
        name, mode, env, more = job
        env = dict(env, HASH_EVERY="1", APU_LOG="1", NATIVE=mode)
        how = "--parity" if mode == "0" else "--enhanced"          # the readable C takes no console time: tools/playcheck.py runs it so
        a, b = run(EXE, how, ROM, *more, env=env), run(EXE, how, FOLDER, *more, env=env, hide=True)
        lines = [l for l in a.stdout.splitlines() if l.startswith("LS ")]
        need(len(lines) > 100, "%s NATIVE=%s: only %d fingerprints: %s" % (name, mode, len(lines), a.stderr[-300:]))
        need((a.returncode, a.stdout) == (b.returncode, b.stdout), "%s NATIVE=%s: from the folder something else happens than with the ROM: %s" % (name, mode, b.stderr[-300:]))
        return len(lines), a.stdout.count("\nAPU ")
    with ThreadPoolExecutor(args.jobs) as pool: got = list(pool.map(one, todo))
    return "%d plays without the ROM equal to those with it (%d levels, %d recordings, each with the original's code and with the C): %d fingerprints, %d of the sound chip" % (
        len(todo), len(args.levels.split(",")), len(args.recordings.split(",")), sum(g[0] for g in got), sum(g[1] for g in got))


def spoiled():
    ready()
    rom, places = open(ROM, "rb").read(), listed(FOLDER)
    names = sorted(files(FOLDER))
    if args.short: names = names[::10] + (["contents.txt"] if "contents.txt" not in names[::10] else [])
    count = {"refused": 0, "taken": 0, "taken, the game the same": 0}
    def one(job):
        n, worker = job[1], os.path.join(OUT, "spoil%d" % job[0])
        path = os.path.join(worker, "assets", n)
        whole = open(path, "rb").read()
        body = bytearray(whole); body[(job[2] * 7919) % len(body)] ^= 1 << job[2] % 8
        open(path, "wb").write(body)
        got, said = image_of(worker + "/assets", worker + "/image.bin")
        os.remove(path)
        gone, said2 = image_of(worker + "/assets", worker + "/image.bin")
        open(path, "wb").write(whole)
        need(gone is None and "assets/%s is missing" % n in said2, "%s missing: %s" % (n, said2 or "taken"))
        if got is None:
            need("assets/%s is damaged" % n in said, "%s with a changed byte: refused without its name: %s" % (n, said))
            return "refused"
        need(n != "contents.txt", "contents.txt with a changed byte is taken")
        need("not as" in said and n in said, "%s with a changed byte: taken, but not named: %s" % (n, said))
        where = [i for i in range(SIZE) if got[i] != rom[i]] if got != rom else []
        need(all(any(o <= i < o + k for o, k in places[n]) for i in where), "%s with a changed byte: the image differs outside the file's places" % n)
        return "taken" if where else "taken, the game the same"
    def worker(k):
        folder = os.path.join(OUT, "spoil%d" % k)
        shutil.rmtree(folder, ignore_errors=True); shutil.copytree(FOLDER, folder + "/assets")
        out = [one((k, n, i)) for i, n in enumerate(names) if i % args.jobs == k]
        got, said = image_of(folder + "/assets", folder + "/image.bin")
        need(got == rom and not said, "the files put right again are refused or named: " + said)
        shutil.rmtree(folder)
        return out
    with ThreadPoolExecutor(args.jobs) as pool:
        for out in pool.map(worker, range(args.jobs)):
            for o in out: count[o] += 1
    need(count["refused"] and count["taken"], "no file was refused, or none taken: %s" % count)
    return "%d files: missing: each refused and named; a changed byte: %d refused and named, %d taken and named with the image changed only in the file's places, %d taken and named with the game the same" % (
        len(names), count["refused"], count["taken"], count["taken, the game the same"])


def together():
    ready()
    folder = os.path.join(OUT, "together")
    shutil.rmtree(folder, ignore_errors=True); shutil.copytree(FOLDER, folder + "/assets")
    names, path_list = sorted(set(files(FOLDER)) - {"contents.txt"}), folder + "/assets/contents.txt"
    lines, by = open(path_list, "rb").read(), {"file": 0, "whole": 0, "same": 0}
    rom = open(ROM, "rb").read()
    for i, n in enumerate(names[::10] if args.short else names):
        path = os.path.join(folder, "assets", n)
        whole = open(path, "rb").read()
        body = bytearray(whole); body[(i * 7919) % len(body)] ^= 1 << i % 8
        open(path, "wb").write(body)
        text, found = re.subn(rb"(?m)^(= %s \d+) \w{8}$" % re.escape(n.encode()), lambda m: m[1] + b" %08X" % zlib.crc32(body), lines[:lines.index(b"\nend ")])
        need(found == 1, "contents.txt does not name " + n)
        open(path_list, "wb").write(text + b"\nend %08X\n" % zlib.crc32(text))
        got, said = image_of(folder + "/assets", folder + "/image.bin")
        open(path, "wb").write(whole)
        if got is not None:                            # a byte that changes nothing in the game (a remark, a colour for the eye, the packing of a PNG): then the game has to be whole
            need(got == rom, "%s and its line changed: taken, and the game is another one" % n)
            need(not said, "%s and its line changed: named although the list agrees: %s" % (n, said))
            by["same"] += 1
            continue
        # a sheet and its .json, a packed block's data and its .json are read together: with the list agreeing nothing says which of the two was changed, and the
        # sentence may name the other one (with the list as it was, `spoiled` wants the changed file itself named)
        own, all_of_it = bool(re.search(r"assets/%s\.\w+ is damaged" % re.escape(n.rsplit(".", 1)[0]), said)), "together they are not the game" in said
        need(own or all_of_it, "%s and its line changed: %s" % (n, said))
        by["file" if own else "whole"] += 1
    open(path_list, "wb").write(lines)
    got, said = image_of(folder + "/assets", folder + "/image.bin")
    need(got == rom and not said, "the files put right again are refused or named: " + said)
    shutil.rmtree(folder)
    need(by["whole"], "no change was seen by the sum of the whole")
    return "%d files with their lines: %d refused by their form, %d by the sum of the whole, %d whose changed byte changes nothing (the game whole)" % (sum(by.values()), by["file"], by["whole"], by["same"])


def wrong():
    ready()
    rom = open(ROM, "rb").read()
    def change(at, v): d = bytearray(rom); d[at] = v; return bytes(d)
    cases = {"version 1.1": (change(0xFFDB, 1), "version 1.1"), "Europe": (change(0xFFD9, 2), "European, version 1.0"), "Japan, the same name": (change(0xFFD9, 0), "Japanese, version 1.0"),
             "Japan, its own name": (rom[:0xFFC0] + b"SUPER DONKEY KONG 3  " + bytes([rom[0xFFD5]]) + rom[0xFFD6:0xFFD9] + b"\0" + rom[0xFFDA:], "the Japanese edition"),
             "another game": (bytes(SIZE), "another game"), "one changed byte": (change(0x123456, rom[0x123456] ^ 1), "some bytes of it were changed"),
             "a copier's header": (bytes(512) + rom, ""), "a short file": (rom[:-1], "another size"), "an empty file": (b"", "another size"), "a long file": (rom + bytes(700), "another size"),
             "a copier's header on another game": (bytes(512) + bytes(SIZE), "another game")}
    folder = os.path.join(OUT, "wrong")
    for what, (body, sentence) in cases.items():
        need(len(body) in (0, SIZE - 1, SIZE, SIZE + 512, SIZE + 700), what + ": the case itself is wrong")
        path = os.path.join(OUT, "wrong.sfc")
        open(path, "wb").write(body)
        p = install(folder, path)
        os.remove(path)
        if what == "a copier's header":               # taken off, as in the window program
            need(p.returncode == 0 and sums(folder) == sums(FOLDER), "a ROM with a copier's header: " + p.stderr); shutil.rmtree(folder); continue
        need(p.returncode == 1 and sentence in p.stderr, "%s: exit %d, %s" % (what, p.returncode, p.stderr))
        need(not os.path.exists(folder) and not os.path.exists(folder + ".new"), what + ": something was written")
    return "%d files refused with a sentence, 1 with a copier's header taken" % (len(cases) - 1)


def changed():
    """A sheet of the objects' pictures gets other dots, a sample other sound: the play's logic stays the same, the picture and the sound chip's memory do not."""
    import assets_forms as F
    ready()
    level, frames, shots_at = args.levels.split(",")[0], 1500, list(range(300, 1500, 100))
    folder = os.path.join(OUT, "changed")
    def play(where, name):
        d = os.path.join(OUT, "shots_" + name)
        shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
        p = run(EXE, "--parity", where, env={"LEVEL": level, "SEED": "1", "FRAMES": str(frames), "HASH_EVERY": "1", "APU_LOG": "1", "SHOT_AT": ",".join(map(str, shots_at)), "SHOT_DIR": d})
        need(p.returncode == 0, "the play from %s: %s" % (name, p.stderr[-300:]))
        ls = [l.split() for l in p.stdout.splitlines() if l.startswith("LS ")]
        apu = [l.split() for l in p.stdout.splitlines() if l.startswith("APU ")]
        shots = sorted(os.listdir(d))
        need(len(ls) > 600 and len(apu) > 600 and len(shots) == len(shots_at), "the play from %s is too short or lacks pictures (%d, %d, %s)" % (name, len(ls), len(apu), shots))
        picture = [open(os.path.join(d, f), "rb").read() for f in shots]
        shutil.rmtree(d)
        return {"logic": [l[3] for l in ls], "video": [l[5] for l in ls if len(l) > 5], "sound": [a[2] for a in apu], "heard": [a[4] for a in apu], "picture": picture}, p.stderr
    base, said = play(FOLDER, "unchanged")
    need(not said.strip(), "the unchanged folder is named as changed: " + said)
    def with_change(file, change):
        shutil.rmtree(folder, ignore_errors=True); shutil.copytree(FOLDER, folder)
        path = os.path.join(folder, file)
        new = change(open(path, "rb").read())
        open(path, "wb").write(new)
        got, said = play(folder, "changed")
        need(file in said and "not as" in said, "%s changed: the program does not name it: %s" % (file, said))
        return got
    def other_dots(data):                               # every dot that is not see-through gets the next colour of its line
        w, h, dots, colours = F.png_read(data)
        return F.png_write(w, h, bytes(v if not v & 15 else (v & 0xF0) | (v & 15) % 15 + 1 for v in dots), colours)
    def other_sound(data):                              # the chip's bytes changed (every block's first two samples), and the sound made anew from them, as a tool for samples would
        at = data.index(b"brr ") + 8
        brr = bytearray(data[at:at + int.from_bytes(data[at - 4:at], "little")])
        for k in range(4 + 1, len(brr), 9): brr[k] ^= 0x33
        return F.sample_write(bytes(brr))
    found, read_as_data = {}, []
    for kind, names, change, key in (("picture", sorted(n for n in files(FOLDER) if n.startswith("sprites/pictures_") and n.endswith(".png")), other_dots, "picture"),
                                     ("sample", sorted(n for n in files(FOLDER) if n.endswith(".wav")), other_sound, "sound")):
        tried = 0
        for file in names:
            tried += 1
            got = with_change(file, change)
            if got["logic"] != base["logic"]:
                # Not every record of a sheet is a plain picture: sprites/pictures_40C9 holds number $4286, whose first three "places" are (1,4), (2,10), (0,0) and whose
                # "dots" the drawing routine reads as something else (with other dots it draws 5 sprites fewer from logic frame 1168 of level 58: OamPos $82 is $D0, not
                # $E4; found 2026-12-31 by halving the sheet). Such a sheet is named in the result and the search goes on; a sample may never do this.
                need(kind == "picture", "%s changed: the game's own memory differs: the play went another way" % file)
                read_as_data.append(file)
                continue
            if got[key] != base[key]:
                if kind == "picture": need(got["video"] != base["video"], "%s: the picture differs but the video memory does not" % file)
                found[kind] = (file, tried, sum(a != b for a, b in zip(got["sound"], base["sound"])), sum(a != b for a, b in zip(got["heard"], base["heard"])),
                               sum(a != b for a, b in zip(got["picture"], base["picture"])))
                break
        need(kind in found, "no changed %s was seen in the play of level %s (%d tried)" % (kind, level, tried))
    shutil.rmtree(folder, ignore_errors=True)
    return "level %s, %d frames: %s changed (dots): %d of the %d pictures taken (every 100th logic frame from 300) differ, the game's own memory in none of %d frames; %s changed: the sound chip's memory differs in %d video frames, its echo buffer in %d, the game's own memory in none; sheets tried before whose dots the game reads as data (its memory differs): %s" % (
        level, frames, found["picture"][0], found["picture"][4], len(shots_at), len(base["logic"]), found["sample"][0], found["sample"][2], found["sample"][3], ", ".join(read_as_data) or "none")


def older():
    """A folder with the list of version 1, as tools/assets_extract.py writes it (no lines with =): nothing is known of what a file was, so nothing is called changed;
    a changed file is taken in silence, a missing one named. (2026-12-31: the program called all 1044 files of such a folder changed, and named a sheet's .json when the
    .png was missing; found by tools/check_assets_load.py.)"""
    ready()
    folder, rom, places = os.path.join(OUT, "older"), open(ROM, "rb").read(), listed(FOLDER)
    shutil.rmtree(folder, ignore_errors=True); shutil.copytree(FOLDER, folder + "/assets")
    path = folder + "/assets/contents.txt"
    lines = [l for l in open(path, "rb").read().split(b"\n") if l and not l.startswith((b"#", b"= ", b"end "))]
    need(lines[0] == b"dkc3 assets 2", "the list begins with %r" % lines[0])
    lines[0] = b"dkc3 assets 1"
    body = b"\n".join(lines)
    open(path, "wb").write(body + b"\nend %08X\n" % zlib.crc32(body))
    got, said = image_of(folder + "/assets", folder + "/image.bin")
    need(got == rom and not said, "a folder of version 1: %s" % (said or "not the ROM"))
    names = sorted(files(folder + "/assets"))
    plain = next(n for n in names if n.startswith("sound/") and n.endswith(".bin"))
    sheet = next(n for n in names if n.startswith("sprites/pictures_") and n.endswith(".png"))
    whole = open(folder + "/assets/" + plain, "rb").read()
    open(folder + "/assets/" + plain, "wb").write(whole[:100] + bytes([whole[100] ^ 1]) + whole[101:])
    got, said = image_of(folder + "/assets", folder + "/image.bin")
    where = [i for i in range(SIZE) if got[i] != rom[i]] if got else []
    need(got is not None and not said and where and all(any(o <= i < o + k for o, k in places[plain]) for i in where), "%s changed in a folder of version 1: %s" % (plain, said or "refused, or the image is wrong"))
    open(folder + "/assets/" + plain, "wb").write(whole)
    os.remove(folder + "/assets/" + sheet)
    got, said = image_of(folder + "/assets", folder + "/image.bin")
    need(got is None and "assets/%s is missing" % sheet in said, "%s missing in a folder of version 1: %s" % (sheet, said or "taken"))
    shutil.rmtree(folder)
    return "a list of version 1: the ROM, no file called changed; %s changed: taken in silence; %s missing: named" % (plain, sheet)


def main():
    parts = [table, same, image, play, spoiled, together, wrong, changed, older]
    unknown = set(args.parts) - {p.__name__ for p in parts}
    if unknown: sys.exit("no such part: %s" % " ".join(sorted(unknown)))
    os.makedirs(OUT, exist_ok=True)
    failed, said = [], []
    for p in parts:
        if args.parts and p.__name__ not in args.parts: continue
        try: said.append("%s: %s" % (p.__name__, p())); print("ok     " + said[-1], flush=True)
        except (Failed, subprocess.TimeoutExpired) as e: failed.append(p.__name__); print("FAILED %s: %s" % (p.__name__, e), flush=True)
    print("check_start: %s: %d of %d parts%s" % ("FAIL" if failed else "PASS", len(said), len(said) + len(failed), "; failed: " + ", ".join(failed) if failed else ""))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
