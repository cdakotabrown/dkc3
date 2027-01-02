# The ROM's data: the map and the asset files

State of 2026-12-25 (second round). Everything here is made from the user's ROM by the tools; nothing extracted is in git (`build/` is ignored). The packed forms: [compression.md](compression.md).
Since 2026-12-31 the PC program makes these files itself from the player's ROM at its first start and plays from them alone: [The first start](#the-first-start-the-program-makes-the-files-itself).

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
- (Done since: the PC program reads these files, and since 2026-12-31 makes them itself: next section.)

## The first start: the program makes the files itself
Part `start`, 2026-12-31. The player gives the program their ROM once. The program writes everything in it as the files above into a folder `assets` with the player's files,
and from then on makes the 4 MiB the game reads from that folder alone: no ROM and no copy of it is kept (`GAME_ASSETS 1` in `pc/src/game_port.h`).

### Which version won, and why (the lead's question: better version wins, hybrid allowed)
A hybrid. Read on both sides: this project's catalogue (above) and ../dkc1's and ../dkc2's first start (`pc/src/assets.c`, `game_assets.c`, docs/assets.md there).
- **The files are this game's own.** The sisters write a folder of checked pieces in which a changed file is "damaged". Here 1045 readable files exist already (pictures with colours from watched plays,
  sounds as WAV, texts, maps as words), with a reader in C and packers whose result is the ROM's bytes, and a changed file is what they are for. Nothing of that is in the sisters' form.
- **The frame is the sisters'.** Their order of events is tested against a killed program, a full disk and a closed folder: write into `assets.new`, every file to the disk, the list last,
  read everything back and compare with the ROM, then rename; `assets_tidy` at the next start. Same names (`assets_there`, `assets_load`, `assets_older`, `assets_install`, `assets_tidy`, `assets_progress`),
  so the shared front end (`sdl_main.c`: get_the_game) runs unchanged. `pc/src/assets_files.c/.h` are ../dkc1's files as they are (taken 2026-12-25 state, on 2026-12-31).
- **What had to be new:** the way ROM -> files in C (`pc/src/assets_write.c`; until now only `tools/assets_extract.py` could do it), and a table that tells it what to write
  (`pc/src/assets_table.h`, made by `tools/asset_files.py` from the same plan `tools/assets_extract.py` uses).

### The table holds places, not contents
`pc/src/assets_table.h` is tracked, so it may hold nothing of the game. For each file: name, form, how it is packed, and the places (offset, length) in the ROM; for the PNG files the line of colours
each run of tiles or pictures is shown in, and **where in the ROM** each line's colours lie. No colour value, no checksum of any file, no bytes.
For that, `tools/assets_colours.py` now keeps only sets of colours whose 15 (or 3) words stand in the ROM in a row; a set that a play mixed or faded has no place and its tiles stay grey.
Cost, as printed by `tools/assets_extract.py` before and after: pictures whose colours a play showed 2351 -> 2299 of 2906, tiles 38749 -> 37537 of 43950; 1047 -> 1045 files.
`tools/asset_files.py --check` says whether the table is what the plan gives today; `only_places()` there refuses a table with anything but names and numbers of the allowed kinds.

### The list: contents.txt, version 2
`dkc3 assets 2`, remarks with `#`, then the lines of version 1 (file, form, places) and for every file a line `= <file> <bytes> <CRC-32>`: what the file was when the program made it.
These sums are in the player's folder only. The reader (`pc/src/assets_read.c`, the former assets.c) takes version 1 (a folder of `tools/assets_extract.py`) as before, without the `=` lines.

### What happens to a file that is not as it was made (this game's rule; the sisters refuse)
| the file | the program |
|---|---|
| missing, cannot be opened | does not start the game: "The file assets/<name> is missing." and asks for the ROM once more, which makes the folder again |
| does not read in its form (no PNG, wrong size, a sound whose chunk does not fit, a word that is none, ...) | the same, "The file assets/<name> is damaged, or was changed in a way the game cannot use: <what>." |
| reads, but is not the file of its `=` line | **is taken as it is.** The program says which files (`assets_changed_text`: the window's notice and its log, the headless program on stderr). This is the way to change a picture or a sound |
| the list itself changed (its CRC) | refused: "The file assets/contents.txt is damaged" |
| no file changed, and the whole is still not the ROM (SHA-1) | refused: "together they are not the game that was in the ROM" (someone changed a file and its `=` line together, or the list is not of this ROM) |
| all unchanged, whole ROM, but the list is not the one this program writes | played, and the folder is written anew in today's forms (`assets_older`) |
The ROM given again while changed files are there changes nothing: they are the player's.

### Wrong files
`game_rom_trouble()` (`pc/src/game_front.c`) reads only the cartridge's own header ($FFC0 name, $FFD9 country, $FFDB version; general documentation of the console): another game, the Japanese edition,
another edition or version, the right game with changed bytes. A copier's header of 512 bytes is taken off. Nothing about other editions' bytes is known or kept: none of them was here to test with,
so their sentences were tested with this ROM's header changed (open: a real ROM of another edition).

### In the headless program
`dkc3_headless --import <rom> <folder>` writes the files; `dkc3_headless <folder> [replay]` plays from them; `--image <folder> <file>` writes the 4 MiB made of them (for the check).

### The checks
`tools/check_start.py [--exe <headless>] [--jobs n] [--short] [part ...]`, after ../dkc1's; each part is a line:
| part | what must hold |
|---|---|
| table | `pc/src/assets_table.h` is what `tools/asset_files.py` makes of today's plan, and holds names and numbers only |
| same | the files `dkc3_headless --import` writes are those of `tools/assets_extract.py`: byte for byte, PNG by dots and colours (the two deflate differently); the list's lines equal |
| image | `--image` of the written folder is the ROM (SHA-1), and the list's places cover every byte exactly once |
| play | with the ROM hidden from the process (`unshare`, every file of baserom/ bound to /dev/null) the program plays from the folder what it plays from the ROM: every fingerprint of every logic frame and the sound chip's log, for levels 58, 41, 84, 7, 113, 26 (seed 1, 3400 frames) and the recordings attract, placesa, areasa, end_cast, m_french, m_save, boss29, each with the original's code (`--parity`) and with the readable C (`--enhanced`, NATIVE=1) |
| spoiled | every file in turn: missing -> refused and named; one bit changed -> refused and named, or taken and named with the image changed only in that file's places |
| together | every file in turn changed together with its `=` line (and the list's own sum): refused by its form, or by the sum of the whole, or the game is whole |
| wrong | ten files that are not the ROM, each with its sentence (size, archive, another game, Japanese name, other country, other version, changed byte...); a copier's header is taken off |
| older | a folder whose list is of version 1 (tools/assets_extract.py): the ROM again, no file called changed, a changed file taken in silence, a missing one named |
| changed | a sheet of pictures with other dots, a sample with other sound: named by the program, the game's own memory the same in every frame, the picture / the sound chip's memory not |

`tools/fuzz_assets.py build`, `run [seconds] [seed]`: files damaged at random (bits, cuts, pieces, numbers made huge or negative, a PNG's parts with their sums right), the reader and writer built with the
address and undefined-behaviour sanitizers. Printed on 2027-01-01 after 15 minutes: "fuzz: 352 rounds, 30 kinds of files: 89 taken, 263 refused, 0 BAD"; with a planted fault in the PNG reader (`PLANT=1`) 2 BAD in 40 rounds.

As printed on 2027-01-01 (the program on the front end's base of 2026-12-31 19:44): "check_start: PASS: 9 of 9 parts" (22 minutes, two processes).
Each part was seen to fail, with faults planted in copies of the program: the table with a place moved, and with an array of numbers added (table); a sample written at twice its loudness (same); a place moved in the built-in table, a colour read with one bit more, the ROM
opened beside the folder, a byte changed in memory (image); one bit of one sample wrong in a play only (play); a changed file not named, the check of a file's sum or of the list's sum taken out (spoiled); the sum of the whole taken
out (together); any file of the right size taken, a copier's header taken off one byte short, countries mixed up (wrong); changed files named but the original's bytes used (changed, spoiled); every file of an old folder called
changed (older). Of 19 faults 18 were found. Not found: a colour with bit 15 set is masked instead of refused; no colour of this ROM has the bit, so nothing reaches that line.

In the window program (`tools/check_window.py`, the front end's; blocks marked `start:`): first_start (wrong files, eight kinds of damage named and repaired by the ROM, a changed file taken, named and kept),
old_copy (new: a folder of a version until 2026-12-25 with its `dkc3.sfc`), first_start_quit, rom_beside_program, not_writable, killed (the program killed at the steps of the import), disk_full.

### Open, found by the first start's checks
- **Not every record of a sheet of pictures is a plain picture.** `sprites/pictures_40C9` holds number $4286 (head 2, 4, 6, 0, 0, 12, 16, 6), whose first three "places" are (1,4), (2,10), (0,0):
  no places. With other dots in that record the game draws 5 sprites fewer from logic frame 1168 of level 58, seed 1 (OamPos $82 is $D0, not $E4; the image differs only inside the
  sheet's places). So the drawing routine reads as something else what the sheet shows as dots. The round trip is exact all the same; what the record really is, and how many there are, is open
  (found by halving the sheet, 2026-12-31; `tools/check_start.py changed` names such sheets and goes on to the next).
