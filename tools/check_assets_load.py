#!/usr/bin/env python3
"""The PC program's loader of asset files (pc/src/assets*.c) against tools/assets_forms.py build(), which it is a port of.

  tools/check_assets_load.py [--exe build/pc/dkc3_headless] [--files build/assets/files] [--packed 2]

1. The 4 MiB the program makes from the extracted files has the ROM's SHA-1 (the program writes what it will play with: env ROM_OUT).
2. One file of each form changed in a copy of the folder (for packed blocks: --packed of each kind of block and data): the program's image is the one
   build() makes from the same folder, it is not the ROM, and it differs from the ROM only in the places contents.txt gives that file.
3. Refusals: a missing file, and files that are malformed in the ways the forms name. The program must end with an error that names the file, and
   build() must refuse the same folder. A refusal by only one of the two is a FAIL.
The copies lie in build/assets/check_load/ (ignored by git); the folder of files itself is never written to."""
import argparse, hashlib, json, os, shutil, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game, assets_forms as forms

OUT = os.path.join(game.ROOT, "build/assets/check_load")


def copy_of(files, name):
    """a folder with links to all files; the ones to change are made real copies by edit()"""
    to = os.path.join(OUT, name)
    if os.path.isdir(to): shutil.rmtree(to)
    for root, _, names in os.walk(files):
        rel = os.path.relpath(root, files)
        os.makedirs(os.path.join(to, rel), exist_ok=True)
        for n in names: os.link(os.path.join(root, n), os.path.join(to, rel, n))
    return to


def edit(folder, name, change):
    """change: bytes -> bytes, or None to take the file away"""
    path = os.path.join(folder, name)
    data = open(path, "rb").read()
    os.unlink(path)                                      # the link, not the file it shares with the original folder
    if change is not None: open(path, "wb").write(change(data))


def program(exe, folder):
    """-> (image or None, the program's message)"""
    out = os.path.join(OUT, "image.bin")
    if os.path.exists(out): os.unlink(out)
    p = subprocess.run([exe, folder], env=dict(os.environ, ROM_OUT=out), capture_output=True, text=True, timeout=600)
    if p.returncode: return None, p.stderr.strip()
    data = open(out, "rb").read(); os.unlink(out)
    return data, ""


def python(folder):
    try: return forms.build(folder), ""
    except forms.Bad as e: return None, str(e)


def png_change(at):
    def change(data):
        w, h, dots, colours = forms.png_read(data)
        dots = bytearray(dots); dots[at(w, h, dots)] ^= 1
        return forms.png_write(w, h, bytes(dots), colours)
    return change


def text_number(data, digits):
    """the first number of a text of numbers gets another value"""
    s = data.decode()
    return (("%0*X" % (digits, int(s[:digits], 16) ^ 1)) + s[digits:]).encode()


def word_again(data):
    """the first word that is not the one before it becomes that one"""
    w = data.decode().split()
    k = next(i for i in range(1, len(w)) if w[i] != w[i - 1])
    w[k] = w[k - 1]
    return "".join(" ".join(w[i:i + 16]) + "\n" for i in range(0, len(w), 16)).encode()


def no_code(data):
    """a character that the language's tree does not have, at the end of the first line of text"""
    lines = data.decode().split("\n")
    k = next(i for i, l in enumerate(lines) if l and not l.startswith("===") and not l.startswith("#"))
    lines[k] += "\\FE"
    return "\n".join(lines).encode()


def swap_letters(data):
    lines = data.decode().split("\n")
    for i, l in enumerate(lines):
        if l.startswith("===") or l.startswith("#"): continue
        for k in range(len(l) - 1):
            if l[k].isalpha() and l[k + 1].isalpha() and l[k] != l[k + 1]:
                lines[i] = l[:k] + l[k + 1] + l[k] + l[k + 2:]
                return "\n".join(lines).encode()
    raise RuntimeError("no two letters to swap")


def wav_change(data):
    """another nibble in the chip's bytes, and the sound made anew from them: an edit as a tool for samples would make it"""
    at = data.index(b"brr ") + 8
    brr = bytearray(data[at:at + int.from_bytes(data[at - 4:at], "little")])
    brr[4 + 9 + 3] ^= 0x10
    return forms.sample_write(bytes(brr))


def wav_sound_only(data):
    at = data.index(b"data") + 8
    return data[:at + 40] + bytes([data[at + 40] ^ 1]) + data[at + 41:]


def json_change(key):
    def change(data):
        text = data.decode()
        if key == "head":                                 # a picture's first head byte
            at = text.index('"head":[') + 8
            end = at
            while text[end].isdigit(): end += 1
            return (text[:at] + str(int(text[at:end]) ^ 1) + text[end:]).encode()
        raise RuntimeError(key)
    return change


def main():
    ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
    ap.add_argument("--exe", default=os.path.join(game.ROOT, "build/pc/dkc3_headless"))
    ap.add_argument("--files", default=os.path.join(game.ROOT, "build/assets/files"))
    ap.add_argument("--packed", type=int, default=2, help="how many packed blocks of each kind get changed data")
    a = ap.parse_args()
    exe, files = os.path.abspath(a.exe), os.path.abspath(a.files)
    rom = open(os.path.join(game.DIR, game.ROM), "rb").read()
    os.makedirs(OUT, exist_ok=True)
    listed = forms.contents(files)
    places = {name: p for name, _, p, _ in listed}
    failed = 0

    # 1
    image, said = program(exe, files)
    if image is None: print("FAIL the program refuses the extracted files: %s" % said); return 1
    same = image == rom
    print("%s the image from %d files: SHA-1 %s, the ROM's is %s" % ("ok  " if same else "FAIL", len(listed), hashlib.sha1(image).hexdigest(), hashlib.sha1(rom).hexdigest()))
    failed += not same

    # 2
    by_form = {}
    for name, form, _, _ in listed: by_form.setdefault(form, []).append(name)
    changes = []                                         # (what, the entry in contents.txt, the file to change, the change)
    first = lambda form, k=0: by_form[form][k]
    changes.append(("plain", first("plain"), first("plain"), lambda d: bytes([d[0] ^ 1]) + d[1:]))
    changes.append(("hex", first("hex"), first("hex"), lambda d: text_number(d, 2)))
    changes.append(("words", first("words"), first("words"), lambda d: text_number(d, 4)))
    changes.append(("tiles", first("tiles"), first("tiles"), png_change(lambda w, h, dots: 3 * w + 5)))
    changes.append(("tiles2", first("tiles2"), first("tiles2"), png_change(lambda w, h, dots: 3 * w + 5)))
    def other_colour(d):
        w, h, dots, colours = forms.png_read(d)
        colours[1] = (colours[1][0] ^ 8, colours[1][1], colours[1][2])
        return forms.png_write(w, h, dots, colours)
    changes.append(("colours", first("colours"), first("colours"), other_colour))
    changes.append(("sample", first("sample", 3), first("sample", 3), wav_change))
    for name in by_form["text"][:2]: changes.append(("text", name, name, swap_letters))
    with_tiles = [n for n in by_form["pictures"] if any(p["tiles"] for p in json.load(open(os.path.join(files, n))))]
    def a_dot(w, h, dots): return next(i for i in range(len(dots)) if dots[i] & 15)
    changes.append(("pictures: a dot", with_tiles[0], with_tiles[0][:-5] + ".png", png_change(a_dot)))
    changes.append(("pictures: a head", with_tiles[1], with_tiles[1], json_change("head")))
    kinds = {}
    for name in by_form["packed"]:
        note = json.load(open(os.path.join(files, name)))
        kinds.setdefault((note["form"], note["data"]), []).append((note["bytes"], name))
    for (form, inner), names in sorted(kinds.items()):
        for size, name in sorted(names)[len(names) // 2:len(names) // 2 + a.packed]:       # blocks of middle size: our own packer must fit them into their place
            data_file = name[:-5] + forms.INNER[inner][2]
            if inner in ("tiles", "tiles2"): change = png_change(lambda w, h, dots: 11 * w + 2)
            elif inner == "words" and form == "tilemap": change = word_again     # a map is packed tightly: a change that makes it no longer has no room
            elif inner == "words": change = lambda d: text_number(d, 4)
            else: change = lambda d: bytes([d[0] ^ 1]) + d[1:]
            changes.append(("packed %s of %s, %d bytes" % (form, inner, size), name, data_file, change))
    for what, entry, file, change in changes:
        folder = copy_of(files, "changed")
        edit(folder, file, change)
        want, why = python(folder)
        got, said = program(exe, folder)
        if want is None or got is None:
            agree = want is None and got is None
            print("%s %-36s %s: build() %s; the program %s" % ("----" if agree else "FAIL", what, file, "refuses: " + why if want is None else "takes it", "refuses: " + said if got is None else "takes it"))
            failed += not agree
            continue
        where = [i for i in range(forms.SIZE) if got[i] != rom[i]]
        inside = all(any(o <= i < o + n for o, n in places[entry]) for i in where)
        ok = got == want and where and inside
        print("%s %-36s %s: %d bytes of the image are not the ROM's, %s; the image %s build()'s" % ("ok  " if ok else "FAIL", what, file, len(where),
              "all in the file's places" if inside else "NOT all in the file's places", "is" if got == want else "is NOT"))
        failed += not ok

    # 3
    refusals = [
        ("a file taken away", first("hex"), None),
        ("a sheet taken away", with_tiles[0][:-5] + ".png", None),
        ("hex: a word that is no number", first("hex"), lambda d: b"XY" + d[2:]),
        ("hex: one byte too many", first("hex"), lambda d: d + b"00\n"),
        ("words: three digits", first("words"), lambda d: d[:3] + d[4:]),
        ("plain: one byte short", first("plain"), lambda d: d[:-1]),
        ("tiles: a PNG cut off", first("tiles"), lambda d: d[:len(d) // 2]),
        ("tiles: a byte of the PNG changed", first("tiles"), lambda d: d[:60] + bytes([d[60] ^ 0x40]) + d[61:]),
        ("colours: one colour more", first("colours"), lambda d: (lambda w, h, dots, c: forms.png_write(w, h, dots, c + [(0, 0, 0)]))(*forms.png_read(d))),
        ("sample: the sound changed, not the chunk", first("sample", 3), wav_sound_only),
        ("text: a character without a code", by_form["text"][0], no_code),
        ("text: a group's line without its bits", by_form["text"][0], lambda d: d.replace(b" last bits ", b" last ", 1)),
        ("text: a group taken away", by_form["text"][0], lambda d: d[:d.rindex(b"=== ")]),
        ("pictures: a number that is no byte", with_tiles[1], lambda d: d.replace(b'"head":[', b'"head":[300,', 1)),
        ("packed: a .json cut off", by_form["packed"][0], lambda d: d[:len(d) // 2]),
        ("contents.txt: a line changed", "contents.txt", lambda d: d.replace(b"+", b"+1", 1)),
    ]
    for what, file, change in refusals:
        folder = copy_of(files, "changed")
        edit(folder, file, change)
        want, why = python(folder)
        got, said = program(exe, folder)
        named = os.path.basename(file) in said or file in said
        ok = want is None and got is None and named
        print("%s %-42s %s | the program: %s | build(): %s" % ("ok  " if ok else "FAIL", what, file, said[:150] if got is None else "TAKES IT", why[:110] if want is None else "TAKES IT"))
        failed += not ok
    shutil.rmtree(os.path.join(OUT, "changed"), ignore_errors=True)
    print("check_assets_load: %s" % ("OK" if not failed else "%d FAILED" % failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
