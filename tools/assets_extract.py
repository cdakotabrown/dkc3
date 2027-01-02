#!/usr/bin/env python3
"""The asset files, made from the user's ROM: build/assets/files (ignored by git; nothing of it may be copied into a tracked file).

  tools/assets_extract.py            writes the files and contents.txt, prints how many there are of each form
  tools/assets_extract.py build      makes the ROM again from the files alone (tools/assets_forms.py) and compares its SHA-1
The forms: tools/assets_forms.py, docs/assets.md. The check with planted faults: tools/assets_check.py extract."""
import hashlib, os, shutil, subprocess, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game, unpack, assets, assets_account, assets_colours, assets_forms as F

FILES = os.path.join(assets.OUT, "files")
ROM = assets.ROM
SIZE = 0x400000
TILE_KINDS = ("tiles or tile map, as it is", "sent to VRAM as it is: tiles or tile map")
HEX_KINDS = ("table", "list", "level: header", "level: shared header", "what is solid in the blocks", "tree of characters", "HDMA table")
INNER_BY_KIND = {"packed tiles": "tiles", "packed pictures": "plain", "packed map of blocks": "words", "packed blocks of tiles": "words", "packed tile map": "words"}


stats = {}
recipes = {}        # file -> what the program must know to write it from the ROM (tools/asset_files.py -> pc/src/assets_table.h): forms, and for each tile or picture its line of colours; the lines as sets of the watch


class Painted(list): pass                                 # the line of each tile, and .sets: the watch's set of colours of line 1, 2, ...


def plan():
    """-> [(file, form, [(offset, bytes)], extra, contents of the files {name: bytes})] covering the ROM once"""
    entries, notes, c = assets_account.account()
    taken, out, names = bytearray(SIZE), [], set()
    col = assets_colours.Colours(ROM)
    stats.clear(); stats.update(plays=len(col.plays))
    recipes.clear()
    recipes[None] = col

    def tally(key, n=1): stats[key] = stats.get(key, 0) + n

    def tiles_form(data, sure):
        """-> (form, paint) for a block that is tiles (sure) or may be: by the depth plays showed it with. None: not seen as tiles"""
        bits, seen, full = col.bits_of(data)
        if not bits or (not sure and 10 * seen < full):
            if not sure or len(data) % 32: return None, None
            bits = 4
        lines, colours, known, full = col.paint(data, bits)
        lines = Painted(lines); lines.sets = col.last
        tally("tiles of %d bits" % bits, len(data) // (8 * bits)); tally("tiles that are not empty", full); tally("tiles whose colours a play showed", known)
        tally("blocks of tiles of %d bits" % bits)
        return ("tiles" if bits == 4 else "tiles2"), (lines, colours)

    def free(o, n): return o + n <= SIZE and not any(taken[o:o + n])

    def add(name, form, places, extra, made):
        for o, n in places: taken[o:o + n] = b"\1" * n
        out.append((name, form, places, extra, made))
        names.update(made)

    def unique(name, o, ending):
        return name + ending if name + ending not in names else "%s_%06X%s" % (name, assets_account.address(o), ending)

    # packed blocks: the data in its own form, the packer's commands beside it
    for a, p in sorted(c.packed.items()):
        form, n, kind, users, data, name = p[:6]
        o = a & 0x3FFFFF
        if data is None or not free(o, n): continue
        inner, paint = INNER_BY_KIND.get(kind, "plain"), None
        if inner == "tiles":
            inner, paint = tiles_form(data, True) if data else (None, None)
            if inner is None: inner = "plain"
        if inner == "words" and len(data) % 2: inner = "plain"
        body, note = F.packed_write(ROM, a, form, inner, (lambda d, p=paint: p) if paint else None)
        add(name + ".json", "packed", [(o, n)], "", {name + ".json": note, name + F.INNER[inner][2]: body})
        recipes[name + ".json"] = dict(packed=form, inner=inner, lines=paint[0] if paint else [], sets=paint[0].sets if paint else [])

    # the objects' pictures: a new sheet after 320 numbers, or when a 16th line of colours would be needed
    by_address = {}
    for number, (a, head, tiles) in sorted(assets.pictures().items()): by_address.setdefault(a, []).append(number)
    sheets, lines = [[]], {}
    for a, numbers in sorted(by_address.items(), key=lambda x: x[1][0]):
        _, head, tiles = assets.pictures()[numbers[0]]
        o, n = a & 0x3FFFFF, head + 32 * tiles
        if not free(o, n): continue
        taken[o:o + n] = b"\1" * n
        hl = 8 if numbers[0] >= assets.FIRST_WITH_TILES else 5
        c = col.of_picture(ROM[o + head:o + n]) if tiles else None
        if tiles: tally("pictures with tiles"); tally("pictures whose colours a play showed", c is not None)
        if len(sheets[-1]) >= 320 or (c is not None and c not in lines and len(lines) == 15): sheets.append([]); lines = {}
        if c is not None: lines.setdefault(c, len(lines) + 1)
        sheets[-1].append((o, n, (numbers, ROM[o:o + hl], ROM[o + hl:o + head], ROM[o + head:o + n], lines.get(c, 0)), c))
    for items in sheets:
        if not items: continue
        name = "sprites/pictures_%04X" % items[0][2][0][0]
        order = {}
        for x in items:
            if x[3] is not None: order[x[2][4]] = x[3]
        colours = list(assets_colours.GREY4)
        for k in sorted(order): colours += col.rows(order[k], 4)
        png, js = F.pictures_write([x[2] for x in items], colours)
        add(name + ".json", "pictures", [(o, n) for o, n, _, _ in items], "", {name + ".json": js, name + ".png": png})
        recipes[name + ".json"] = dict(lines=[x[2][4] for x in items], sets=[order[k] for k in sorted(order)])
        assert sorted(order) == list(range(1, len(order) + 1))

    # texts: a file for each language
    for language in range(unpack.LANGUAGES):
        starts = sorted(unpack.text_place(ROM, language, g)[0] & 0x3FFFFF for g in range(1, unpack.text_groups(ROM, language) + 1))
        places, groups_ = [], []
        for group in range(1, unpack.text_groups(ROM, language) + 1):
            chars, n, used = unpack.text(ROM, language, group)
            o = unpack.text_place(ROM, language, group)[0] & 0x3FFFFF
            later = [s for s in starts if s > o]
            own = min(n, later[0] - o) if later else n                     # the last word that is read may be the next group's first
            bits = 8 * n - used
            tail = int.from_bytes(b"".join(ROM[o + i + 1:o + i + 2] + ROM[o + i:o + i + 1] for i in range(0, n, 2)), "big") & ((1 << bits) - 1)
            places.append((o, own)); groups_.append((chars, tail, bits))
        if all(free(o, n) for o, n in places):
            name = "texts/language_%d.txt" % language
            add(name, "text", places, str(language), {name: F.text_write(groups_)})

    return entries, c, taken, out, names, add, unique, free, tiles_form


def make():
    entries, c, taken, out, names, add, unique, free, tiles_form = plan()

    def single(o, n, kind, name):
        data = ROM[o:o + n]
        if kind == "sound: sample": return ".wav", "sample", F.sample_write(data), None
        if kind == "colours" and n <= 512: return ".png", "colours", F.colours_write(data), None
        if kind in TILE_KINDS or kind == "picture: tiles":
            form, paint = tiles_form(data, kind == "picture: tiles")
            if form: return ".png", form, F.tiles_write(data, paint, 4 if form == "tiles" else 2), dict(lines=paint[0], sets=paint[0].sets)
            if n % 2 == 0: return ".txt", "words", F.words_write(data), None   # no play showed it as tiles: probably a map of tiles
        raise F.Bad("no form")

    for o, n, kind, name, loader in entries:
        if not free(o, n): continue
        pieces = [(o + k, min(480, n - k)) for k in range(0, n, 480)] if kind == "colours" and n > 512 else [(o, n)]
        for po, pn in pieces:
            try: ending, form, body, recipe = single(po, pn, kind, name)
            except F.Bad: continue
            if kind in ("colours",) or kind.startswith("sent to VRAM"): name2 = "%s/%06X" % ("palettes" if kind == "colours" else "tiles/sent", assets_account.address(po))
            else: name2 = name
            file = unique(name2, po, ending)
            add(file, form, [(po, pn)], "", {file: body})
            if recipe: recipes[file] = recipe

    # tables and lists as text, everything else as it is: one file for each name, its stretches in the order of the ROM
    rest = {}
    for o, n, kind, name, loader in entries:
        at = o
        while at < o + n:
            if taken[at]: at += 1; continue
            end = at
            while end < o + n and not taken[end]: end += 1
            form = "hex" if kind in HEX_KINDS else "plain"
            places = rest.setdefault((name + (".txt" if form == "hex" else ".bin"), form), [])
            # stretches that touch are one place: how the accounting cuts a file's bytes (it cuts more when a sister's ROM is there to compare with) must not show in the list
            if places and places[-1][0] + places[-1][1] == at: places[-1] = (places[-1][0], places[-1][1] + end - at)
            else: places.append((at, end - at))
            at = end
    for (file, form), places in sorted(rest.items()):
        if file in names: file = file[:-4] + "_rest" + file[-4:]
        data = b"".join(ROM[o:o + n] for o, n in places)
        add(file, form, places, "", {file: F.hex_write(data) if form == "hex" else data})
    if not all(taken): sys.exit("assets_extract.py: %d bytes are in no file" % taken.count(0))
    return out


def write(out):
    if os.path.exists(FILES): shutil.rmtree(FILES)
    lines = ["dkc3 assets 1"]
    for name, form, places, extra, made in out:
        for file, body in made.items():
            path = os.path.join(FILES, file)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            open(path, "wb").write(body)
        lines.append("%s %s %s%s" % (name, form, ",".join("%X+%X" % p for p in places), " " + extra if extra else ""))
    lines.append("end %08X" % zlib.crc32("\n".join(lines).encode()))
    open(os.path.join(FILES, "contents.txt"), "w").write("\n".join(lines) + "\n")


def ignored():
    r = subprocess.run(["git", "check-ignore", "-q", FILES], cwd=game.ROOT)
    return r.returncode == 0


def counts(out):
    by = {}
    for name, form, places, extra, made in out:
        f, b = by.get(form, (0, 0))
        by[form] = (f + len(made), b + sum(n for _, n in places))
    return by


def report(out):
    if not ignored(): sys.exit("build/assets/files is not ignored by git: nothing written")
    by = counts(out)
    for form, (files, n) in sorted(by.items(), key=lambda x: -x[1][1]): print("  %-9s %5d files  %8d bytes of the ROM  %6.2f %%" % (form, files, n, 100 * n / SIZE))
    print("  %-9s %5d files  %8d bytes" % ("all", sum(f for f, _ in by.values()) + 1, sum(n for _, n in by.values())))
    kinds = {}
    for name, form, places, extra, made in out:
        k = name.split("/")[0] + " (" + form + ")"
        kinds[k] = kinds.get(k, 0) + (len(places) if form in ("pictures", "text") else 1)
    print("colours, from %d watched plays: %s" % (stats.get("plays", 0), ", ".join("%s %d" % kv for kv in sorted(stats.items()) if kv[0] != "plays")))
    print("items: " + ", ".join("%s %d" % kv for kv in sorted(kinds.items())))


def rebuilt():
    """-> (the ROM made from the files, or None; what was wrong)"""
    try: return F.build(FILES), ""
    except F.Bad as e: return None, str(e)


def check():
    """-> number of faults"""
    out = make()
    write(out)
    report(out)
    bad = 0
    rom, why = rebuilt()
    want = open(os.path.join(game.ROOT, "baserom/game.sha1")).read().split()[0]
    got = hashlib.sha1(rom).hexdigest() if rom else why
    same = rom == ROM and got == want
    print("round trip: the ROM made from the files alone has SHA-1 %s: %s" % (got, "the ROM's" if same else "NOT the ROM's (%s)" % want))
    bad += not same
    # each form on its own: file -> bytes -> file must be the same file
    # awake? one thing changed in a file of each form: the result must differ from the ROM, or the file must be refused
    planted = found = 0
    seen = set()
    for name, form, places, extra, made in out:
        if form in seen: continue
        seen.add(form)
        file = name if form != "packed" else next(f for f in made if not f.endswith(".json"))
        if form == "pictures": file = name[:-5] + ".png"
        path = os.path.join(FILES, file)
        old = open(path, "rb").read()
        new = bytearray(old)
        if file.endswith(".png"):                        # a dot of the first tile gets another colour
            w, h, dots, colours = F.png_read(old)
            if form == "colours": colours = [((colours[0][0] + 8) & 255,) + tuple(colours[0][1:])] + colours[1:]
            else: dots = bytes([dots[0] ^ 1]) + dots[1:]
            new = F.png_write(w, h, dots, colours)
        elif file.endswith(".wav"): new[60] ^= 0x10      # a sample of the sound
        elif file.endswith(".txt"):
            k = next(i for i in range(len(new) - 1, 0, -1) if chr(new[i]) in "0123456789abcdefghijklmnopqrstuvwxyzABCDEF" and new[i - 1] != 0x5C and new[i - 2] != 0x5C and chr(new[i - 1]) != "=")
            new[k] = ord("1") if new[k] != ord("1") else ord("2")
        else: new[len(new) // 2] ^= 1
        open(path, "wb").write(new)
        rom2, why = rebuilt()
        open(path, "wb").write(old)
        planted += 1
        if rom2 is None or rom2 != ROM: found += 1
        else: print("  planted in %s (%s): NOT noticed" % (file, form))
    os.rename(os.path.join(FILES, out[0][0]), os.path.join(FILES, out[0][0]) + ".away")
    rom2, why = rebuilt()
    os.rename(os.path.join(FILES, out[0][0]) + ".away", os.path.join(FILES, out[0][0]))
    planted += 1; found += rom2 is None
    rom3, _ = rebuilt()
    if rom3 != ROM: bad += 1; print("  after the planted faults were taken back the files no longer give the ROM")
    print("planted: one change in a file of each form (%s) and one file taken away: %d of %d noticed" % (", ".join(sorted(seen)), found, planted))
    return bad + (found != planted)


def main():
    if sys.argv[1:] == ["build"]:
        rom, why = rebuilt()
        if rom is None: sys.exit("assets_extract.py: " + why)
        want = open(os.path.join(game.ROOT, "baserom/game.sha1")).read().split()[0]
        print("%s  made from build/assets/files: %s" % (hashlib.sha1(rom).hexdigest(), "the ROM's SHA-1" if hashlib.sha1(rom).hexdigest() == want else "NOT the ROM's SHA-1"))
        sys.exit(hashlib.sha1(rom).hexdigest() != want)
    out = make()
    write(out)
    report(out)


if __name__ == "__main__":
    main()
