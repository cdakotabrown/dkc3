# The ROM's data: the map and the asset files

State of 2026-12-25 (second round). Everything here is made from the user's ROM by the tools; nothing extracted is in git (`build/` is ignored). The packed forms: [compression.md](compression.md).
The PC program does not read these files yet (see "Open").

## Tools

| command | does |
|---|---|
| `tools/assets_probe.py build` | builds `build/assets/probe/dkc3_probe`: the translated program with a note for every byte of the ROM that is read (by which routine, by the CPU or by DMA/HDMA to which register), hooks on the unpackers, a way to call one routine (`PROBE_CALLS`), and a note of every tile on the screen with its colours (`PROBE_COLOURS`) |
| `tools/assets_map.py watch [--minutes n]` | plays all levels (seed 1, 3400 frames), the attract mode, every recording in `build/lockstep/` and the French variants in `build/assets/french/` with the probe; can be stopped and goes on where it was; result in `build/assets/romwatch.npz`, `calls.txt` |
| `tools/assets_map.py colours [--minutes n]` | the same plays with `PROBE_COLOURS`: `build/assets/colours.npz` |
| `tools/assets_map.py [--holes n]` | writes `cfg/assets.d/` and prints the account; `--holes n` lists what is not identified from n bytes on |
| `tools/assets.py` | the readers of the game's tables (below); prints their totals |
| `tools/unpack.py`, `tools/pack.py` | the packed forms, both ways; `pack.blocks_makers` is the makers' rule |
| `tools/assets_extract.py` | writes the asset files to `build/assets/files/`; `build` makes the ROM from them again and compares the SHA-1 |
| `tools/assets_check.py unpack\|pack\|map\|extract\|wav\|all` | the checks, each with planted faults; 1 to 8 minutes each (`all` is longer than ten) |

`tools/assets_forms.py` holds the forms of the files and `build()`; it never opens the ROM. `tools/assets_account.py` is the account behind `assets_map.py`, `tools/assets_colours.py` the choice of colours,
`tools/assets_brr.c` a harness around the runtime's sample decoder (for `wav`).

## The map: cfg/assets.d

`bank_XX.txt` (one line for each stretch: address, bytes, kind; name; who loads it), `packed.txt` (the 218 packed blocks with both sizes), `summary.txt`. Addresses, sizes and names of routines only; no contents.
Nothing in it is typed in: a stretch is known in one of these ways, in this order.

1. **A reader in `tools/assets.py` follows a table of the game** as the game's routine does:
   the sound's songs, samples and effects ($ED0D86, $EE078A with 196 samples, $F1B663; loader $B28366, `load_song` $B28003); the objects' pictures ($BC8000, 5 bytes each; sets at $B9B775);
   the tile sets ($FD1B03, `load_tiles` $BB8CF6; set 24 has offset 0 and is none); the register sets ($FD294E); the layouts of the levels ($B7B01B: map, blocks, what is solid);
   blocks whose address stands in the code before a call of an unpacker (13); the texts ($B79DE6...); the level headers ($FD0000);
   the things of the levels ($FE0000: 161 lists, 4056 things of 8 bytes, each list closed by a word 0) with the table of their kinds ($FF0040, up to the highest kind a list names, $AAA)
   and the spawn scripts (table $FF218C; every script is read command by command to its end $EF or $F0, the scripts it calls too);
   the animations ($F90100, 877 entries; a script reaches from its start to the next one's start, as tools/anim_sweep.py reads them; where the last one ends the table does not say).
2. **The watch**: a byte that a play read is given to the routine that read it (the lowest address of an instruction that did; its name and area from `cfg/labels.d` and docs/PORT.md), or, if DMA or HDMA took it, to where it was sent
   (VRAM: "sent to VRAM as it is", CGRAM: "colours", HDMA: "HDMA table"). For the routines whose data the documents describe, the kind is named (`KIND_BY_ROUTINE` in tools/assets_account.py: bananas, camera zones,
   hit boxes, colours and types of objects, and what of scripts and things only a play showed); for the others the kind is "data read by the code" with the routine's name.
3. **Unused space, as far as that can be told**: bytes that nobody read and no table names, and that are
   a run of 16 and more equal bytes (zeros, $FF, another value: $80CA6E on is 12 KiB of $F4 with a few other bytes between), or
   the same as the ROM of DKC2 (`../dkc2/baserom/game.sfc`) has at the same place in runs of 32 and more (docs/TRAPS.md: unused space here still holds DKC2), or
   pieces of 24 bytes that DKC2's ROM has at another place (probably the same kind of leftover, moved; with at least 6 different values in a piece).
4. **Not identified**: the rest. Short gaps (up to 16 bytes) between bytes that are read are counted apart; the rest is `open`.

A length that the game's own number overstates (a sound block says two words more than it has; a raw tile block of a set runs into the next) ends where the next known thing begins ("loose" in the code).

`tools/assets_map.py`, as printed (2026-12-25, 745 watched plays):
```
code and its tables                                    240512    5.73 %
data that is accounted for                            3780839   90.14 %
unused space, as far as can be told                     87159    2.08 %
    not read: zeros                                                  5527
    not read: filled with $FF                                        6365
    not read: filled with one other value                           10652
    not read: the same bytes as DKC2's ROM has at the same place    52879
    not read: bytes that DKC2's ROM has at another place            11736
not identified                                          85794    2.05 %
    not read: between bytes that are read                5857
    open                                                79937
all                                                   4194304
of the 3953792 bytes that are not code, 3780839 are accounted for as data: 95.63 %; 87159 are unused space: 2.20 %; 85794 are not identified: 2.17 %
# bytes two readers claim: 4160
# code read as data: 863
# known by a reader, never read in a play: 337778
```
The first round printed "3748548 are accounted for: 94.81 %" and counted zeros and $FF as not identified (205244, of them open 177900); the kinds of unused space are new, so the two "not identified" are not the same measure.
The kinds with their bytes: `cfg/assets.d/summary.txt`. `tools/assets_check.py map`: `map: 21610 entries cover $000000-$400000 once; 66 files as a new run writes them; planted (an entry one byte longer): found`.

What "accounted for" does not mean: 39367 bytes are only "data read by the code": we know the routine, not the format. It is a long tail of small tables, the largest `DrawPieces` $B4AEFB (scene) 3573,
`LoadTiles` $BB8CF6 2776, `SetupWaterfalls` $B3DF41 2048, `SetupLitMill` $B3DD20 1472, $808E29 1286, $B294D3 1243; all others below 1100. And 337778 bytes are known from a table but were read in no play
(pictures and blocks of places the plays did not reach).

### Open in the map
- `open`, 79937 bytes. By bank: $FE 11645, $FC 11103, $FD 9515, $FF 9347, $FB 8063, $C0 5946, $F4 4560, $F9 4412, $F2 4030, $FA 3192, $F3 2380, the rest below 1400 each.
  The stretches of 2000 bytes and more: $BBBE27 2521 begins like code that the listing does not have (probably never reached, or a leftover; not disassembled),
  $BBDF6F 2192, $BCE93E 2998, $FDF154 3756 (records of 8 bytes between runs of zeros), $BE9406 2040, $BEA4DE 4568, $FF0AEC 3412 (between the things' kinds and other tables). Nobody looked further.
  Most of the rest are pieces of 20 to 700 bytes between things that are read: probably more of the same that no play reached and no table we follow names (in $FE behind and between lists, in $FC and $FB next to tiles).
- 4160 bytes two readers claim (pictures whose heads overlap in the table's first numbers; sets that share a block's end).
- 863 bytes of code that are also read as data.
- The map of the world, the bosses' own data, the endings: only as far as the recorded tours and scenarios went.
- "The same as DKC2" says where bytes come from, not that nothing reads them: it is said only of bytes no play read.

### French and the third language
The watch has plays in French: the 12 recordings `fr_*` and the menu's `m_french`, `m_frload` (all made with the language byte written, `POKE 0 6D6 01`), and since this round 21 English recordings
(bears, talks, areas, places, bosses 30 to 36) played again with the same line added (`build/assets/french/`, made by hand from `build/lockstep/`; the pads were recorded for the English play, so such a play may
go another way after the first text). Result: all 20 groups of the French texts were unpacked in a play, 20000 of 20000 packed bytes read (before: 14 groups, 15008 bytes); English 21392 of 21392.
The 390 different calls of the unpackers in these plays are compared with tools/unpack.py: 0 differ.
"Language 2": only the start of the game takes a 2 (from the battery memory, $8082DB); the menu cannot make it. Scenario `m_lang2`: 314 of 19614 bytes read, one group. See compression.md.

## The asset files: build/assets/files

`tools/assets_extract.py` writes them; `contents.txt` lists each file with its form and the places (offset+length) its bytes have in the ROM, and ends with a CRC-32 of the list. Every byte of the ROM is in exactly one file,
the code too (`code/bank_XX.bin`): the game reads code as data in places, and without it the round trip could not be the whole ROM.

| form | file | what |
|---|---|---|
| pictures | `sprites/pictures_XXXX.png` + `.json` | the objects' pictures: each picture's tiles begin a new row of 16; the .json has for each its numbers, head bytes, the places of its pieces, row, number of tiles and `colours` ("line n" or "not known"). A new sheet begins after 320 pictures or when a 16th line of colours would be needed |
| packed | `<name>.json` + data | a packed block: the data as tiles (.png), words (.txt) or plain (.bin); the .json keeps the head, the makers' commands and the last bits, so that an unchanged block packs to the ROM's bytes. Changed data is packed by our own packer |
| tiles | `.png` | 8 x 8 tiles, 16 in a row, 4 bits a dot: a dot is 16 × line of colours + value |
| tiles2 | `.png` | the same with 2 bits a dot: 4 × line + value |
| colours | `palettes/XXXXXX.png` | a field for each colour; the PNG's palette is the data |
| sample | `sound/sample_NNN.wav` | 16 bits, 32000 Hz, decoded as the sound chip does; the ROM's bytes (loop point, size, BRR) are in a chunk `brr `, and a file whose sound and chunk do not belong together is refused |
| text | `texts/language_N.txt` | `=== n` begins a group; a line of the file is a line of the game; `\XX` a character by number; the bits behind a group's last character are kept in the `===` line |
| words | `.txt` | 16-bit words, 16 a line: unpacked maps, and raw blocks of a tile set that no play showed as tiles (probably maps of tiles) |
| hex | `.txt` | tables and lists, 16 bytes a line |
| plain | `.bin` | everything else: code, songs and effects of the sound driver, data known only by its reader (`read/<area>.bin`), the not identified and unused (`unknown/bank_XX.bin`) |

Folders: `sprites/`, `tiles/` (the sets of `load_tiles`: set_SS_K), `levels/` (layout_NN_map, _blocks, _terrain, _head; headers; things, scripts), `anims/`, `texts/`, `sound/`, `palettes/`, `packed/` (the 13 blocks named in code, by address), `read/`, `tables/`, `code/`, `cartridge/`, `unknown/`.

### Colours and bits a dot
The ROM does not say which colours a picture has or how deep a block of tiles is: the object's code and the level decide while the game runs. So the plays were watched (`tools/assets_map.py colours`):
every 8th logic frame the probe notes each tile that a layer or a sprite names (by the screen mode's depth for that layer; mode 7 and 8 bits a dot are left out), with the 15 (or 3) colours it takes.
745 plays gave 372578 pairs of tile and colours in 5308 sets of colours. From that (`tools/assets_colours.py`):
- a **picture** gets the set that at least half of its tiles that are not empty were seen with;
- a **tile** of a block gets the set it was seen with most often (colours that fade or flash are many sets; the most frequent wins); the 15 most frequent sets of a file (63 with 2 bits) get a line, tiles of others stay grey;
- a **block** is 2 bits deep if more of its tiles were seen so than with 4; a raw block of a tile set counts as tiles if a tenth of its tiles was seen as such;
- **line 0 is grey and means "colours not known"**: no play showed it. The .json of a picture says so in words.

As printed by `tools/assets_extract.py`:
```
colours, from 745 watched plays: blocks of tiles of 2 bits 39, blocks of tiles of 4 bits 148, pictures whose colours a play showed 2351, pictures with tiles 2906, tiles of 2 bits 5998, tiles of 4 bits 38283, tiles that are not empty 43950, tiles whose colours a play showed 38749
```
So 555 of 2906 pictures and 5201 of 43950 tiles are grey. The way back takes only the lowest 4 (or 2) bits of a dot, so the round trip is as exact as before; the line a dot is shown in and the PNG's colours are
not data of the game and are not guarded by the round trip (a sheet painted in other colours builds the same ROM).

### The checks, as printed
`tools/assets_check.py extract`:
```
  pictures     30 files   1636560 bytes of the ROM   39.02 %
  packed      436 files   1357132 bytes of the ROM   32.36 %
  plain       113 files    658535 bytes of the ROM   15.70 %
  sample      196 files    234368 bytes of the ROM    5.59 %
  tiles        57 files    101888 bytes of the ROM    2.43 %
  text          3 files     60998 bytes of the ROM    1.45 %
  hex          52 files     56185 bytes of the ROM    1.34 %
  tiles2       15 files     38976 bytes of the ROM    0.93 %
  colours      93 files     31316 bytes of the ROM    0.75 %
  words        51 files     18346 bytes of the ROM    0.44 %
  all        1047 files   4194304 bytes
round trip: the ROM made from the files alone has SHA-1 d737e90d91dba8620fd5c2985eb6ff2cda7f23f9: the ROM's
planted: one change in a file of each form (colours, hex, packed, pictures, plain, sample, text, tiles, tiles2, words) and one file taken away: 11 of 11 noticed
assets_check extract: OK
```
3228 pictures of objects in 15 sheets, 218 packed blocks, 196 samples, 60 groups of text in 3 "languages" (the third is probably none), 93 palettes, 21 layouts, 48 songs' data as plain blocks.

`tools/assets_check.py wav`: the samples as the WAV files have them against the runtime's own decoder (`pc/3rd/lakesnes/dsp.c`, its static `dsp_decodeBrr` taken in whole by `tools/assets_brr.c`, block by block):
```
samples: 196 decoded as for the WAV files and by the runtime's decoder, 415168 sound samples; 0 differ
planted: one nibble of a sample changed in a copy of the ROM: found
```
(No sample of the ROM has a shift above 12, where the two decoders are written differently; that case is not compared by this.)

### What the round trip shows and what not
It shows that the files hold the whole ROM, that each form reads back what it wrote, and that a change of a value in a file is not lost. Open:

- Pictures are sheets of their tiles in the ROM's order, not put together as the game draws them (the places of the pieces are in the .json; putting them together is not built).
- The 12 packed pictures (`sprites/packed_*`) are plain bytes: how their rows of tiles lie was not looked at here (docs/world_pictures.md has it).
- Tiles of 8 bits a dot and mode 7 are not told apart: such a block is drawn with 4 bits or left as words.
- Tile maps are words as text, the maps of levels too; not drawn as pictures.
- Songs and effects are plain blocks of the sound driver's own code; 52 of 196 samples are one byte longer than whole BRR blocks, the byte is kept in the chunk.
- A changed packed block or text must fit its place in the ROM (`build` refuses it otherwise); nothing moves data. No editor exists and none is planned.
- The PC program does not read the files; a proposal is with the lead (it waits for the owner of pc/src).
