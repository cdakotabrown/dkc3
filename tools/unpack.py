#!/usr/bin/env python3
"""The game's three packed forms, unpacked. Written from our own C (c/world_unpack.c, c/world_text.c) and compared with the ROM's routines by
tools/assets_check.py; the forms: docs/compression.md.

  tools/unpack.py blocks C2FAC9 [-o file]      a block of $BB8632 (nibbles)
  tools/unpack.py tilemap C2FAC9 [-o file]     a map of tiles of $BB8A6F (bit stream)
  tools/unpack.py text 0 1 [-o file]           the texts of language 0, group 1, of $B79D35 (a tree of characters)
Output files are parts of the game: only into ignored folders (build/)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game

HEAD = 0x27                 # of a block of nibbles: a byte nobody reads, 2 bytes for runs, 2 single bytes, a word, 16 words


class Bad(ValueError): pass


def blocks(rom, address, limit=0x10000, record=None):
    """The form of $BB8632. -> (data, number of packed bytes). `address`: CPU address in banks $C0-$FF.
    record: a list that gets (command, count or distance ...) for each command, so that tools/pack.py can make the same bytes again."""
    base = address & 0x3FFFFF
    run_a, run_b, byte_a, byte_b = rom[base + 1:base + 5]
    word_a, table = rom[base + 5:base + 7], [rom[base + 7 + 2 * i:base + 9 + 2 * i] for i in range(16)]
    at, out = 2 * (base + HEAD), bytearray()            # at: in nibbles; the high one of a byte comes first

    def nibble():
        nonlocal at
        b = rom[at >> 1]
        at += 1
        return b & 15 if not at & 1 else b >> 4

    def byte(): h = nibble(); return h << 4 | nibble()

    def back(n, distance, c):
        if not 0 < distance <= len(out): raise Bad("command %X at output %d reaches %d back" % (c, len(out), distance))
        for _ in range(n): out.append(out[-distance])

    while len(out) <= limit:
        c = nibble()
        note = (c,)
        if c == 0:
            n = nibble()
            if n == 0:
                if record is not None: record.append((0, 0))
                return bytes(out), ((at + 1) >> 1) - base
            for _ in range(n): out.append(byte())
            note = (0, n)
        elif c == 1: out.append(byte())
        elif c == 2: out.append(byte()); out.append(byte())
        elif c == 3: n = nibble() + 3; out += bytes([byte()]) * n; note = (3, n)
        elif c == 4: n = nibble() + 3; out += bytes([run_a]) * n; note = (4, n)
        elif c == 5: n = nibble() + 3; out += bytes([run_b]) * n; note = (5, n)
        elif c == 6: out += word_a
        elif c == 7: out.append(byte_a)
        elif c == 8: out.append(byte_b)
        elif c == 9: d = nibble() + 2; back(2, d, c); note = (9, d)                   # a word from 2 to 17 back
        elif c == 10: n = nibble() + 3; d = n + byte(); back(n, d, c); note = (10, n, d)
        elif c == 11:
            n = nibble() + 3; d = nibble() << 8; d = 0x103 + (d | byte()); back(n, d, c); note = (11, n, d)
        elif c == 12:
            n = nibble() + 3; d = byte() << 8; d |= byte(); back(n, d, c); note = (12, n, d)
        elif c == 13: back(1, 1, c)
        elif c == 14: back(2, 2, c)
        else: n = nibble(); out += table[n]; note = (15, n)
        if record is not None: record.append(note)
    raise Bad("no end within %d bytes" % limit)


def tilemap(rom, address, target=0, record=None):
    """The form of $BB8A6F: words for the picture chip, made in passes that each add some bits to every word. -> (data, number of packed bytes).
    As in the original only the first pass begins at `target`; every caller says 0.
    record: gets (pass, kind, value, count) for each command."""
    base = address & 0x3FFFFF
    flags, count = rom[base], rom[base + 1] | rom[base + 2] << 8
    if not count: raise Bad("no words")
    words, top = {}, 0
    stream, position, high = base + 3, 0, 0              # position: 16 bits, as the original counts it

    def bits(n):
        nonlocal position, high
        at = stream + (((position + (high >> 2)) & 0xFFFF) >> 3)
        v = (rom[at] << 8 | rom[at + 1]) >> (16 - (position & 6) - n) & ((1 << n) - 1)
        if position + n > 0xFFFF: high += 1
        position = (position + n) & 0xFFFF
        return v

    def add(at, value, n):
        nonlocal top
        for i in range(at, at + n): words[i] = words.get(i, 0) | value
        top = max(top, at + n)
        if at + n > 0x8000: raise Bad("a pass leaves the bank")
        return at + n

    for i in range(count): words[target // 2 + i] = (flags & 0xE0) << 8
    top = target // 2 + count
    used = 0

    def field(name, value_bits, shift, count_bits):
        at, run = 0, 1 << value_bits
        while True:
            command = bits(value_bits + 1)
            value = (command & (run - 1)) << shift
            if not command & run:
                at = add(at, value, 1)
                if record is not None: record.append((name, "one", value >> shift, 1))
                continue
            n = bits(count_bits)
            if record is not None: record.append((name, "run", value >> shift, n))
            if n == 0: return
            at = add(at, value, n)

    if flags & 1: field("bit13", 1, 13, 6)
    if flags & 2: field("bit14", 1, 14, 6)
    if flags & 4: field("bit15", 1, 15, 6)
    field("palette", 3, 10, 4)
    at = 0
    while True:
        command = bits(4) << 8
        command |= bits(8)
        number = command & 0x3FF
        if not command & 0xC00:
            at = add(at, number, 1)
            if record is not None: record.append(("tile", "one", number, 1))
            continue
        n = bits(4 if command & 0x800 else 6)
        if not command & 0x800:
            if record is not None: record.append(("tile", "run", number, n))
            if n == 0: break
            at = add(at, number, n)
            continue
        if n == 0: raise Bad("a counting run of 0 tiles (65536 in the original)")
        if record is not None: record.append(("tile", "down" if command & 0x400 else "up", number, n))
        for _ in range(n):
            at = add(at, number, 1)
            number = (number + (-1 if command & 0x400 else 1)) & 0xFFFF
    used = position + (high << 16)
    if high: raise Bad("a stream of more than 8 KiB: the original goes on at its beginning")
    out = bytearray()
    for i in range(top): v = words.get(i, 0); out += bytes((v & 0xFF, v >> 8))
    return bytes(out), 3 + (used + 7) // 8


# ---- texts ----------------------------------------------------------------------------------------------------------------
TEXT_TREES, TEXT_BASES, TEXT_FIRST, TEXT_GROUPS, TEXT_NODES, TEXT_BANK = 0xB79DE6, 0xB79DEC, 0xB79DF2, 0xB79DF5, 0xB79EE5, 0xFA0000
LANGUAGES = 3


def _w(rom, a): return rom[a & 0x3FFFFF] | rom[(a + 1) & 0x3FFFFF] << 8


def text_groups(rom, language):
    """how many groups the language has: its part of the table ends where the next one's begins, the last one's at the trees"""
    first = rom[(TEXT_FIRST + language) & 0x3FFFFF]
    ends = sorted(rom[(TEXT_FIRST + l) & 0x3FFFFF] for l in range(LANGUAGES)) + [TEXT_NODES - TEXT_GROUPS]
    return (min(e for e in ends if e > first) - first) // 4


def text_place(rom, language, group):
    """-> (address of the packed bits, number of characters). group counts from 1, as the game's A."""
    entry = TEXT_GROUPS + rom[(TEXT_FIRST + language) & 0x3FFFFF] + (group - 1) * 4
    return TEXT_BANK + ((_w(rom, entry + 2) + _w(rom, TEXT_BASES + 2 * language)) & 0xFFFF), _w(rom, entry)


def text_tree(rom, language):
    """-> (address of the tree, its root). A node is 5 bytes at tree + 1 + its number: character, node for a 1, node for a 0; both 0 = a character."""
    tree = TEXT_NODES + _w(rom, TEXT_TREES + 2 * language)
    return tree, _w(rom, tree)


def text(rom, language, group):
    """The form of $B79D35. -> (characters as bytes, number of packed bytes, number of bits used). The bits come as words, the highest bit first."""
    at, left = text_place(rom, language, group)
    tree, root = text_tree(rom, language)
    out, node, start, used = bytearray(), root, at, 0
    if not left: raise Bad("no characters")              # the original would go on for 65536
    while True:
        word = _w(rom, at)
        for k in range(16):
            bit = word >> (15 - k) & 1
            while True:                                  # a character is found by the bit that does not lead on: that bit belongs to the next one
                nxt = _w(rom, tree + 2 + node + (0 if bit else 2))
                if nxt: node = nxt; break
                out.append(rom[(tree + 1 + node) & 0x3FFFFF])
                node = root
                left -= 1
                if not left: return bytes(out), at + 2 - start, used
            used += 1
        at += 2


def text_starts(characters, lines_left=0):
    """What the game notes beside the characters: the place behind each text. The first character of a text says how many lines it has (5 and more: 1, and it is
    a character of the line), a 0 ends a line. -> the places, in characters from the group's first"""
    starts = []
    for at, ch in enumerate(characters):
        c = ch
        if lines_left == 0: lines_left = c = ch if ch < 5 else 1
        if c == 0:
            lines_left = (lines_left - 1) & 0xFF        # a text of "0 lines" has 255: the original counts in a byte
            if lines_left == 0: starts.append(at + 1)
    return starts


def main():
    import argparse, zlib
    ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
    ap.add_argument("form", choices=["blocks", "tilemap", "text"]); ap.add_argument("where", nargs="+"); ap.add_argument("-o")
    a = ap.parse_args()
    rom = open(os.path.join(game.DIR, game.ROM), "rb").read()
    if a.form == "text": data, packed = text(rom, int(a.where[0]), int(a.where[1]))[:2]
    else: data, packed = (blocks if a.form == "blocks" else tilemap)(rom, int(a.where[0], 16))
    print("%s: %d bytes from %d, crc %08X" % (" ".join(a.where), len(data), packed, zlib.crc32(data)))
    if a.o:
        if not os.path.abspath(a.o).startswith(os.path.join(game.ROOT, "build") + os.sep): sys.exit("parts of the game only into build/")
        open(a.o, "wb").write(data)


if __name__ == "__main__":
    main()
