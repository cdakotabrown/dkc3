#!/usr/bin/env python3
"""The forms of the asset files (docs/assets.md): for each form a way from the ROM's bytes to a file that ordinary programs read, and the way back.
Nothing in here opens the ROM: build() makes the 4 MiB from the files of a folder alone, so the round trip proves that the files hold everything.

A form is known by the word in contents.txt:
  plain    the bytes as they are (.bin)
  hex      the same as text, 16 bytes a line (.txt): tables and lists
  words    16-bit words as text, 16 a line (.txt): unpacked maps
  tiles    a sheet of 8 x 8 tiles, 16 in a row, 4 bits a dot, indexed PNG (.png): a dot is 16 * line of colours + value; line 0 is grey (colours not known)
  tiles2   the same with 2 bits a dot: a dot is 4 * line + value
  colours  a field of 8 x 8 dots for each colour, 16 in a row (.png)
  sample   WAV, 16 bits, 32000 a second, with the ROM's own bytes in a chunk `brr ` (.wav)
  text     the characters of the packed texts, a line of the file for each line of the game (.txt)
  packed   a packed block: its data in one of the forms above, and beside it <name>.json with the commands of the ROM's packer (tools/pack.py)
  pictures the objects' pictures: a sheet of their tiles (.png) and their heads and places (.json)"""
import json, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pack, unpack

SIZE = 0x400000


class Bad(ValueError): pass


# ---- PNG, indexed, 8 bits a dot ------------------------------------------------------------------------------------------------
GREYS = [(17 * i, 17 * i, 17 * i) for i in range(16)]


def png_write(width, height, dots, colours):
    """dots: bytes, row by row, each an index into colours [(r, g, b)]"""
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    raw = b"".join(b"\0" + bytes(dots[y * width:(y + 1) * width]) for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 3, 0, 0, 0)) + chunk(b"PLTE", b"".join(bytes(c) for c in colours))
            + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def png_read(data):
    """-> (width, height, dots, colours). Indexed PNGs of 8 bits without interlace, as png_write and ordinary editors make them."""
    if data[:8] != b"\x89PNG\r\n\x1a\n": raise Bad("not a PNG")
    at, idat, colours, head = 8, b"", [], None
    while at + 8 <= len(data):
        n, t = struct.unpack(">I", data[at:at + 4])[0], data[at + 4:at + 8]
        body = data[at + 8:at + 8 + n]
        if zlib.crc32(t + body) != struct.unpack(">I", data[at + 8 + n:at + 12 + n])[0]: raise Bad("a damaged PNG")
        if t == b"IHDR": head = struct.unpack(">IIBBBBB", body)
        elif t == b"PLTE": colours = [tuple(body[i:i + 3]) for i in range(0, len(body), 3)]
        elif t == b"IDAT": idat += body
        at += 12 + n
    if not head or head[2:] != (8, 3, 0, 0, 0): raise Bad("the PNG is not indexed with 8 bits a dot")
    width, height = head[:2]
    raw = zlib.decompress(idat)
    if len(raw) != height * (width + 1): raise Bad("a damaged PNG")
    dots, prev = bytearray(), bytes(width)
    for y in range(height):
        f, row = raw[y * (width + 1)], bytearray(raw[y * (width + 1) + 1:(y + 1) * (width + 1)])
        for x in range(width):
            a, b, c = row[x - 1] if x else 0, prev[x], prev[x - 1] if x else 0
            if f == 1: row[x] = (row[x] + a) & 255
            elif f == 2: row[x] = (row[x] + b) & 255
            elif f == 3: row[x] = (row[x] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                row[x] = (row[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
            elif f: raise Bad("a damaged PNG")
        dots += row; prev = bytes(row)
    return width, height, bytes(dots), colours


# ---- tiles ---------------------------------------------------------------------------------------------------------------------

def tiles_to_dots(data, per_row=16, lines=None, bits=4):
    """tiles as the picture chip keeps them (32 bytes with 4 bits a dot, 16 bytes with 2) -> (width, height, dots). lines: for each tile the line of colours its dots get"""
    size = 8 * bits
    n = len(data) // size
    rows = max(1, (n + per_row - 1) // per_row)
    width, dots = 8 * per_row, bytearray(8 * per_row * 8 * rows)
    for t in range(n):
        base, x0, y0 = size * t, 8 * (t % per_row), 8 * (t // per_row)
        add = (lines[t] if lines else 0) << bits
        for y in range(8):
            p0, p1 = data[base + 2 * y], data[base + 2 * y + 1]
            p2, p3 = (data[base + 16 + 2 * y], data[base + 17 + 2 * y]) if bits == 4 else (0, 0)
            for x in range(8):
                s = 7 - x
                dots[(y0 + y) * width + x0 + x] = add | (p0 >> s & 1) | (p1 >> s & 1) << 1 | (p2 >> s & 1) << 2 | (p3 >> s & 1) << 3
    return width, 8 * rows, bytes(dots)


def dots_to_tiles(width, height, dots, n, per_row=16, bits=4):
    """the way back. Of a dot only the lowest `bits` bits count: the others say which line of colours the PNG shows it in"""
    if width != 8 * per_row or height < 8 * ((n + per_row - 1) // per_row): raise Bad("the sheet is %d x %d, too small for %d tiles" % (width, height, n))
    size, mask = 8 * bits, (1 << bits) - 1
    out = bytearray(size * n)
    for t in range(n):
        base, x0, y0 = size * t, 8 * (t % per_row), 8 * (t // per_row)
        for y in range(8):
            for x in range(8):
                v = dots[(y0 + y) * width + x0 + x] & mask
                s = 7 - x
                out[base + 2 * y] |= (v & 1) << s; out[base + 2 * y + 1] |= (v >> 1 & 1) << s
                if bits == 4: out[base + 16 + 2 * y] |= (v >> 2 & 1) << s; out[base + 17 + 2 * y] |= (v >> 3 & 1) << s
    for t in range(n, (height // 8) * per_row):          # what lies behind the last tile is nothing
        x0, y0 = 8 * (t % per_row), 8 * (t // per_row)
        if any(dots[(y0 + y) * width + x0 + x] for y in range(8) for x in range(8)): raise Bad("dots behind the last tile")
    return bytes(out)


def tiles_write(data, paint=None, bits=4):
    """paint: (the line of each tile, the PNG's colours) from tools/assets_colours.py; without it all is grey"""
    if len(data) % (8 * bits) or not data: raise Bad("tiles are %d bytes each" % (8 * bits))
    lines, colours = paint if paint else (None, GREYS if bits == 4 else [(85 * i, 85 * i, 85 * i) for i in range(4)])
    return png_write(*tiles_to_dots(data, lines=lines, bits=bits), colours)


def tiles_read(text, n, bits=4):
    width, height, dots, _ = png_read(text)
    if height != 8 * max(1, (n // (8 * bits) + 15) // 16): raise Bad("the sheet is %d dots high, %d tiles need %d" % (height, n // (8 * bits), 8 * max(1, (n // (8 * bits) + 15) // 16)))
    return dots_to_tiles(width, height, dots, n // (8 * bits), bits=bits)


def tiles2_write(data, paint=None): return tiles_write(data, paint, 2)


def tiles2_read(text, n): return tiles_read(text, n, 2)


# ---- colours -------------------------------------------------------------------------------------------------------------------

def colours_write(data):
    if len(data) % 2 or not data or len(data) > 512: raise Bad("colours are words, at most 256")
    words = [data[i] | data[i + 1] << 8 for i in range(0, len(data), 2)]
    if any(v & 0x8000 for v in words): raise Bad("a colour with bit 15")
    eight = lambda v: v << 3 | v >> 2
    rows = (len(words) + 15) // 16
    dots = bytearray(128 * 8 * rows)
    for i in range(len(words)):
        for y in range(8):
            for x in range(8): dots[(8 * (i // 16) + y) * 128 + 8 * (i % 16) + x] = i
    return png_write(128, 8 * rows, bytes(dots), [(eight(v & 31), eight(v >> 5 & 31), eight(v >> 10 & 31)) for v in words])


def colours_read(text, n):
    width, height, dots, colours = png_read(text)
    if len(colours) != n // 2: raise Bad("%d colours, expected %d" % (len(colours), n // 2))
    out = bytearray()
    for r, g, b in colours:
        v = r >> 3 | (g >> 3) << 5 | (b >> 3) << 10
        out += bytes((v & 0xFF, v >> 8))
    return bytes(out)


# ---- text forms ----------------------------------------------------------------------------------------------------------------

def hex_write(data): return "".join(" ".join("%02X" % v for v in data[i:i + 16]) + "\n" for i in range(0, len(data), 16)).encode()


def hex_read(text, n):
    try: out = bytes(int(x, 16) for line in text.decode().splitlines() for x in line.split("#")[0].split())
    except ValueError as e: raise Bad(str(e))
    return out


def words_write(data):
    if len(data) % 2: raise Bad("words are two bytes each")
    w = [data[i] | data[i + 1] << 8 for i in range(0, len(data), 2)]
    return "".join(" ".join("%04X" % v for v in w[i:i + 16]) + "\n" for i in range(0, len(w), 16)).encode()


def words_read(text, n):
    out = bytearray()
    try:
        for line in text.decode().splitlines():
            for x in line.split("#")[0].split():
                v = int(x, 16)
                if not 0 <= v <= 0xFFFF or len(x) != 4: raise Bad("%r is no word" % x)
                out += bytes((v & 0xFF, v >> 8))
    except ValueError as e: raise Bad(str(e))
    return bytes(out)


# ---- samples -------------------------------------------------------------------------------------------------------------------

def brr_decode(brr):
    """the sound chip's packed form (9 bytes for 16 samples) -> 16-bit samples. The filters are those of the chip's documentation."""
    out, p1, p2 = [], 0, 0
    for at in range(0, len(brr) - 8, 9):
        head = brr[at]
        shift, filt = head >> 4, head >> 2 & 3
        for k in range(16):
            nib = brr[at + 1 + k // 2] >> (0 if k & 1 else 4) & 15
            if nib >= 8: nib -= 16
            s = (nib << shift) >> 1 if shift <= 12 else (-2048 if nib < 0 else 0)
            if filt == 1: s += p1 + (-p1 >> 4)
            elif filt == 2: s += 2 * p1 + (-3 * p1 >> 5) - p2 + (p2 >> 4)
            elif filt == 3: s += 2 * p1 + (-13 * p1 >> 6) - p2 + (3 * p2 >> 4)
            s = max(-32768, min(32767, s))
            s = ((s << 1) & 0xFFFF)
            s = (s - 0x10000 if s & 0x8000 else s) >> 1  # the chip keeps 15 bits
            p2, p1 = p1, s
            out.append(max(-32768, min(32767, 2 * s)))
    return out


def sample_write(data):
    """data: loop point, size (words), then the chip's bytes: blocks of 9, and in some samples one byte more"""
    if len(data) < 13: raise Bad("a sample is 4 bytes and blocks of 9")
    pcm = struct.pack("<%dh" % (16 * ((len(data) - 4) // 9)), *brr_decode(data[4:]))
    chunk = lambda t, d: t + struct.pack("<I", len(d)) + d + (b"\0" if len(d) & 1 else b"")
    body = b"WAVE" + chunk(b"fmt ", struct.pack("<HHIIHH", 1, 1, 32000, 64000, 2, 16)) + chunk(b"data", pcm) + chunk(b"brr ", bytes(data))
    return b"RIFF" + struct.pack("<I", len(body)) + body


def sample_read(text, n):
    if text[:4] != b"RIFF" or text[8:12] != b"WAVE": raise Bad("not a WAV file")
    at, found = 12, {}
    while at + 8 <= len(text):
        t, size = text[at:at + 4], struct.unpack("<I", text[at + 4:at + 8])[0]
        found[t] = text[at + 8:at + 8 + size]
        at += 8 + size + (size & 1)
    if b"brr " not in found: raise Bad("the WAV file has no chunk `brr `: the sound alone does not give the chip's bytes back")
    if sample_write(found[b"brr "]) != text: raise Bad("the sound and the chunk `brr ` do not belong together")
    return found[b"brr "]


# ---- texts ---------------------------------------------------------------------------------------------------------------------

def text_write(groups):
    """groups: [(characters, bits behind the last one as a number, how many)] -> the file. A line of the game ends with a character 0: here with the end of the line.
    Letters stand for themselves; everything else, and the backslash, is \\XX. `=== n` begins group n; `\\-` at a line's end: no 0 follows."""
    out = ["# The texts of one language, group by group. Each line is a line of the game; \\XX is the character with that number.\n"]
    for k, (chars, tail, bits) in enumerate(groups):
        out.append("=== %d last bits %X/%d\n" % (k + 1, tail, bits))
        lines = bytes(chars).split(b"\0")
        for i, line in enumerate(lines):
            s = "".join(chr(v) if 32 <= v < 127 and v != 92 else "\\%02X" % v for v in line)
            if i == len(lines) - 1:
                if line: out.append(s + "\\-\n")
            else: out.append(s + "\n")
    return "".join(out).encode()


def text_read(text):
    """-> [(characters, tail, bits)]"""
    groups = []
    for line in text.decode().splitlines():
        if line.startswith("#") and not groups: continue
        if line.startswith("=== "):
            f = line.split()
            tail, bits = f[4].split("/")
            groups.append([bytearray(), int(tail, 16), int(bits)])
            continue
        if not groups: raise Bad("a line before the first group")
        end = True
        if line.endswith("\\-"): line, end = line[:-2], False
        at = 0
        while at < len(line):
            if line[at] == "\\":
                try: groups[-1][0].append(int(line[at + 1:at + 3], 16))
                except ValueError: raise Bad("after a backslash come two hexadecimal digits")
                at += 3
            else:
                if not 32 <= ord(line[at]) < 127: raise Bad("the character %r: write it as \\XX" % line[at])
                groups[-1][0].append(ord(line[at])); at += 1
        if end: groups[-1][0].append(0)
    return [(bytes(c), t, b) for c, t, b in groups]


# ---- pictures of the objects ---------------------------------------------------------------------------------------------------

def pictures_write(items, colours=None):
    """items: [(numbers, head bytes, places bytes, tiles bytes, line of colours)] -> (png, json). Each picture's tiles begin a new row of the sheet.
    colours: the PNG's colours, 16 for each line; line 0 is grey and says that no play showed the picture."""
    rows, sheet, listed = 0, [], []
    for numbers, head, places, tiles, line in items:
        n = len(tiles) // 32
        listed.append({"numbers": numbers, "head": list(head), "places": [[places[i], places[i + 1]] for i in range(0, len(places), 2)], "row": rows, "tiles": n,
                       "colours": "line %d" % line if line else "not known"})
        if n:
            w, h, dots = tiles_to_dots(tiles, lines=[line] * n)
            sheet.append(dots); rows += h // 8
    dots = b"".join(sheet) or bytes(128 * 8)
    return png_write(128, len(dots) // 128, dots, colours or GREYS), (json.dumps(listed, indent=None, separators=(",", ":")).replace("},{", "},\n{") + "\n").encode()


def pictures_read(png, text):
    """-> [bytes of each picture]"""
    width, height, dots, _ = png_read(png)
    out, listed = [], json.loads(text.decode())
    rows = sum((p["tiles"] + 15) // 16 for p in listed)
    if width != 128 or height != 8 * max(1, rows): raise Bad("the sheet is %d x %d, the pictures need 128 x %d" % (width, height, 8 * max(1, rows)))
    if not rows and any(dots): raise Bad("dots in a sheet whose pictures have no tiles")
    for p in listed:
        if any(not 0 <= v < 256 for v in p["head"]) or any(not 0 <= v < 256 for xy in p["places"] for v in xy): raise Bad("a number that is no byte")
        n, row = p["tiles"], p["row"]
        piece = dots[row * 8 * width:(row + (n + 15) // 16) * 8 * width]
        tiles = dots_to_tiles(width, len(piece) // width, piece, n) if n else b""
        out.append(bytes(p["head"]) + bytes(v for xy in p["places"] for v in xy) + tiles)
    return out


# ---- packed blocks -------------------------------------------------------------------------------------------------------------
INNER = {"tiles": (tiles_write, tiles_read, ".png"), "tiles2": (tiles2_write, tiles2_read, ".png"), "words": (words_write, words_read, ".txt"), "plain": (lambda d: bytes(d), lambda t, n: bytes(t), ".bin")}


def packed_write(rom, address, form, inner, paint=None):
    """-> (the data's file, the .json beside it). paint: a function from the data to (lines, colours) for tiles"""
    o = address & 0x3FFFFF
    record = []
    data, n = (unpack.blocks if form == "blocks" else unpack.tilemap)(rom, address, record=record)
    note = {"form": form, "data": inner, "bytes": len(data), "commands": record}
    if form == "blocks": note["head"], note["last"] = list(rom[o:o + unpack.HEAD]), rom[o + n - 1] & 15
    else: note["flags"], note["count"], note["last"] = rom[o], rom[o + 1] | rom[o + 2] << 8, rom[o + n - 1]
    body = INNER[inner][0](data, paint(data)) if paint and inner in ("tiles", "tiles2") else INNER[inner][0](data)
    return body, (json.dumps(note, separators=(",", ":")) + "\n").encode()


def packed_read(data_file, note_file):
    """-> the packed bytes. With the ROM's commands if they still give the data; if the data was changed, with our own packer."""
    note = json.loads(note_file.decode())
    data = INNER[note["data"]][1](data_file, note["bytes"])
    record = [tuple(x) for x in note["commands"]]
    try:
        if note["form"] == "blocks": return pack.blocks_from_record(data, bytes(note["head"]), record, note["last"])
        return pack.tilemap_from_record(data, note["flags"], note["count"], record, note["last"])
    except pack.Bad:
        return pack.blocks(data) if note["form"] == "blocks" else pack.tilemap(data)


# ---- from the files back to the ROM ------------------------------------------------------------------------------------------------

def contents(folder):
    """-> [(file, form, [(offset, bytes)], extra)]"""
    out = []
    lines = open(os.path.join(folder, "contents.txt")).read().splitlines()
    if not lines or lines[0] not in ("dkc3 assets 1", "dkc3 assets 2"): raise Bad("contents.txt: not a list of this program")
    for line in lines[1:]:
        if line.startswith(("#", "= ")): continue        # version 2, the program's own list (pc/src/assets.c): remarks, and what each file was when it was made
        f = line.split()
        if f[0] == "end":
            if int(f[1], 16) != zlib.crc32("\n".join(lines[:-1]).encode()): raise Bad("contents.txt is damaged")
            return out
        out.append((f[0], f[1], [tuple(int(x, 16) for x in p.split("+")) for p in f[2].split(",")], f[3] if len(f) > 3 else ""))
    raise Bad("contents.txt has no end")


def build(folder):
    """-> the 4 MiB that the files of the folder stand for. Raises Bad with the file's name if one cannot be read."""
    rom, have = bytearray(SIZE), bytearray(SIZE)
    read = lambda name: open(os.path.join(folder, name), "rb").read()

    def place(name, places, data):
        if len(data) != sum(n for _, n in places): raise Bad("%s gives %d bytes, its places hold %d" % (name, len(data), sum(n for _, n in places)))
        at = 0
        for o, n in places:
            if o + n > SIZE or any(have[o:o + n]): raise Bad("%s: a place outside the ROM or taken twice" % name)
            rom[o:o + n] = data[at:at + n]; have[o:o + n] = b"\1" * n; at += n

    listed, later = contents(folder), []
    for name, form, places, extra in listed:
        total = sum(n for _, n in places)
        try:
            if form == "text": later.append((name, places, extra)); continue
            if form == "plain": data = read(name)
            elif form == "hex": data = hex_read(read(name), total)
            elif form == "words": data = words_read(read(name), total)
            elif form == "tiles": data = tiles_read(read(name), total)
            elif form == "tiles2": data = tiles2_read(read(name), total)
            elif form == "colours": data = colours_read(read(name), total)
            elif form == "sample": data = sample_read(read(name), total)
            elif form == "packed":
                note = read(name)
                data = packed_read(read(name[:-5] + INNER[json.loads(note.decode())["data"]][2]), note)
                if len(data) > total: raise Bad("the block has %d bytes packed, its place holds %d" % (len(data), total))
                data += bytes(total - len(data))
            elif form == "pictures": data = b"".join(pictures_read(read(name[:-5] + ".png"), read(name)))
            else: raise Bad("the form %s is not known" % form)
        except (Bad, pack.Bad, unpack.Bad, OSError, KeyError, IndexError, ValueError, zlib.error, struct.error) as e:
            raise Bad("%s: %s" % (name, e))
        place(name, places, data)
    for name, places, extra in later:                    # texts are packed with the trees, which are among the files placed above
        try:
            groups = text_read(read(name))
            if len(groups) != len(places): raise Bad("%d groups, expected %d" % (len(groups), len(places)))
            data = b""
            for (chars, tail, bits), (o, n) in zip(groups, places):
                packed = pack.text(rom, int(extra), chars, tail)
                if len(packed) < n: raise Bad("group of %d characters packs to %d bytes, its place holds %d" % (len(chars), len(packed), n))
                data += packed[:n]                       # what is read behind the place belongs to the next group
        except (Bad, pack.Bad, OSError, ValueError, IndexError) as e: raise Bad("%s: %s" % (name, e))
        place(name, places, data)
    if not all(have): raise Bad("%d bytes of the ROM are in no file" % have.count(0))
    return bytes(rom)
