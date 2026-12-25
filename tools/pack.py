#!/usr/bin/env python3
"""Packs data into the game's three packed forms (docs/compression.md), so that the game's own unpackers give the data back.

Each form has two ways:
  from a record   the commands that the ROM's block has, as tools/unpack.py notes them: gives the ROM's bytes again, byte for byte.
                  The record holds no data but the head of a block (39 bytes); what a command repeats is checked against the data
  our own packer  for data that has no record (a changed file). It is not the makers' packer: its blocks are of another size

  tools/pack.py blocks <file> [-o packed]      our own packer on a file; prints the sizes
tools/assets_check.py compares both ways with the ROM's unpackers."""
import os, sys
from collections import Counter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game, unpack

HEAD = unpack.HEAD


class Bad(ValueError): pass


class Nibbles:
    def __init__(self): self.n = []
    def put(self, *values):
        for v in values:
            if not 0 <= v < 16: raise Bad("nibble %r" % (v,))
            self.n.append(v)
    def byte(self, v): self.put(v >> 4, v & 15)
    def bytes(self, pad=0):
        n = self.n + ([pad] if len(self.n) & 1 else [])
        return bytes(n[i] << 4 | n[i + 1] for i in range(0, len(n), 2))


# ---- blocks of nibbles ($BB8632) -------------------------------------------------------------------------------------------

def blocks_from_record(data, head, record, pad=0):
    """-> the packed block. head: its first 39 bytes; record: [(command, ...)] of unpack.blocks; pad: the last half byte if the commands end in the middle of one."""
    if len(head) != HEAD: raise Bad("the head has %d bytes" % len(head))
    run_a, run_b, byte_a, byte_b = head[1:5]
    word_a, table = head[5:7], [head[7 + 2 * i:9 + 2 * i] for i in range(16)]
    out, at = Nibbles(), 0

    def expect(what, n):
        nonlocal at
        if data[at:at + n] != what: raise Bad("command %X at %d does not give the data" % (c, at))
        at += n

    def back(n, d):
        if not 0 < d <= at: raise Bad("command %X at %d reaches %d back" % (c, at, d))
        piece = bytearray()
        for k in range(n): piece.append((data[at - d + k] if k < d else piece[k - d]))
        expect(bytes(piece), n)

    for item in record:
        c = item[0]
        if c == 0:
            n = item[1]
            out.put(0, n)
            if n == 0: break
            for v in data[at:at + n]: out.byte(v)
            if at + n > len(data): raise Bad("the record wants more data than there is")
            at += n
        elif c in (1, 2):
            out.put(c)
            for v in data[at:at + c]: out.byte(v)
            if at + c > len(data): raise Bad("the record wants more data than there is")
            at += c
        elif c == 3:
            n = item[1]
            if at >= len(data): raise Bad("the record wants more data than there is")
            v = data[at]; out.put(3, n - 3); out.byte(v); expect(bytes([v]) * n, n)
        elif c in (4, 5): n = item[1]; out.put(c, n - 3); expect(bytes([run_a if c == 4 else run_b]) * n, n)
        elif c == 6: out.put(6); expect(bytes(word_a), 2)
        elif c == 7: out.put(7); expect(bytes([byte_a]), 1)
        elif c == 8: out.put(8); expect(bytes([byte_b]), 1)
        elif c == 9: d = item[1]; out.put(9, d - 2); back(2, d)
        elif c == 10: n, d = item[1:]; out.put(10, n - 3); out.byte(d - n); back(n, d)
        elif c == 11: n, d = item[1:]; out.put(11, n - 3, (d - 0x103) >> 8); out.byte((d - 0x103) & 0xFF); back(n, d)
        elif c == 12: n, d = item[1:]; out.put(12, n - 3); out.byte(d >> 8); out.byte(d & 0xFF); back(n, d)
        elif c == 13: out.put(13); back(1, 1)
        elif c == 14: out.put(14); back(2, 2)
        elif c == 15: out.put(15, item[1]); expect(bytes(table[item[1]]), 2)
        else: raise Bad("command %r" % (c,))
    else: raise Bad("the record has no end")
    if at != len(data): raise Bad("the record gives %d bytes, the data has %d" % (at, len(data)))
    return bytes(head) + out.bytes(pad)


def choose_head(data):
    """the bytes and words that the short commands stand for: the most frequent ones. -> 39 bytes"""
    runs, at = Counter(), 0
    while at < len(data):
        end = at
        while end < len(data) and data[end] == data[at]: end += 1
        if end - at >= 3: runs[data[at]] += (end - at + 17) // 18
        at = end
    singles = Counter(data)
    words = Counter(bytes(data[i:i + 2]) for i in range(len(data) - 1))
    pick = lambda c, n, fill: [k for k, _ in c.most_common(n)] + [fill] * (n - len(c))
    ra, rb = pick(runs, 2, 0)
    ba, bb = pick(singles, 2, 0)
    w = pick(words, 17, b"\0\0")
    return bytes([0, ra, rb, ba, bb]) + w[0] + b"".join(w[1:])


def blocks(data, head=None):
    """Our own packer: the shortest row of commands among those it looks at (the nearest place of each length to repeat from). -> the packed block"""
    data = bytes(data)
    if len(data) > 0x10000: raise Bad("a block holds at most 65536 bytes")
    head = bytes(head) if head is not None else choose_head(data)
    run_a, run_b, byte_a, byte_b = head[1:5]
    word_a, table = head[5:7], {}
    for i in range(16): table.setdefault(head[7 + 2 * i:9 + 2 * i], i)
    n, INF = len(data), 1 << 60
    cost, how = [INF] * (n + 1), [None] * (n + 1)
    cost[0] = 0

    def relax(at, length, nibbles, item):
        if cost[at] + nibbles < cost[at + length]: cost[at + length] = cost[at] + nibbles; how[at + length] = (at, item)

    for i in range(n):
        if cost[i] == INF: continue
        left = n - i
        v = data[i]
        relax(i, 1, 3, (1,))
        if left >= 2: relax(i, 2, 5, (2,))
        for k in range(3, min(15, left) + 1): relax(i, k, 2 + 2 * k, (0, k))
        if v == byte_a: relax(i, 1, 1, (7,))
        if v == byte_b: relax(i, 1, 1, (8,))
        if i >= 1 and v == data[i - 1]: relax(i, 1, 1, (13,))
        run = 1
        while run < 18 and run < left and data[i + run] == v: run += 1
        for k in range(3, run + 1):
            relax(i, k, 4, (3, k))
            if v == run_a: relax(i, k, 2, (4, k))
            if v == run_b: relax(i, k, 2, (5, k))
        if left >= 2:
            pair = data[i:i + 2]
            if pair == word_a: relax(i, 2, 1, (6,))
            if pair in table: relax(i, 2, 2, (15, table[pair]))
            if i >= 2 and pair == data[i - 2:i]: relax(i, 2, 1, (14,))
            for d in range(3, min(17, i) + 1):
                if pair == data[i - d:i - d + 2]: relax(i, 2, 2, (9, d)); break
        if left >= 3 and i >= 1:
            # the longest piece to repeat from anywhere before (command C, which may run into itself), then the nearer and cheaper A and B for each length it allows
            longest, where = 0, {}
            k = 3
            while k <= min(18, left):
                p = data.rfind(data[i:i + k], max(0, i - 0xFFFF), i + k - 1)
                if p < 0: break
                where[k] = p; longest = k; k += 1
            for k in range(3, longest + 1):
                relax(i, k, 6, (12, k, i - where[k]))
                p = data.rfind(data[i:i + k], max(0, i - k - 255), i)
                if p >= 0: relax(i, k, 4, (10, k, i - p))
                elif i >= 0x103:
                    p = data.rfind(data[i:i + k], max(0, i - 0x1102), i - 0x103 + k)
                    if p >= 0: relax(i, k, 5, (11, k, i - p))
    record, at = [], n
    while at:
        at, item = how[at]
        record.append(item)
    record.reverse()
    record.append((0, 0))
    return blocks_from_record(data, head, record)


# ---- the makers' packer, as far as it was found (docs/compression.md, "The makers' packer") ----------------------------------------
C3_LIMIT = 0x1104        # a piece of 3 bytes is repeated only from this near


class Makers:
    """The passes of the makers' packer over one block. Each pass gives one kind of command to bytes that are still free; what is left at the end is plain bytes.
    The order: runs; pieces of 4 and more to repeat, the longest first; the head's words; pieces of 3; the head's two bytes; a word from 2 to 16 back; the byte before; plain."""
    def __init__(self, data):
        self.data, self.n = bytes(data), len(data)
        self.taken, self.cmd = bytearray(self.n), {}
        self.longest = None

    def free(self, i, k): return i + k <= self.n and self.taken.find(1, i, i + k) < 0

    def put(self, i, k, item):
        self.cmd[i] = item
        self.taken[i:i + k] = b"\1" * k

    def free_bytes(self): return [i for i in range(self.n) if not self.taken[i]]

    def runs(self):
        """-> {value: bytes in its runs}; the runs are marked, their commands named by name_runs() when the head is known"""
        d, i, count = self.data, 0, Counter()
        while i < self.n:
            e = i
            while e < self.n and d[e] == d[i] and e - i < 18: e += 1
            if e - i >= 3: self.put(i, e - i, (3, e - i)); count[d[i]] += e - i; i = e
            else: i += 1
        return count

    def name_runs(self, run_a, run_b):
        for i, item in self.cmd.items():
            if item[0] == 3 and self.data[i] in (run_a, run_b): self.cmd[i] = (4 if self.data[i] == run_a else 5, item[1])

    def source(self, i, k):
        """where to repeat k bytes at i from: the nearest place that ends before i and is not the block's first byte; the bytes just before may be said again from there too"""
        d = self.data
        q = d.rfind(d[i:i + k], 1, i)
        if q < 0 and i == k and d[0:k] == d[i:i + k]: q = 0
        if q < 0: return None
        back = i - q
        if back < 0x103: return (10, k, back)
        if back <= 0x1102: return (11, k, back)
        if k >= 4 or back <= C3_LIMIT: return (12, k, back)
        return None

    def copies(self, least, most=18):
        """pieces of `most` down to `least` bytes, for each length from left to right; never the block's last byte"""
        d, n = self.data, self.n
        if self.longest is None:                         # the longest piece that can be repeated at each place, whatever is free
            self.longest = bytearray(n)
            for i in range(3, n):
                k = 3
                while k <= 18 and i + k <= n - 1 and d.rfind(d[i:i + k], 1, i) >= 0: k += 1
                self.longest[i] = k - 1 if k > 3 else 0
                if i <= 18 and 2 * i <= n - 1 and d[0:i] == d[i:2 * i]: self.longest[i] = max(self.longest[i], i)     # the bytes just before, from the block's first byte on
        for k in range(most, least - 1, -1):
            i = 0
            while i + k <= n - 1:
                if self.longest[i] >= k and self.free(i, k):
                    item = self.source(i, k)
                    if item: self.put(i, k, item); i += k; continue
                i += 1

    def words(self, word_a, table):
        d, i = self.data, 0
        while i + 2 <= self.n:
            if self.free(i, 2):
                pair = d[i:i + 2]
                if pair == word_a: self.put(i, 2, (6,)); i += 2; continue
                if pair in table: self.put(i, 2, (15, table[pair])); i += 2; continue
            i += 1

    def single(self, value, command):
        for i in range(self.n):
            if not self.taken[i] and self.data[i] == value: self.put(i, 1, (command,))

    def word_back(self):
        d, i = self.data, 0
        while i + 2 <= self.n - 1:
            if self.free(i, 2):
                for back in range(2, min(16, i) + 1):
                    if d[i:i + 2] == d[i - back:i - back + 2]: self.put(i, 2, (14,) if back == 2 else (9, back)); break
                if self.taken[i]: i += 2; continue
            i += 1

    def byte_back(self):
        for i in range(1, self.n):
            if not self.taken[i] and self.data[i] == self.data[i - 1]: self.put(i, 1, (13,))

    def plain(self):
        i = 0
        while i < self.n:
            if self.taken[i]: i += 1; continue
            e = i
            while e < self.n and not self.taken[e] and e - i < 15: e += 1
            self.put(i, e - i, (1,) if e - i == 1 else (2,) if e - i == 2 else (0, e - i))
            i = e

    def record(self): return [self.cmd[i] for i in sorted(self.cmd)] + [(0, 0)]


def most(count, n, first):
    """the n values counted most often; among equals the one that `first` puts first"""
    return sorted(count, key=lambda v: (-count[v], first(v)))[:n]


def blocks_makers(data, head=None, pad=0, ties=None):
    """The block as the makers' packer made it, as far as its rule was found. head: the ROM's 39 bytes; without it the head is chosen as they probably chose it."""
    data = bytes(data)
    m = Makers(data)
    made = bytearray(HEAD)
    runs = m.runs()
    if head is None:
        r = most(runs, 2, lambda v: -v)
        made[1:3] = bytes(r + [0xAB]) if len(r) == 1 else bytes(r) if r else b"\xA9\xAA"     # with no run the makers' heads have $A9 $AA; with one run mostly $AB second
    else: made[1:3] = head[1:3]
    m.name_runs(made[1], made[2])
    m.copies(4)
    if head is None:
        free = m.taken
        pairs, where = Counter(), {}
        for i in range(m.n - 1):
            if not free[i] and not free[i + 1]: pairs[data[i:i + 2]] += 1; where.setdefault(data[i:i + 2], i)
        w = most(pairs, 17, ties(where) if ties else (lambda v: where[v]))
        w += [b"\0\0"] * (17 - len(w))
        made[5:HEAD] = b"".join(w)
    else: made[5:HEAD] = head[5:HEAD]
    table = {}
    for i in range(16): table.setdefault(bytes(made[7 + 2 * i:9 + 2 * i]), i)
    m.words(bytes(made[5:7]), table)
    m.copies(3, 3)
    if head is None:
        singles = Counter(data[i] for i in m.free_bytes())
        b = most(singles, 2, lambda v: -v)
        made[3:5] = bytes((b + [0xAB, 0xAB])[:2])
    else: made[3:5] = head[3:5]
    m.single(made[3], 7)
    m.single(made[4], 8)
    m.word_back()
    m.byte_back()
    m.plain()
    if head is not None: made[0] = head[0]
    return blocks_from_record(data, bytes(made), m.record(), pad)


# ---- maps of tiles ($BB8A6F) -----------------------------------------------------------------------------------------------

class Bits:
    def __init__(self): self.v, self.n = 0, 0
    def put(self, value, n):
        if not 0 <= value < 1 << n: raise Bad("%d does not fit into %d bits" % (value, n))
        self.v = self.v << n | value; self.n += n
    def bytes(self, pad=0):
        fill = -self.n % 8
        return ((self.v << fill) | (pad & ((1 << fill) - 1))).to_bytes((self.n + fill) // 8, "big")


FIELDS = {"bit13": (1, 13, 6), "bit14": (1, 14, 6), "bit15": (1, 15, 6), "palette": (3, 10, 4)}


def tilemap_from_record(data, flags, count, record, pad=0):
    """-> the packed map. flags: its first byte; count: the number of words it names; record: [(pass, kind, value, count)] of unpack.tilemap."""
    out, words, at, last = Bits(), {}, 0, None
    for i in range(count): words[i] = (flags & 0xE0) << 8

    def add(value, n):
        nonlocal at
        for i in range(at, at + n): words[i] = words.get(i, 0) | value
        at += n

    for name, kind, value, n in record:
        if name != last: at, last = 0, name
        if name in FIELDS:
            vb, shift, cb = FIELDS[name]
            if kind == "one": out.put(value, vb + 1); add(value << shift, 1)
            else: out.put(1 << vb | value, vb + 1); out.put(n, cb); add(value << shift, n)
        elif kind == "one": out.put(value, 12); add(value, 1)
        elif kind == "run": out.put(0x400 | value, 12); out.put(n, 6); add(value, n)
        else:
            out.put((0xC00 if kind == "down" else 0x800) | value, 12); out.put(n, 4)
            for _ in range(n): add(value, 1); value = (value + (-1 if kind == "down" else 1)) & 0xFFFF
    made = bytearray()
    for i in range(max(words) + 1 if words else 0): v = words.get(i, 0); made += bytes((v & 0xFF, v >> 8))
    if bytes(made) != bytes(data): raise Bad("the record does not give the data")
    return bytes([flags, count & 0xFF, count >> 8]) + out.bytes(pad)


def tilemap(data):
    """Our own packer for a map of tiles: words whose bits 0-9 are the tile, 10-12 the palette, 13-15 priority and mirrors. -> the packed map"""
    if len(data) % 2 or not data: raise Bad("a map of tiles is a row of words")
    words = [data[i] | data[i + 1] << 8 for i in range(0, len(data), 2)]
    if len(words) > 0x8000: raise Bad("too many words")
    flags, record = 0, []
    for k, name in enumerate(("bit13", "bit14", "bit15")):
        values = [w >> (13 + k) & 1 for w in words]
        if all(values): flags |= 0x20 << k
        elif any(values): flags |= 1 << k; record += plain_runs(name, values, 63, 5)
    record += plain_runs("palette", [w >> 10 & 7 for w in words], 15, 3)
    tiles, at = [w & 0x3FF for w in words], 0
    while at < len(tiles):
        v = tiles[at]
        same = up = down = 1
        while at + same < len(tiles) and same < 63 and tiles[at + same] == v: same += 1
        while at + up < len(tiles) and up < 15 and tiles[at + up] == v + up: up += 1
        while at + down < len(tiles) and down < 15 and tiles[at + down] == v - down: down += 1
        # bits for each tile: one 12; a run of the same 18 for up to 63; a counting run 16 for up to 15
        best = max((same / 18, "run", same), (up / 16, "up", up), (down / 16, "down", down), (1 / 12, "one", 1))
        record.append(("tile", best[1], v, best[2])); at += best[2]
    record.append(("tile", "run", 0, 0))
    return tilemap_from_record(data, flags, len(words), record)


def plain_runs(name, values, longest, worth):
    """one field of all words: runs of `worth` and more of the same value as a run, the others one by one; a run of 0 ends the pass"""
    out, at = [], 0
    while at < len(values):
        n = 1
        while at + n < len(values) and n < longest and values[at + n] == values[at]: n += 1
        if n >= worth: out.append((name, "run", values[at], n)); at += n
        else: out.append((name, "one", values[at], 1)); at += 1
    out.append((name, "run", 0, 0))
    return out


# ---- texts ($B79D35) -------------------------------------------------------------------------------------------------------

def text_codes(rom, language):
    """-> {character: (bits, number of bits)} by the language's tree in the ROM"""
    tree, root = unpack.text_tree(rom, language)
    codes, todo = {}, [(root, 0, 0)]
    while todo:
        node, bits, n = todo.pop()
        one, zero = unpack._w(rom, tree + 2 + node), unpack._w(rom, tree + 4 + node)
        if not one and not zero: codes.setdefault(rom[(tree + 1 + node) & 0x3FFFFF], (bits, n)); continue
        if n > 64: raise Bad("the tree goes round")
        if one: todo.append((one, bits << 1 | 1, n + 1))
        if zero: todo.append((zero, bits << 1, n + 1))
    return codes


def text(rom, language, characters, pad=0):
    """-> the packed bits as the game reads them: words, the highest bit first. The unpacker needs one more bit behind the last character to see that it is one."""
    codes, out = text_codes(rom, language), Bits()
    for c in characters:
        if c not in codes: raise Bad("the tree of language %d has no character $%02X" % (language, c))
        out.put(*codes[c])
    total = out.n + 1
    fill = -total % 16
    v = ((out.v << (1 + fill)) | (pad & ((1 << (1 + fill)) - 1))).to_bytes((total + fill) // 8, "big")
    return b"".join(v[i + 1:i + 2] + v[i:i + 1] for i in range(0, len(v), 2))


def main():
    import argparse
    ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
    ap.add_argument("form", choices=["blocks", "tilemap"]); ap.add_argument("file"); ap.add_argument("-o")
    a = ap.parse_args()
    data = open(a.file, "rb").read()
    packed = blocks(data) if a.form == "blocks" else tilemap(data)
    print("%d bytes -> %d packed" % (len(data), len(packed)))
    if a.o:
        if not os.path.abspath(a.o).startswith(os.path.join(game.ROOT, "build") + os.sep): sys.exit("parts of the game only into build/")
        open(a.o, "wb").write(packed)


if __name__ == "__main__":
    main()
