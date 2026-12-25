#!/usr/bin/env python3
"""The account of the cartridge's 4 MiB, written into cfg/assets.d/. Run by tools/assets_map.py (without a word) and checked by tools/assets_check.py map.

A byte belongs to the first of these that has it:
  1. code: an instruction of build/disasm.json, seen running or only inferred; the tables of routines the disassembler follows
  2. the cartridge's header and vectors
  3. a stretch that a reader of tools/assets.py follows from the game's own tables (kind and loader from there)
  4. a stretch that a watched play read (build/assets/romwatch.npz): the kind from who read it and where a DMA sent it, the loader is the routine of the
     instruction that read it and that routine's area (the ranges of docs/PORT.md, "Parts")
  5. not read: a few bytes between read ones; zeros; $FF; everything else is `open`
The files hold addresses, sizes, kinds and names of routines: no byte of the ROM."""
import bisect, glob, os, re, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game, assets, assets_map

SIZE = 0x400000
CFG = os.path.join(game.ROOT, "cfg/assets.d")
HOLE = 16                # unread bytes between read ones of one kind that stay with them (counted apart)
FILL = 16                # so many zeros or $FF in a row that nobody read are named so
CODE, CODE_INFERRED, CODE_TABLE, HEADER = "code", "code, never seen running", "table of routines", "cartridge header and vectors"
INSIDE, ZEROS, FILLED, OPEN = "not read: between bytes that are read", "not read: zeros", "not read: filled with $FF", "open"
FILLED_OTHER = "not read: filled with one other value"
LEFT_SAME = "not read: the same bytes as DKC2's ROM has at the same place"
LEFT_MOVED = "not read: bytes that DKC2's ROM has at another place"
UNUSED = (ZEROS, FILLED, FILLED_OTHER, LEFT_SAME, LEFT_MOVED)       # unused space, as far as that can be told: nobody read it and it is filler or another game's
UNKNOWN = (INSIDE, OPEN)
LABELS = (OPEN, ZEROS, FILLED, FILLED_OTHER, LEFT_SAME, LEFT_MOVED)
SISTER = os.path.join(game.ROOT, "../dkc2/baserom/game.sfc")       # the user's ROM of the sister project; unused space here still holds parts of it (docs/TRAPS.md)
SAME, CHUNK = 32, 24     # so many bytes in a row as in DKC2 at the same place; the size of the pieces looked for at other places


def runs_of(mask, least):
    """-> a mask of the bytes in runs of at least `least`"""
    out = np.zeros(len(mask), bool)
    edge = np.flatnonzero(np.diff(np.concatenate(([0], mask.view(np.int8), [0]))))
    for s, e in zip(edge[::2], edge[1::2]):
        if e - s >= least: out[s:e] = True
    return out


def unread_labels(rom, free):
    """for the bytes that nobody read and no table names: an index into LABELS"""
    label = np.zeros(SIZE, np.uint8)
    raw = rom.tobytes()
    if os.path.exists(SISTER):
        other = open(SISTER, "rb").read()
        if len(other) == SIZE:
            label[runs_of((rom == np.frombuffer(other, np.uint8)) & free, SAME)] = 4
            for x, y in stretches(free & (label == 0)):                   # pieces of the rest, looked for anywhere in the other ROM
                for at in range(x, y - CHUNK + 1, CHUNK):
                    piece = raw[at:at + CHUNK]
                    if len(set(piece)) >= 6 and other.find(piece) >= 0: label[at:at + CHUNK] = 5
    change = np.flatnonzero(np.diff(rom.astype(np.int16)) != 0) + 1          # runs of one value
    starts, ends = np.concatenate(([0], change)), np.concatenate((change, [SIZE]))
    for s, e in zip(starts[ends - starts >= FILL], ends[ends - starts >= FILL]):
        label[s:e] = 1 if rom[s] == 0 else 2 if rom[s] == 0xFF else 3
    return label

# What a routine reads, where the documents of its area say so. Only routines whose reads are one thing; the address is the routine's first instruction.
# Everything a play read that is not in here is "data read by the code", with the routine beside it.
KIND_BY_ROUTINE = {
    0xBBA3D6: "things of the levels",           # docs/world.md, "Things": lists in bank $FE, 8 bytes a thing
    0xBBA85F: "things of the levels", 0xBBA7E7: "things of the levels",
    0xB9A11A: "animation scripts",              # docs/objects.md: bank $F9, table $F90100
    0xB9A221: "animation scripts", 0xB9A1B7: "animation scripts", 0xB9A15A: "animation scripts", 0xB9A0BA: "animation scripts",
    0xBB9005: "spawn scripts",                  # docs/objects.md: bank $FF, tables $FF0040 and $FF218C
    0xBB8FF9: "spawn scripts", 0xBB8F61: "spawn scripts",
    0xB7E4B7: "bananas",                        # docs/world.md: bank $EC, table $ECD002
    0xB7D4B1: "camera zones",                   # docs/world.md: bank $FD, by way of $FDC259
    0xB28485: "sound: what an upload reads behind its block",
    0xBCE535: "hit boxes",                      # docs/objects.md
    0xBB9148: "colours of objects", 0xBB9644: "colours of objects",
    0xBBB884: "types of objects",               # docs/objects.md: table $BB8084
}


def stretches(mask):
    e = np.flatnonzero(np.diff(np.concatenate(([0], mask.astype(np.int8), [0]))))
    return list(zip(e[::2].tolist(), e[1::2].tolist()))


class Routines:
    """the routine an instruction belongs to (the last label before it that is no branch target) and the area that owns it"""
    def __init__(self):
        labels = assets.disasm()["labels"]
        named = sorted((int(o), n) for o, n in labels.items() if not n.startswith(("loc_", "tbl_")))
        self.at, self.names = [o for o, _ in named], [n for _, n in named]
        self.areas = []
        text = open(os.path.join(game.ROOT, "docs/PORT.md")).read()
        part = text[text.index("## Parts"):]
        part = part[:part.index("\n## ", 5)]
        for line in part.splitlines():
            f = [x.strip() for x in line.split("|")]
            if len(f) < 5 or not f[1] or f[1] in ("area", "---"): continue
            for lo, hi in re.findall(r"\$([0-9A-F]{6})-\$([0-9A-F]{6})", f[3]): self.areas.append((int(lo, 16), int(hi, 16), f[1].split()[0]))

    def of(self, pc):
        """-> (name of the routine, its address, area)"""
        o = pc & 0x3FFFFF
        k = bisect.bisect_right(self.at, o) - 1
        start, name = (self.at[k], self.names[k]) if k >= 0 and self.at[k] >> 16 == o >> 16 else (o, "")
        a = 0x800000 | start if start & 0x8000 else 0xC00000 | start
        area = next((n for lo, hi, n in self.areas if lo <= (pc | 0x800000) <= hi), "?")
        return name or "$%06X" % a, a, area


def account(told=None):
    """-> entries [(offset, bytes, kind, name, loader)] that cover the ROM once, in order; notes {name: number}"""
    dis = assets.disasm()
    who, reader, sent, runs = assets_map.load_watch()
    rom = np.frombuffer(assets.ROM, np.uint8)
    owner = np.full(SIZE, -1, np.int32)
    entries, notes = [], {"plays": len(runs)}

    def put(at, n, kind, name, loader):
        """the bytes that are still free go to a new entry -> how many were taken already"""
        taken = 0
        for x, y in stretches(owner[at:at + n] == -1):
            owner[at + x:at + y] = len(entries)
            entries.append((at + x, y - x, kind, name, loader))
            taken -= y - x
        return taken + n

    code = np.zeros(SIZE, np.uint8)
    for at, size, _, _, inferred in dis["insns"]: code[at:at + size] = 2 if inferred else 1
    for flag, kind in ((1, CODE), (2, CODE_INFERRED)):
        for x, y in stretches(code == flag):
            for bank in range(x >> 16, ((y - 1) >> 16) + 1):
                lo, hi = max(x, bank << 16), min(y, (bank + 1) << 16)
                put(lo, hi - lo, kind, "code/bank_%02X" % (0x80 | bank), "build/disasm.json")
    notes["code read as data"] = int(((code > 0) & (who > 0)).sum())
    for at, (_, targets) in sorted((int(k), v) for k, v in dis["tables"].items()): put(at, 2 * len(targets), CODE_TABLE, "code/tables", "build/disasm.json")
    put(0x00FFB0, 0x50, HEADER, "cartridge/header", "the console's fixed format (docs/ROM.md)")

    c = assets.claims()
    overlap = 0
    for o, n, kind, name, loader in c.list: overlap += put(o, n, kind, name, loader)
    notes["bytes two readers claim"] = overlap
    for o, n, kind, name, loader in sorted(c.loose):     # they end where something else begins
        nxt = np.flatnonzero(owner[o:o + n] != -1)
        put(o, int(nxt[0]) if len(nxt) else n, kind, name, loader)
    notes["known by a reader, never read in a play"] = int(((owner >= len([e for e in entries if e[4] == "build/disasm.json"])) & (who == 0)).sum())

    # what plays read, by the routine that read it
    routines = Routines()
    free = owner == -1
    read = free & (who > 0)
    cache = {}
    for x, y in stretches(read):
        at = x
        while at < y:                                    # cut where the reader's routine or the way of reading changes
            w0, r0, s0 = int(who[at]), int(reader[at]), int(sent[at])
            if r0 not in cache: cache[r0] = routines.of(r0)
            name, start, area = cache[r0]
            end = at + 1
            while end < y and who[end] == w0 and sent[end] == s0:
                r1 = int(reader[end])
                if r1 not in cache: cache[r1] = routines.of(r1)
                if cache[r1][1] != start: break
                end += 1
            if w0 & assets_map.HDMA: kind = "HDMA table"
            elif w0 & assets_map.DMA:
                kind = {0x18: "sent to VRAM as it is: tiles or tile map", 0x19: "sent to VRAM as it is: tiles or tile map", 0x22: "colours", 0x04: "sprite table",
                        0x80: "copied to work memory by DMA"}.get(s0, "sent to register $21%02X" % s0)
            else: kind = KIND_BY_ROUTINE.get(start, "data read by the code")
            put(at, end - at, kind, "read/%s" % area, "%s $%06X (%s)" % (name, start, area) if name[0] != "$" else "$%06X (%s)" % (start, area))
            at = end

    # what nobody read
    known = len(entries)
    label = unread_labels(rom, owner == -1)
    for x, y in stretches(owner == -1):
        left, right = owner[x - 1] if x else -1, owner[y] if y < SIZE else -1
        if y - x <= HOLE and left >= 0 and right >= 0 and entries[left][2] == entries[right][2] and entries[left][2] not in (CODE, CODE_INFERRED):
            put(x, y - x, INSIDE, entries[left][3], entries[left][2]); continue
        at = x
        while at < y:                                    # pieces of one label
            end = at
            while end < y and label[end] == label[at]: end += 1
            put(at, end - at, LABELS[label[at]], "unknown/bank_%02X" % (0xC0 | at >> 16), "")
            at = end
    entries.sort()
    # neighbours of one kind, name and loader are one line
    out = []
    for e in entries:
        if out and out[-1][2:] == e[2:] and out[-1][0] + out[-1][1] == e[0] and out[-1][0] >> 16 == e[0] >> 16: out[-1] = (out[-1][0], out[-1][1] + e[1]) + e[2:]
        else: out.append(e)
    return out, notes, c


def address(o):
    """as the game names it: $80-$BF for the upper half of a bank with code, $C0-$FF otherwise"""
    return (0x800000 if o & 0x8000 and (o >> 16) in assets.CODE_BANKS else 0xC00000) | o


def texts(entries, notes, c):
    """-> {file name: text} for cfg/assets.d, and the summary"""
    files = {}
    head = ("# What lies in bank $%02X of the ROM. Written by tools/assets_map.py: addresses, sizes, kinds and the routines that read them; no contents.\n"
            "# address, bytes (decimal), kind ; name ; who loads it (routine, area) or how it is known. docs/assets.md\n")
    for o, n, kind, name, loader in entries:
        bank = 0xC0 | o >> 16
        files.setdefault("bank_%02X.txt" % bank, [head % bank]).append("%06X %7d  %s ; %s ; %s\n" % (address(o), n, kind, name, loader))
    files = {k: "".join(v) for k, v in files.items()}
    lines = ["# The packed blocks that the game's tables and code name. Written by tools/assets_map.py; no contents.\n# address, form (docs/compression.md), packed bytes, unpacked bytes, kind ; name ; who loads it\n"]
    for a, p in sorted(c.packed.items()):
        if p[4] is None: lines.append("%06X %-8s does not unpack: %s ; %s\n" % (a, p[0], p[5], ", ".join(p[3])))
        else: lines.append("%06X %-8s %6d %6d  %s ; %s ; %s\n" % (a, p[0], p[1], len(p[4]), p[2], p[5], "; ".join(p[3])))
    files["packed.txt"] = "".join(lines)
    by = {}
    for o, n, kind, name, loader in entries: by[kind] = by.get(kind, 0) + n
    code = sum(n for k, n in by.items() if k in (CODE, CODE_INFERRED, CODE_TABLE))
    unknown = sum(n for k, n in by.items() if k in UNKNOWN)
    data = SIZE - code
    s = ["# The whole ROM by kind. Written by tools/assets_map.py from %d watched plays.\n" % notes["plays"]]
    s.append("%-52s %8d  %6.2f %%\n" % ("code and its tables", code, 100 * code / SIZE))
    for k in (CODE, CODE_INFERRED, CODE_TABLE): s.append("    %-48s %8d\n" % (k, by.get(k, 0)))
    unused = sum(n for k, n in by.items() if k in UNUSED)
    known = data - unknown - unused
    s.append("%-52s %8d  %6.2f %%\n" % ("data that is accounted for", known, 100 * known / SIZE))
    for k, n in sorted(by.items(), key=lambda x: -x[1]):
        if k not in UNKNOWN and k not in UNUSED and k not in (CODE, CODE_INFERRED, CODE_TABLE): s.append("    %-48s %8d\n" % (k, n))
    s.append("%-52s %8d  %6.2f %%\n" % ("unused space, as far as can be told", unused, 100 * unused / SIZE))
    for k in UNUSED: s.append("    %-60s %8d\n" % (k, by.get(k, 0)))
    s.append("%-52s %8d  %6.2f %%\n" % ("not identified", unknown, 100 * unknown / SIZE))
    for k in UNKNOWN: s.append("    %-48s %8d\n" % (k, by.get(k, 0)))
    s.append("%-52s %8d\n" % ("all", sum(by.values())))
    s.append("of the %d bytes that are not code, %d are accounted for as data: %.2f %%; %d are unused space: %.2f %%; %d are not identified: %.2f %%\n"
             % (data, known, 100 * known / data, unused, 100 * unused / data, unknown, 100 * unknown / data))
    for k, v in sorted(notes.items()):
        if k != "plays": s.append("# %s: %d\n" % (k, v))
    files["summary.txt"] = "".join(s)
    return files


def main(a):
    entries, notes, c = account()
    files = texts(entries, notes, c)
    os.makedirs(CFG, exist_ok=True)
    for old in glob.glob(os.path.join(CFG, "*.txt")):
        if os.path.basename(old) not in files: os.remove(old)
    for name, text in files.items():
        path = os.path.join(CFG, name)
        if not os.path.exists(path) or open(path).read() != text: open(path, "w").write(text)
    print("cfg/assets.d: %d files, %d entries, %d packed blocks" % (len(files), len(entries), len(c.packed)))
    print(files["summary.txt"], end="")
    if a.holes:
        print("not identified, %d bytes and more:" % a.holes)
        for o, n, kind, name, loader in entries:
            if kind in (OPEN, INSIDE) and n >= a.holes: print("  %06X %7d  %s" % (address(o), n, kind))


def check():
    """cfg/assets.d is what a new run writes; the entries cover the ROM once and in order. -> number of faults"""
    entries, notes, c = account()
    files, bad = texts(entries, notes, c), 0
    for name, text in sorted(files.items()):
        path = os.path.join(CFG, name)
        if not os.path.exists(path) or open(path).read() != text: bad += 1; print("  cfg/assets.d/%s is not what tools/assets_map.py writes now" % name)
    at = 0
    for bank in range(64):
        path = os.path.join(CFG, "bank_%02X.txt" % (0xC0 | bank))
        for line in open(path) if os.path.exists(path) else []:
            if line.startswith("#"): continue
            o, n = int(line[:6], 16) & 0x3FFFFF, int(line[6:14])
            if o != at: bad += 1; print("  %s: $%06X follows on $%06X" % (os.path.basename(path), o, at)); at = o
            at += n
    if at != SIZE: bad += 1; print("  the entries end at $%06X, not at the ROM's end" % at)
    # awake? an entry made one byte longer must be noticed
    lines = files["bank_C1.txt"].splitlines(True)
    k = next(i for i, l in enumerate(lines) if not l.startswith("#"))
    spoiled = lines[k][:6] + "%8d" % (int(lines[k][6:14]) + 1) + lines[k][14:]
    o, n = int(spoiled[:6], 16) & 0x3FFFFF, int(spoiled[6:14])
    nxt = int(lines[k + 1][:6], 16) & 0x3FFFFF
    print("map: %d entries cover $000000-$%06X once; %d files as a new run writes them; planted (an entry one byte longer): %s"
          % (len(entries), at, len(files), "found" if o + n != nxt else "NOT found"))
    return bad + (o + n == nxt)
