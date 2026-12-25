#!/usr/bin/env python3
"""Which colours a picture or a tile is shown with, and with how many bits a dot: from watched plays (tools/assets_map.py colours -> build/assets/colours.npz).
The ROM does not say it: the object's code and the level choose the colours while the game runs. So a tile that no play showed has no colours here ("not known", grey).
Colours that change (fading, lightning, water) are seen as many sets; the set a tile was seen with most often is taken."""
import os, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import assets_map

GREY4 = [(17 * i, 17 * i, 17 * i) for i in range(16)]
GREY2 = [(85 * i, 85 * i, 85 * i) for i in range(4)]


def rgb(word):
    eight = lambda v: v << 3 | v >> 2
    return eight(word & 31), eight(word >> 5 & 31), eight(word >> 10 & 31)


class Colours:
    def __init__(self):
        seen, self.sets, self.plays = assets_map.load_colours()
        self.by = {4: {}, 2: {}}
        for (tile, bits, c), n in seen.items():
            d = self.by[bits].setdefault(tile, {})
            d[c] = d.get(c, 0) + n

    def of_tile(self, tile, bits):
        """-> the CRC-32 of the set of colours it was seen with most often, or None"""
        d = self.by[bits].get(zlib.crc32(tile))
        return max(d, key=lambda c: (d[c], c)) if d else None

    def rows(self, c, bits):
        """the colours of a set as (r, g, b), the see-through one first"""
        raw = self.sets[c]
        return [(0, 0, 0)] + [rgb(raw[i] | raw[i + 1] << 8) for i in range(0, len(raw), 2)]

    def bits_of(self, data):
        """-> (bits a dot, tiles seen, tiles that are not empty) for a block that may be tiles: the depth with which more of it was seen; (0, 0, n) if none was"""
        best, full4 = (0, 0, 0), 0
        for bits in (4, 2):
            size = 8 * bits
            if len(data) % size: continue
            full = [data[i:i + size] for i in range(0, len(data), size) if any(data[i:i + size])]
            n = sum(zlib.crc32(t) in self.by[bits] for t in full)
            if bits == 4: full4 = len(full)
            if n > best[1]: best = (bits, n, len(full))
        return best if best[0] else (0, 0, full4)

    def paint(self, data, bits):
        """-> (the line of each tile, the PNG's colours, tiles with colours, tiles that are not empty). Line 0 is grey: not known. The sets seen most often get the lines there are."""
        size, most = 8 * bits, 15 if bits == 4 else 63
        tiles = [data[i:i + size] for i in range(0, len(data), size)]
        sets = [self.of_tile(t, bits) if any(t) else None for t in tiles]
        count = {}
        for c in sets:
            if c is not None: count[c] = count.get(c, 0) + 1
        line = {c: i + 1 for i, c in enumerate(sorted(count, key=lambda c: (-count[c], c))[:most])}
        grey = GREY4 if bits == 4 else GREY2
        colours = list(grey)
        for c in sorted(line, key=line.get): colours += self.rows(c, bits)
        return [line.get(c, 0) for c in sets], colours, sum(c in line for c in sets), sum(any(t) for t in tiles)

    def of_picture(self, tiles):
        """a picture of an object (tiles of 4 bits) -> the set that at least half of its tiles that are not empty were seen with, or None"""
        full = [tiles[i:i + 32] for i in range(0, len(tiles), 32) if any(tiles[i:i + 32])]
        count = {}
        for t in full:
            for c in self.by[4].get(zlib.crc32(t), {}): count[c] = count.get(c, 0) + 1
        if not count: return None
        weight = lambda c: (count[c], sum(self.by[4].get(zlib.crc32(t), {}).get(c, 0) for t in full), c)
        best = max(count, key=weight)
        return best if 2 * count[best] >= len(full) else None
