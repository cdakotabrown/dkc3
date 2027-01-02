#!/usr/bin/env python3
"""The program's list of its asset files: pc/src/assets_table.h, written from the plan of tools/assets_extract.py (docs/assets.md, "The first start").

  tools/asset_files.py            writes the table and prints what is in it
  tools/asset_files.py --check    says FAIL if the table in the tree is not the one this run would write, or if it holds anything but places

With the table the program writes the same files from the player's ROM that tools/assets_extract.py writes here (pc/src/assets_write.c), so the
knowledge of the watched plays (which block is tiles, of how many bits, which colours a tile was seen with) reaches the player without any byte of the
game: the table has names, forms, places in the ROM (offset, bytes) and, for the colours of a PNG, the place in the ROM where those colours lie.
No contents, and no checksum of any file (the sum of a file of a few bytes gives it away to whoever tries all values; the board, 2026-12-25 23:02)."""
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game

TABLE = os.path.join(game.ROOT, "pc/src/assets_table.h")
FORMS = ["plain", "hex", "words", "tiles", "tiles2", "colours", "sample", "text", "packed", "pictures"]
PACKS = ["", "blocks", "tilemap"]


def runs_of(lines):
    """[line of each tile] -> [(line, how many)]"""
    out = []
    for v in lines:
        if out and out[-1][0] == v and out[-1][1] < 0xFFFFFF: out[-1][1] += 1
        else: out.append([v, 1])
    return out


def table():
    import assets_extract as X
    out = X.make()
    col = X.recipes[None]
    places, colours, runs, entries = [], [], [], []
    for name, form, where, extra, made in out:
        if not re.fullmatch(r"[A-Za-z0-9_./-]+", name) or ".." in name or name.startswith("/") or len(name) > 90: sys.exit("asset_files.py: the name %r" % name)
        r = X.recipes.get(name, {})
        sets, lines = r.get("sets", []), r.get("lines", [])
        if any(not 0 <= v <= len(sets) for v in lines): sys.exit("asset_files.py: %s names a line of colours it does not have" % name)
        rr = runs_of(lines)
        entries.append((name, FORMS.index(form), PACKS.index(r.get("packed", "")), FORMS.index(r.get("inner", "plain")), len(places), len(where), len(colours), len(sets), len(runs), len(rr),
                        int(extra) if extra else 0))
        places += where
        colours += [col.where[c] for c in sets]
        runs += rr
    text = ["/* Written by tools/asset_files.py: do not edit. The files the program makes of the player's ROM at the first start (assets_write.c): name, form, and the places",
            " * in the ROM (offset, bytes) that each is made of; for the PNG files which line of colours each tile or picture is shown in (line << 24 | how many in a row;",
            " * line 0 is grey: no play showed it) and the place in the ROM where the colours of each line lie. Places only: no contents, and no checksum of any file. docs/assets.md */",
            "static const AssetPlace asset_places[%d] = {" % len(places)]
    row = lambda items, per: ["    " + " ".join(items[i:i + per]) for i in range(0, len(items), per)]
    text += row(["{0x%X,0x%X}," % p for p in places], 12)
    text += ["};", "static const uint32_t asset_colours[%d] = {" % max(1, len(colours))] + row(["0x%X," % v for v in colours] or ["0"], 20)
    text += ["};", "static const uint32_t asset_runs[%d] = {" % max(1, len(runs))] + row(["0x%X," % (l << 24 | n) for l, n in runs] or ["0"], 20)
    text += ["};", "/* name, form, packed as, the data's form, places: first and how many, colours: first and how many, runs: first and how many, language */",
             "static const AssetEntry asset_entries[%d] = {" % len(entries)]
    text += ['    {"%s",%d,%d,%d, %d,%d, %d,%d, %d,%d, %d},' % e for e in entries]
    text += ["};", ""]
    return "\n".join(text), out, (len(entries), len(places), len(colours), len(runs))


def only_places(text):
    """the look at the file itself: outside the comments and the names there may be nothing but numbers and the words of the declarations"""
    body = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    body = re.sub(r'"[A-Za-z0-9_./-]*"', "", body)
    left = re.sub(r"static const (AssetPlace|uint32_t|AssetEntry) asset_(places|colours|runs|entries)\[\d+\] = \{|0x[0-9A-F]+|\d+|[{},;\s]", "", body)
    return left == ""


def main():
    text, out, (entries, places, colours, runs) = table()
    files = sum(len(made) for *_, made in out) + 1
    line = "%d entries (%d files with contents.txt), %d places, %d lines of colours, %d runs of tiles, %d bytes of table" % (entries, files, places, colours, runs, len(text))
    if not only_places(text): sys.exit("asset_files.py: FAIL: the table would hold something that is neither a name nor a number")
    if sys.argv[1:] == ["--check"]:
        have = open(TABLE).read() if os.path.exists(TABLE) else ""
        ok = have == text and only_places(have)
        print("asset_files --check: %s: %s" % ("OK" if ok else "FAIL: pc/src/assets_table.h is not what this run writes", line))
        sys.exit(not ok)
    open(TABLE, "w").write(text)
    print("asset_files: " + line)


if __name__ == "__main__":
    main()
