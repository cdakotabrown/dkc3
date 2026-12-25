# The packed forms

Three forms. All three are understood from the game's own code (the readable C in `c/world_unpack.c` and `c/world_text.c`, written from the listing) and nothing else.
`tools/unpack.py` unpacks them, `tools/pack.py` packs them, `tools/assets_check.py unpack` and `pack` compare both with the ROM's own routines (below, "What is compared").

| form | routine | entries | used for | blocks found |
|---|---|---|---|---|
| nibbles ("blocks") | $BB8632 | $BB8632 to $7F:X; $BB862F to $7F0000; $BB861E to $7E:X; $BB8615 to the place in $0452; by jump $BB857C, $BB85E5 | tiles, the objects' big pictures, maps of blocks, blocks of tiles | 159 |
| tile map (bit stream) | $BB8A6F | $BB8A6F (X = target), $BB8A73; by jump $BB85DF | maps of tiles for the picture chip | 59 |
| texts (a tree of characters) | $B79D35 | $B78027; $B7802A / $B79D2B add group 15 behind | all texts, per language and group | 60 groups |

Which block is which, with address, sizes and loader: `cfg/assets.d/packed.txt` (made by `tools/assets_map.py`).

## Nibbles, $BB8632

A = bank and high byte, Y... as the callers set them: the source is a 24-bit address, the target a place in WRAM. The block begins with a head of $27 bytes:

| bytes | what |
|---|---|
| 0 | nobody reads it |
| 1, 2 | the bytes that commands 4 and 5 repeat |
| 3, 4 | the bytes of commands 7 and 8 |
| 5-6 | the word of command 6 |
| 7-$26 | 16 words for command F |

Behind it a stream of nibbles, the high nibble of a byte first. Each command is one nibble:

| command | then | does |
|---|---|---|
| 0 | n; n bytes | n bytes as they are. n = 0: the end |
| 1 | a byte | that byte |
| 2 | two bytes | those two |
| 3 | n; a byte | the byte n+3 times |
| 4, 5 | n | the head's byte 1 (or 2) n+3 times |
| 6 | | the head's word |
| 7, 8 | | the head's byte 3 (or 4) |
| 9 | d | the word that lies d+2 bytes back |
| A | n; a byte b | n+3 bytes from n+3+b back |
| B | n; three nibbles d | n+3 bytes from $103+d back |
| C | n; two bytes d (high first) | n+3 bytes from d back |
| D | | the last byte again |
| E | | the last word again |
| F | n | word n of the head's table |

Copies from behind go byte by byte, so a copy may reach into what it is writing. The packed length ends with the byte that holds the last nibble; when that is its high nibble, the low one is whatever the makers' packer left there (the files keep it, `last`).

## Tile map, $BB8A6F

Byte 0: flags; bytes 1-2: the number of words; then a stream of bits, the highest bit of a byte first. The original keeps the position as 16 bits and reads two bytes at the byte it points into;
all fields have an even number of bits, the position is always even. All words are first set to (flags & $E0) << 8, then passes run over them, each OR-ing its bits into every word from the first on:

| pass | when | command | |
|---|---|---|---|
| bit 13, bit 14, bit 15 | flags bit 0, 1, 2 | 2 bits: `0v` one word with v; `1v` + 6 bits n: n words with v, n = 0 ends the pass | |
| palette (bits 10-12) | always | 4 bits: `0vvv` one word; `1vvv` + 4 bits n: n words, n = 0 ends | |
| tile number (bits 0-9) | always | 12 bits `cc` + number: 00 one word; 01 + 6 bits n: n words with it, n = 0 ends; 10 + 4 bits n: n words counting up; 11 + 4 bits n: counting down | |

Oddities of the original, kept: only the first pass starts at the target that X names, the others at 0 (every caller we found passes 0); a counting run of 0 would be 65536 words (no block has one).

## Texts, $B79D35

A = the group (1 to 20), the language in $06D6. Tables in bank $B7: $B79DE6 the trees (a word for each language), $B79DEC the base of the groups, $B79DF2 the first entry (a byte: 0, 80, 160),
$B79DF5 the groups, 4 bytes each: the number of characters and the offset of the packed bits in bank $FA. A tree (from $B79EE5): a word, the root; then nodes of 5 bytes at tree+1+node:
the character (a leaf has both children 0), the child for a 1, the child for a 0. The bits come as 16-bit words, the highest bit first; each character begins at the root.
The characters go to $7EA9DE on (+$20 into `TextOut`), and for each character 0 the place behind it goes into the table of line starts at $7EA7BC.
The last word a group reads can be the first word of the next group.

The tables hold three languages. Language 0 is English, 1 French. Language 2 gives no words (16618 "lines" of letters without sense): the third entries are probably not a language at all but
what lies behind the tables. The menu cannot choose it (its option turns 0 into 1 and back, docs/menu.md); only the start of the game takes a 2 from the battery memory ($8082DB reads $6008 and
lets 0 to 2 through), so it needs a battery memory that this game did not write. The scenario `m_lang2` does that; in it 314 of the 19614 packed bytes of "language 2" were read, in one group.
The files keep it (`texts/language_2.txt`) so that the round trip holds.

## What is compared, and the results (2026-12-25)

The ROM's routines are run by `build/assets/probe/dkc3_probe` (`tools/assets_probe.py build`): the translated code of the PC program with a hook that calls one routine with given registers on a
cleared memory and prints a CRC-32 of every run of bytes it wrote. `tools/assets_check.py` compares addresses, lengths and CRC-32 with `tools/unpack.py`'s output.

`tools/assets_check.py unpack`:
```
blocks named by tables and code: 218 compared with the ROM's routines ($BB8632, $BB8A6F), 2245551 bytes unpacked, 0 differ
texts: 60 groups compared with the ROM's routine ($B79D35), 0 differ
calls of the unpackers in watched plays: 377 different ones compared, 0 differ; 0 of their blocks are not named by the tables we follow
planted: one byte changed in a block and in a text of a copy of the ROM: 2 of 2 found
```
The third line is the other direction: every call of an unpacker that happened in 715 watched plays (all 161 levels, the attract mode, all recorded tours and scenarios) is a block the tables gave us.
A block that only code never run and never read by `tools/assets.py` names would be missed by both; the map (docs/assets.md) lists what no play read.

`tools/assets_check.py pack`:
```
from the records: 218 of 218 blocks give the ROM's packed bytes again
our own packer: 218 of 218 blocks come back from the ROM's routines as the same data; 59 of them are the ROM's bytes exactly; 1303559 bytes packed, the ROM has 1357132
the makers' rule (docs/compression.md): nibble blocks with the ROM's head: 159 of 159 are the ROM's bytes exactly; with a head we choose from the data: 0 of 159; tile maps: 59 of 59
planted: the first word of a head swapped with the second: other bytes
texts: 60 of 60 groups come back from the ROM's routine; 50 are the ROM's bytes exactly with zeros behind the last character, all 60 with the ROM's last bits
planted: one nibble of a block of ours changed: found
```
- "From the records": the unpacker notes each command; the packer writes these commands again. That gives the ROM's bytes for every block and is what the asset files use.
- "Our own packer" (`pack.blocks`) looks for the shortest stream; its blocks are put into a copy of the ROM and unpacked there by the ROM's routines. It is 4 % smaller than the makers' in all.
- "The makers' rule" (`pack.blocks_makers`, `pack.tilemap`): below. With the 39 bytes of a block's head given, every nibble block comes out as the ROM has it; the head itself we cannot make yet.
- Texts: the trees are the ROM's, so the bits are given; only the bits behind the last character differ: in 10 groups (all of language 2) they are not zeros.

## The makers' packer
Found on 2026-12-25 by comparing our guesses with the ROM's commands (not from any description). It does not go through the data once; it makes **passes**, and each pass gives one kind
of command to bytes that no earlier pass took:

1. **Runs**: three or more equal bytes, at most 18 at a time, from left to right (commands 4 and 5 for the head's two run bytes, else 3). What is left of a longer run and is shorter than 3 stays free.
2. **Pieces to repeat, 4 to 18 bytes, the longest first**: for each length from 18 down to 4 the data is gone through from left to right; a piece is taken if all its bytes are free and the
   same bytes stand earlier. The source is the nearest one that ends before the piece begins (a piece never runs into itself, though the format allows it) and that does not begin at the
   block's first byte; only the bytes directly before, when they begin the block, may be said again (4 from 4 back at place 4, 8 from 8 back at place 8). A piece never holds the block's last byte.
   Command A if it is less than $103 back, B up to $1102, else C.
3. **The head's words** (commands 6 and F), from left to right, two free bytes each.
4. **Pieces of 3 bytes** as in 2; with command C only up to $1104 back.
5. **The head's two bytes** (7, 8).
6. **A word from 2 to 16 back** (E for 2, else 9 with the nearest; 17 is never used, the format allows it); not the block's last two bytes.
7. **The byte before** (D).
8. **Plain bytes**: one is command 1, two are command 2, 3 to 15 command 0; more than 15 are several.

So a word of the head's table wins over "the last word again", which is shorter, and a single byte of the head splits what could be one word command: that is where the 4 % go.

**The head**, as far as found: the two run bytes are the values with the most bytes in runs (pass 1); the 17 words are the pairs that are most frequent among the bytes still free after pass 2,
counted at every place, the most frequent first; the two single bytes are the most frequent among the bytes free after pass 4. Byte 0 is 0 in all 159 blocks.
Not found: the order among values that are equally frequent (it decides which words still get into the table and where), and what stands in a place for which there is no value
(seen: $A9 $AA with no run at all, mostly $AB as the second value). Probably the order their sort left; it follows neither the value nor the first place.
With our own order: run bytes as the ROM's in 151 of 159 blocks, single bytes in 136, the first word in 152, the 17 words as a set in 52, in the same order in 0.

**Tile maps**: a run command from 5 equal values on in the passes for bits 13 to 15, from 3 on for the palette (below that single words); tile numbers as `tilemap` in tools/pack.py. 59 of 59.

What was tried before the passes and did not fit, so that nobody tries it again: one pass from left to right taking the longest command (73 % of the commands);
the same with a fixed order of the commands and a look at the next byte (79-81 %); passes with pieces from left to right instead of the longest first (83 %);
pieces of 3 in the same pass as the longer ones (90 %); the head's words in two passes, first 6 then F (99.2 %).

## Open
- The makers' packer: the order among equally frequent values in a block's head (above). Until then a block from changed data cannot be said to be "as the makers would have packed it".
- Ways 2 and 3 of `load_tiles` ($BB8CF6: bits 6-7 of a record's bank byte, table $BB8D88, both $BB8DE4): nothing is unpacked there; the code takes X back and jumps into the plain way's end ($BB8D47)
  with A 16 bits wide, where the size and the DMA registers are written, so the DMA would send what is in $7F0000 from before. **No set of the table has them.** What looked like a block of way 2
  ($C8B600 in "set 24") was a misreading: set 24 has offset 0, which is no set, and its "record" was the table of offsets itself (its first words are $0088, $00B6, $00D3, $00E9). Nothing is left open here but who would ask for set 24.
- Whether "language 2" is anything (above): probably not.
- DBR and the registers the unpackers leave behind are compared in the C's own checks (tools/ccheck.py world), not here.
