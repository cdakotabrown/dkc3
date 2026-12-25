#!/usr/bin/env python3
"""What the tools for the game's data share: the ROM, addresses, and the readers that follow the game's own tables to every stretch whose form is known.

A reader calls c.add(address, bytes, kind, name, loader) for each stretch, and c.pack(address, form, user) for each packed block. Nothing here is a
list typed in by hand: the addresses of the tables are those the code uses (docs/assets.md names the routine for each), everything else is read from
the ROM when the tool runs. tools/assets_map.py puts the claims together with what plays read; tools/assets_extract.py makes files of them."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game, unpack

SIZE = 0x400000
ROM = open(os.path.join(game.DIR, game.ROM), "rb").read()
OUT = os.path.join(game.ROOT, "build/assets")


def off(a): return a & 0x3FFFFF
def cpu(o): return (0x800000 if o & 0x8000 and (o >> 16) in CODE_BANKS else 0xC00000) | o
def b(a): return ROM[a & 0x3FFFFF]
def w(a): return ROM[a & 0x3FFFFF] | ROM[(a + 1) & 0x3FFFFF] << 8
def l(a): return w(a) | b(a + 2) << 16
def take(a, n): return ROM[a & 0x3FFFFF:(a & 0x3FFFFF) + n]


_dis = None
def disasm():
    global _dis
    if _dis is None: _dis = json.load(open(os.path.join(game.ROOT, "build/disasm.json")))
    return _dis


CODE_BANKS = set()                          # the banks (of 64 KiB) that hold instructions: their upper halves are named $80-$BF
for _o, *_ in disasm()["insns"]: CODE_BANKS.add(_o >> 16)


class Claims:
    def __init__(self): self.list, self.loose, self.packed, self.seen = [], [], {}, set()

    def add(self, address, n, kind, name, loader, loose=False):
        """loader: the routine that reads it, or the table that names it, in a few words.
        loose: the length is what the code sends or reads, which may be more than there is: such a stretch ends where something else begins"""
        item = (off(address), n, kind, name, loader)
        if n > 0 and item not in self.seen:
            self.seen.add(item)
            (self.loose if loose else self.list).append(item)

    def pack(self, address, form, user, kind="packed tiles", name=None):
        """a packed block: its length comes from unpacking it. form: blocks | tilemap. -> the unpacked data, or None if it does not unpack"""
        address |= 0xC00000
        if address in self.packed:
            if user not in self.packed[address][3]: self.packed[address][3].append(user)
            return self.packed[address][4]
        try: data, n = (unpack.blocks if form == "blocks" else unpack.tilemap)(ROM, address)
        except (unpack.Bad, IndexError) as e:
            self.packed[address] = (form, 0, kind, [user], None, str(e))
            return None
        self.packed[address] = (form, n, kind, [user], data, name or "packed/%06X" % address)
        self.add(address, n, kind, name or "packed/%06X" % address, user)
        return data


# ---- pictures of the objects (docs/world_pictures.md) ------------------------------------------------------------------------
PICTURES, PICTURES_END, FIRST_WITH_TILES, FIRST_PACKED_IN_ROWS, FIRST_IN_TWO_PARTS = 0xBC8000, 0x43F8 + 5, 0x0673, 0x0678, 0x0AB5
PICTURE_SETS, PICTURE_SET_BANK = 0xB9B775, 0xB90000


def picture_sets():
    """-> {set: [(first number, how many)]}: the pictures that load_picture_set ($BBBAAE) unpacks, and the bytes of each list"""
    out, n = {}, 1
    while w(PICTURE_SETS + 2 * n) >= 0x8000 and PICTURE_SET_BANK + w(PICTURE_SETS + 2 * n) < PICTURE_SETS + 0x1000 and n < 0x40:
        y, runs = PICTURE_SET_BANK | w(PICTURE_SETS + 2 * n), []
        start = y
        y += 7
        while True:
            c = b(y)
            if c == 0 or 0x80 <= c < 0xFE: break
            if c == 0xFE: y += 6
            elif c == 0xFF: y += 2
            else: runs.append((w(y + 1), c)); y += 3
        out[n] = (runs, start, y + 1 - start)
        n += 1
    return out


def packed_pictures():
    """-> {number: (address, how many pictures the block holds, two parts)} for the entries of the picture table that are packed blocks"""
    out = {}
    for s, (runs, _, _) in sorted(picture_sets().items()):
        for first, count in runs:
            if first < FIRST_PACKED_IN_ROWS:
                for k in range(count): out[first + 5 * k] = (l(PICTURES + first + 5 * k), 1, False)
            else: out[first] = (l(PICTURES + first), count, first >= FIRST_IN_TWO_PARTS)
    return out


def pictures():
    """-> {number: (address, bytes of head and places, tiles)} for the pictures that lie open in the ROM; several numbers may name one address"""
    packed, out = packed_pictures(), {}
    in_a_row = set()
    for first, (a, count, _) in packed.items():
        for k in range(count): in_a_row.add(first + 5 * k)
    for number in range(0, PICTURES_END, 5):
        a = l(PICTURES + number)
        if a < 0xC00000 or number in in_a_row: continue
        brings = number >= FIRST_WITH_TILES
        sprites = b(a) + b(a + 1) + b(a + 3)
        out[number] = (a, (8 if brings else 5) + 2 * sprites, b(a + 5) + (b(a + 7) & 15) if brings else 0)
    return out


def read_pictures(c):
    c.add(PICTURES, PICTURES_END, "table", "sprites/picture_list", "draw_object $B78857: 5 bytes a picture")
    there = set()
    for number, (a, head, tiles) in sorted(pictures().items()):
        if a in there: continue
        there.add(a)
        c.add(a, head, "picture: head and places", "sprites/pictures", "draw_object $B78857")
        c.add(a + head, 32 * tiles, "picture: tiles", "sprites/pictures", "send_uploads $B3D843 (DMA to VRAM)")
    c.add(PICTURE_SETS + 2, 2 * len(picture_sets()), "table", "sprites/picture_sets", "load_picture_set $BBBAAE")
    for s, (runs, start, n) in sorted(picture_sets().items()): c.add(start, n, "list", "sprites/picture_sets", "load_picture_set $BBBAAE")
    for number, (a, count, two) in sorted(packed_pictures().items()):
        c.pack(a, "blocks", "load_picture_set $BBBAAE, picture $%04X" % number, "packed pictures", "sprites/packed_%04X" % number)


# ---- sets of blocks for VRAM, values for registers (docs/world_pictures.md) -----------------------------------------------------
TILE_SETS, REGISTER_SETS = 0xFD1B03, 0xFD294E


def tile_sets():
    """-> [[(address, way, VRAM word | $8000 if packed, size)]] for the sets of load_tiles ($BB8CF6); the table of addresses ends where the first list begins"""
    n = min(w(TILE_SETS + 2 * i) for i in range(4)) // 2
    out = []
    for s in range(n):
        r, rows = TILE_SETS + w(TILE_SETS + 2 * s), []
        while b(r):
            rows.append(((b(r) | 0xC0) << 16 | w(r + 1), b(r) >> 6, w(r + 3), w(r + 5)))
            r += 7
        out.append((rows, TILE_SETS + w(TILE_SETS + 2 * s), r + 1))
    return out


def read_tile_sets(c):
    sets = tile_sets()
    c.add(TILE_SETS, 2 * len(sets), "table", "tiles/set_list", "load_tiles $BB8CF6")
    for s, (rows, start, end) in enumerate(sets):
        if start < TILE_SETS + 2 * len(sets): continue  # offset 0 (set 24): no set. Its "list" would be the table of offsets itself, read as a record
        c.add(start, end - start, "list", "tiles/set_list", "load_tiles $BB8CF6: 7 bytes a block")
        for k, (a, way, vram, size) in enumerate(rows):
            user = "load_tiles $BB8CF6, set %d" % s
            if not vram & 0x8000: c.add(a, size, "tiles or tile map, as it is", "tiles/set_%02d_%d" % (s, k), user, loose=True)
            elif way == 0: c.pack(a, "blocks", user, "packed tiles", "tiles/set_%02d_%d" % (s, k))
            elif way == 1: c.pack(a, "tilemap", user, "packed tile map", "tiles/set_%02d_%d" % (s, k))
            # ways 2 and 3 ($BB8DE4): nothing is unpacked, the DMA is started with A 16 bits wide; no set of the table has them (docs/compression.md)


def register_sets():
    """-> [(start, end)] of the lists of load_registers ($BB8CC4), and the number of sets: the table ends where the first list begins"""
    offsets, n = [], 0
    first = min(x for x in (w(REGISTER_SETS + 2 * i) for i in range(1, 8)) if x)
    for s in range(first // 2):
        if not w(REGISTER_SETS + 2 * s): continue
        r = REGISTER_SETS + w(REGISTER_SETS + 2 * s)
        start = r
        while w(r): r += 4 if w(r) & 0x8000 else 3
        offsets.append((start, r + 2))
    return offsets, first // 2


def read_register_sets(c):
    lists, n = register_sets()
    c.add(REGISTER_SETS, 2 * n, "table", "tables/registers", "load_registers $BB8CC4")
    for start, end in lists: c.add(start, end - start, "list", "tables/registers", "load_registers $BB8CC4")


# ---- layouts: map, blocks, what is solid (docs/world.md) ------------------------------------------------------------------------
LAYOUTS, LAYOUT_COUNT = 0xB7B01B, 21


def layouts():
    """-> [(record, map data, blocks, terrain, end of the terrain)] or None for a layout without a map"""
    out = []
    for y in range(LAYOUT_COUNT):
        record = 0xB70000 | w(LAYOUTS + 4 * y)
        at = l(record)
        if not at: out.append(None); continue
        at |= 0x800000                                  # the record names the lower mirror ($40-$7D show what $C0-$FD show)
        bank = at & 0xFF0000
        out.append((record, at, (b(at + 2) | 0x80) << 16 | w(at), (b(at + 5) | 0x80) << 16 | w(at + 3), (b(at + 8) | 0x80) << 16 | w(at + 6)))
    return out


def read_layouts(c):
    c.add(LAYOUTS, 4 * LAYOUT_COUNT, "table", "levels/layouts", "set_layout $B7F28D")
    there = set()
    for y, lay in enumerate(layouts()):
        if not lay or lay[1] in there: continue
        record, at, blocks, terrain, end = lay
        there.add(at)
        user = "set_layout $B7F28D, layout %d" % y
        c.add(at, 9, "list", "levels/layout_%02d_head" % y, user)
        c.pack(at + 9, "blocks", "set_up_scene $B3D87A, layout %d" % y, "packed map of blocks", "levels/layout_%02d_map" % y)
        if not blocks & 0x800000 or True:
            c.pack(blocks, "blocks", "place_blocks $B3DAD3, layout %d" % y, "packed blocks of tiles", "levels/layout_%02d_blocks" % y)
        c.add(terrain, end - terrain, "what is solid in the blocks", "levels/layout_%02d_terrain" % y, "ground_below $B7C766, layout %d" % y)


# ---- packed blocks that the code names itself: lda/ldx/ldy with numbers before the call ----------------------------------------
UNPACK_ENTRIES = {0xBB857C: "blocks", 0xBB85E5: "blocks", 0xBB8632: "blocks", 0xBB862F: "blocks", 0xBB861E: "blocks", 0xBB85DF: "tilemap", 0xBB8A6F: "tilemap"}


def named_in_code():
    """-> [(address of the block, form, address of the call)]"""
    import disasm as D
    ins, out = disasm()["insns"], []
    for k, (o, size, m8, x8, _) in enumerate(ins):
        i = D.decode(ROM, o, bool(m8), bool(x8))
        if i.name != "jsl" or D.branch_target(i) not in UNPACK_ENTRIES: continue
        form, reg = UNPACK_ENTRIES[D.branch_target(i)], {}
        for j in range(k - 1, max(0, k - 6), -1):
            p = D.decode(ROM, ins[j][0], bool(ins[j][2]), bool(ins[j][3]))
            if p.name in ("lda", "ldx", "ldy") and p.mode.startswith("imm"): reg.setdefault(p.name[2], p.operand)
            elif p.name in ("jsl", "jsr", "rts", "rtl", "jmp"): break
        source = reg.get("x" if form == "blocks" else "a")
        if source is not None and reg.get("y", 0) >= 0xC0: out.append((reg["y"] << 16 | source, form, D.cpu_addr(o)))
    return out


def read_named_in_code(c):
    for a, form, call in named_in_code():
        c.pack(a, form, "the call at $%06X" % call, "packed tiles" if form == "blocks" else "packed tile map")


# ---- texts (docs/world.md, docs/compression.md) ---------------------------------------------------------------------------------

def read_texts(c):
    user = "unpack_texts $B79D35"
    c.add(unpack.TEXT_TREES, unpack.TEXT_GROUPS - unpack.TEXT_TREES, "table", "texts/languages", user)
    c.add(unpack.TEXT_GROUPS, unpack.TEXT_NODES - unpack.TEXT_GROUPS, "table", "texts/groups", user)
    ends = []
    for language in range(unpack.LANGUAGES):
        tree, root = unpack.text_tree(ROM, language)
        ends.append((tree, tree + 1 + root + 5))        # the root is the last node of each tree
        for group in range(1, unpack.text_groups(ROM, language) + 1):
            at, count = unpack.text_place(ROM, language, group)
            c.add(at, unpack.text(ROM, language, group)[1], "packed text", "texts/language_%d" % language, user + ", language %d group %d" % (language, group))
    for tree, end in ends: c.add(tree, end - tree, "tree of characters", "texts/trees", user)


# ---- sound (docs/sound.md) --------------------------------------------------------------------------------------------------
SOUND_LOADER, SOUND_PROGRAM, SONGS, COMMON_SAMPLES, SAMPLES, COMMON_EFFECTS = 0xED0000, 0xED0088, 0xED0D86, 0xED0F36, 0xEE078A, 0xF1B663


def sound_block(a): return 4 + 2 * w(a + 2)             # target, words, data


def sample_list(a):
    n = 0
    while w(a + n) != 0xFFFF: n += 2
    return n + 2


def song_count(): return (COMMON_SAMPLES - SONGS) // 9  # the table ends where the list of the common samples begins


def sample_count():
    """the pointers go on as long as each sample begins behind the one before; behind them lies something else"""
    n, end = 0, 0
    while l(SAMPLES + 3 * n) >= max(end, 0xC00000) and SAMPLES + 3 * n < l(SAMPLES):
        end = l(SAMPLES + 3 * n) + 4 + w(l(SAMPLES + 3 * n) + 2)
        n += 1
    return n


def read_sound(c):
    c.add(SOUND_LOADER, SOUND_PROGRAM - SOUND_LOADER, "sound: loader", "sound/loader", "init_sound $B28000")
    c.add(SOUND_PROGRAM, SONGS - SOUND_PROGRAM, "sound: program", "sound/program", "init_sound $B28000")
    c.add(SONGS, 9 * song_count(), "table", "sound/song_list", "load_song $B28003: data, samples, effects")
    c.add(COMMON_SAMPLES, sample_list(COMMON_SAMPLES), "list", "sound/common_samples", "init_sound $B28000")
    c.add(SAMPLES, 3 * sample_count(), "table", "sound/sample_list", "the loader of samples $B28366")
    there = set()
    for s in range(sample_count()):
        a = l(SAMPLES + 3 * s)
        if a in there: continue
        there.add(a)
        c.add(a, 4 + w(a + 2), "sound: sample", "sound/sample_%03d" % s, "the loader of samples $B28366")
    # A block says how many words go to the sound CPU, and that is often two words more than it has: it ends where the next thing begins (loose)
    c.add(COMMON_EFFECTS, sound_block(COMMON_EFFECTS), "sound: effects", "sound/common_effects", "init_sound $B28000", loose=True)
    for s in range(song_count()):
        for a, kind, name in ((l(SONGS + 9 * s), "sound: song", "sound/song_%02d" % s), (l(SONGS + 9 * s + 3), "list", "sound/song_samples"), (l(SONGS + 9 * s + 6), "sound: effects", "sound/effects_%02d" % s)):
            if a in there or a < 0xC00000: continue
            there.add(a)
            if kind == "list": c.add(a, sample_list(a), kind, name, "load_song $B28003, song %d" % s)
            else: c.add(a, sound_block(a), kind, name, "load_song $B28003, song %d" % s, loose=True)


# ---- levels (docs/world.md, docs/objects.md) ------------------------------------------------------------------------------------
LEVEL_HEADERS, LEVEL_THINGS, LEVEL_COUNT = 0xFD0000, 0xFE0000, 512


def level_header(level):
    """-> (address of the own part, its bytes, address of the shared part) or None. The form: docs/world.md, "Header" """
    at = w(LEVEL_HEADERS + 2 * level)
    if not at: return None
    at |= 0xFD0000
    kind = w(at)
    if kind == 0: return None
    p = at + 2 + (2 if kind == 2 else 0)
    shared = 0xFD0000 | w(p + 1)
    p += 13
    while b(p) != 0xFF: p += 5
    p += 1
    if kind == 1:
        while not w(p) & 0x8000: p += 2
        p += 2
    return at, p - at, shared


def read_levels(c):
    user = "read_level_header $BB97AE"
    c.add(LEVEL_HEADERS, 2 * LEVEL_COUNT, "table", "levels/header_list", user)
    shared = set()
    for level in range(LEVEL_COUNT):
        h = level_header(level)
        if not h: continue
        c.add(h[0], h[1], "level: header", "levels/headers", user + ", level %d" % level)
        shared.add(h[2])
    for a in sorted(shared): c.add(a, 11, "level: shared header", "levels/headers", user)
    c.add(LEVEL_THINGS, 2 * LEVEL_COUNT, "table", "levels/thing_list", "sort_things $BBA3D6")


# ---- things of the levels and spawn scripts (docs/objects.md, "Spawn scripts") ------------------------------------------------
THING_LISTS, KIND_SCRIPTS, SPAWN_SCRIPTS = 0xFE0000, 0xFF0040, 0xFF218C
SCRIPT_LEN = {0xFF: 3, 0xFE: 3, 0xFD: 3, 0xFC: 3, 0xFB: 3, 0xFA: 3, 0xF9: 3, 0xF8: 9, 0xF7: 6, 0xF6: 3, 0xF5: 1, 0xF4: 12, 0xF3: 3, 0xF2: 3, 0xF1: 4, 0xF0: 1, 0xEF: 1}


def thing_lists():
    """-> [(level, address, bytes with the closing word, [kinds])]: 8 bytes a thing (flags, x, y, kind) until a word 0"""
    out = []
    for level in range(512):
        if not w(THING_LISTS + 2 * level): continue
        a = start = THING_LISTS + w(THING_LISTS + 2 * level)
        kinds = []
        while w(a) and a - start < 0x4000: kinds.append(w(a + 6)); a += 8
        out.append((level, start, a + 2 - start, kinds))
    return out


def spawn_script(at):
    """a script in bank $FF from `at` -> (bytes up to its end, [scripts it names]); (None, []) if no end comes"""
    a, subs = at, []
    while a - at < 400 and a < 0xFFFF:
        c = b(0xFF0000 + a)
        if c < 0xEF: a += 3; continue
        if c == 0xF9: subs.append(w(0xFF0000 + a + 1))
        if c == 0xF8: subs += [w(0xFF0000 + a + 5), w(0xFF0000 + a + 7)]
        a += SCRIPT_LEN[c]
        if c in (0xEF, 0xF0): return a - at, subs
    return None, []


def spawn_numbers():
    """the table of $FF218C: words up to the first that cannot be a script behind the table"""
    out = []
    while not out or out[-1] == 0 or out[-1] >= (SPAWN_SCRIPTS & 0xFFFF): out.append(w(SPAWN_SCRIPTS + 2 * len(out)))
    return out[:-1]


def read_things(c):
    kinds = set()
    for level, a, n, k in thing_lists():
        c.add(a, n, "things of the levels", "levels/things", "SpawnFromLevel $BBA647, level %d" % level)
        kinds.update(k)
    c.add(KIND_SCRIPTS, max(kinds) + 2, "table", "levels/kind_scripts", "SpawnFromLevel $BBA647: kind of a thing -> spawn script")
    numbers = spawn_numbers()
    c.add(SPAWN_SCRIPTS, 2 * len(numbers), "table", "levels/spawn_scripts", "Spawn $BB8F61: spawn number -> script")
    todo = [(w(KIND_SCRIPTS + k), "kind $%X of the levels' things" % k) for k in range(0, max(kinds) + 2, 2)] + [(v, "spawn number $%X" % (2 * i)) for i, v in enumerate(numbers) if v]
    done = set()
    while todo:
        at, user = todo.pop(0)
        if at in done: continue
        done.add(at)
        n, subs = spawn_script(at)
        if n is None: continue                           # no script: left to the watch, or open
        c.add(0xFF0000 + at, n, "spawn scripts", "levels/scripts", "RunSpawnScript $BB8FF9, " + user)
        todo += [(x, "called by the script at $FF%04X" % at) for x in subs]


# ---- animation scripts (docs/objects.md, "Animation") ---------------------------------------------------------------------------
ANIMATIONS = 0xF90100


def read_animations(c):
    """The table ends where the first script begins. A script reaches from its start to the next one's start, as tools/anim_sweep.py reads them (parts of scripts are entered by jumps);
    where the last one ends the table does not say."""
    first = min(w(ANIMATIONS + 4 * i) for i in range(64) if w(ANIMATIONS + 4 * i))
    count = (first - (ANIMATIONS & 0xFFFF)) // 4
    c.add(ANIMATIONS, 4 * count, "table", "anims/list", "SetAnimation $B9A0BA: script, flags")
    starts = sorted(set(w(ANIMATIONS + 4 * i) for i in range(count)) - {0})
    for s, e in zip(starts, starts[1:]): c.add(0xF90000 + s, e - s, "animation scripts", "anims/scripts", "SetAnimation $B9A0BA, table $F90100")


READERS = [read_sound, read_pictures, read_tile_sets, read_register_sets, read_layouts, read_named_in_code, read_texts, read_levels, read_things, read_animations]


def claims():
    c = Claims()
    for r in READERS: r(c)
    return c


# ---- pictures for the eye ---------------------------------------------------------------------------------------------------

def colour(v):
    """a colour of the console (15 bits, red lowest) -> (r, g, b) of 8 bits"""
    return ((v & 31) * 255 // 31, (v >> 5 & 31) * 255 // 31, (v >> 10 & 31) * 255 // 31)


def tile_rows(data, at, bits):
    """one tile of 8 x 8 as the picture chip keeps it -> 8 rows of 8 numbers"""
    rows = []
    for y in range(8):
        planes = [data[at + 2 * y + 16 * (p >> 1) + (p & 1)] if at + 2 * y + 16 * (p >> 1) + (p & 1) < len(data) else 0 for p in range(bits)]
        rows.append([sum((planes[p] >> x & 1) << p for p in range(bits)) for x in range(7, -1, -1)])
    return rows


if __name__ == "__main__":
    c = claims()
    by = {}
    for o, n, kind, name, loader in c.list + c.loose: by[kind] = by.get(kind, 0) + n
    for k, n in sorted(by.items(), key=lambda x: -x[1]): print("%8d  %s" % (n, k))
    print("%8d  in all (overlaps counted twice); %d packed blocks, %d of them do not unpack" % (sum(by.values()), len(c.packed), sum(1 for p in c.packed.values() if p[4] is None)))
