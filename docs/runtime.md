# The runtime: bus, CPU exceptions, transfers, saved states
Area `runtime` (pc/src, tools/recomp.py). Written 2026-12-25 while repairing what `parity` found (docs/parity.md, sections 6, 9, 10).
The reference of every comparison is Mesen2 (tools/src/Mesen2), not a console. Where the two probably differ, this file says so.

## The bus: what a read gets where nothing answers
One byte, `snes.open_bus` (pc/src/snes.h), is "what was last on the bus". It follows Mesen2's `SnesMemoryManager::_openBus`:

| who | sets it |
|---|---|
| a read of the CPU, data or code (`rd8`, `FETCHB`, the interpreter's `fetch_byte`) | yes, except reads of `$4000-$4FFF` in banks `$00-$3F`, `$80-$BF` (the CPU's own registers: "reading from the internal CPU bus does not update the external bus") |
| a write of the CPU | **no** (Mesen2; on the console a write drives the bus, too. Followed: Mesen2) |
| each byte a DMA or HDMA reads or writes, on either bus (`dma_bus_read/write`, `dma_bbus_read/write`) | yes |
| an internal cycle | no |

Who reads it (pc/src/bus.c):
- `bus_read()` at `$3000-$3FFF`, `$5000-$5FFF`, `$6000-$7FFF` of banks without battery memory;
- `cpureg_read()` at every address of `$4000-$4FFF` without a register, `$43xC-$43xE`, and for the bits a register does not have: `$4210` bits 4-6, `$4211` bits 0-6,
  `$4212` bits 1-5, `$4016` bits 2-7, `$4017` bits 5-7;
- `$2000-$2FFF` without a register (`ppu_nothing()`): Mesen2 hands these to its picture chip, which looks at the address through the mask `$210F`: at `$21x4-$21x6` and
  `$21x8-$21xA` **and at the same places of every odd page `$23xx ... $2Fxx`** it answers with the picture chip's own last byte (`snes.ppu1_bus`: last value read from
  `$2134-$2136`, `$2138-$213A`, `$213E`), elsewhere with the bus's byte; and what it answered becomes the bus's byte. The console decodes only `$21xx`, so on it the odd pages
  `$23xx-$2Fxx` give the bus's byte, probably. **Followed: Mesen2**, because every comparison is against it and nothing here can be checked against a console. The game gets
  there only in states it probably cannot make.
- `snes.ppu2_bus` fills the missing bits of `$213B` (second read), `$213C`, `$213D` (second reads), `$213F`.
- a DMA or HDMA whose source is `$21xx`, `$420B`, `$420C`, `$43xx` or a place where nothing answers reads the bus's byte.

**When a DMA begins, the bus holds the opcode behind the instruction that wrote `$420B`**: the transfer begins one CPU cycle after that write's instruction has ended, and that
cycle is the next opcode's fetch. In parity mode this happens by itself (timing.c). Without the console's timing a DMA runs inside of the write; there bus.c takes the byte from
`snes.next_op`, which the translated code sets before every instruction that writes memory (`NEXT_OP`, tools/recomp.py).
**Readable C** that starts a DMA whose source can be a place where nothing answers has to say it: `snes.next_op = code_byte(<address of the instruction behind the write to $420B>);`
before `reg8(0x420B, ...)`. Real case: scene's send_waterfall_column `$B38609`, level 125 (source `$B32FF6`).
C that reads memory where nothing answers (`mem8`) gets `snes.open_bus` as it stands; the original gets the last byte its instruction fetched or read. C cannot know that byte
except by setting `snes.open_bus` itself first.

What was measured: docs/parity.md section 9 (a). The three places of the picture pointer `$04:2CC9`:
`lda [$28],y` reads the pointer's bank byte; an HDMA byte or the memory refresh between pointer and data does not matter by itself, only what was on the bus last; the sprite upload from
`$04:2CE9` gets 27 times the opcode behind `sty $420B`, and from `$04:2D04` on (an odd page, low digit 4) the picture chip's own byte, `$00`, which then is the bus's byte, too:
these were the 229 bytes of VRAM that parity's trial had left.

**Checked where the game never goes** (2026-12-31): `tools/check_bus.py`, from ../dkc1, runs 65816 code of our own in Mesen2 and in the program: reads where nothing answers, DMA and HDMA over the
console's registers, and 160 looks a frame at the beam's place ($2137, $213C, $213D; this part is new here). First run: the beam's place was one dot too high behind clock 1292 of a line (dots 323 and 327 are 6 clocks
long); repaired in pc/src/bus.c. No instruction decoded in this game reads $2137, $213C or $213D, so no earlier comparison is touched by it. Now: each of the four parts "check_bus: 1 of 1 parts pass".
Planted faults: $420C open to a DMA, $213E not kept as the chip's last byte, the dots behind 327 one too high: all three found.

## Registers, as far as this repair touched them
- `$43x0-$43xB` are `$FF` at power-on (Mesen2, console). `$43xF` is `$43xB` again; `$43xC-$43xE` are nothing.
- `$4201` is kept (`snes.wrio`, `$FF` at power-on) and read back at `$4213`. The game writes `$4201` = `$FF` in reset_registers ($8081FB) and never reads `$4213`. Bit 7 does not gate the latch of `$2137` here: not modelled.
- `$421C-$421F` (pads 3, 4) read 0.
- HDMA keeps its state **in the registers**, as the console and Mesen2: `$43x8/9` the place in the table, `$43xA` the line counter, `$43x5/6` the indirect address; a write to them
  in the middle of a frame counts at once. Bit 7 of `$43x0` turns an HDMA's direction round, as for a DMA. Beside the registers only `hdma_done` and `hdma_do`.
- A transfer between the work RAM and its own port `$2180` reads nothing; into the RAM it writes `$FF`, into the port nothing (`dma_wram_port()`, Mesen2 `CopyDmaByte`).

## brk and cop
tools/recomp.py translates both as the CPU does them (`op_soft_interrupt()`, pc/src/bus.c): the two bytes are fetched, K, the address behind them and P are pushed (emulation mode:
no K, P with bit 5), I set, D cleared, K = 0, on through `$00FFE6` (brk) or `$00FFE4` (cop); emulation mode `$00FFFE`, `$00FFF4`. This ROM's vectors point to `$5003` and `$2045`,
where nothing answers: what runs from there is whatever the bus holds (`$50 $50`: `bvc +$50`, and so on), through registers, RAM and ROM. The interpreter therefore
fetches each code byte in its own cycle, at the speed of the memory it lies in (`code_speed_at()`), and the byte gets onto the bus by the rule above.
- Outside parity mode a line goes to stderr each time (at most 20): `brk executed at $B3A741 (...): the game goes on through its vector, as the console does`. With readable C in
  place it is the sign of a fault. Inside a comparison of native.c (`cpu_fail_hook`) the call ends there, as before ("brk executed").
- `stp` still stops the program (`cpu_fail`): in Mesen2 the CPU stands still for good; not needed so far.

Three more things had to be right before program and Mesen2 stayed together through the rubbish (scenario par_anim11:37; found by traces of every instruction on both sides):
1. **The second cycle of an instruction without operand** (`inx`, `asl a`, `clc`, `tax`, ...: the list `IDLE_OR_READ` in tools/recomp.py) is a read of the next opcode when an
   interrupt will be taken behind it, at the speed of that memory (Mesen2 `IdleOrRead`); otherwise 6 clocks. With fast ROM both are 6 clocks; the game, gone astray, had
   written `$420D` = `$F0` (slow ROM) and the NMI came 2 clocks late. `IOR` in pc/src/snes.h.
2. **A handler's first instruction runs before the next interrupt** (`interrupt_entered`, timing.c). The game had the timer IRQ on with a handler of `sei`, `rti`.
3. The HDMA state in the registers, and the registers' power-on values (above).
4. Code that runs in `$43xx` (it did: `$00:4376`) is fetched from the CPU's own registers, and such a fetch does not get onto the bus (the rule above), so an operand
   read from a place without register behind it gets the byte from before.

## Saved states
A state is taken only at a checkpoint: the game stands in a `wai` at a frame's end (or at reset). No DMA runs there and no instruction is half done.
What a state holds, in the order of the file (the table `fields` in pc/src/savestate.c, version 4):
- the CPU's registers and flags;
- the clocks and what is due: `mclk`, `next_event`, `frame_target`, `beam_event`, `irq_at`, `fastrom`, the mosaic counter, the kind of the next event; NMI and IRQ lines and their
  delays, the pending HDMA;
- both banks of work RAM, VRAM, colours, sprites, **the battery memory**, the picture chip's registers and latches (addresses, mode 7, the latched beam position, scroll latches);
- `snes.hdma_done`, `snes.hdma_do` (the rest of the HDMA state is in `$43xx`, see above), the CPU's own registers ($4200, $420C, $420D, multiplier, divider), `$4300-$437F`, the pads;
- new in version 3: `snes.open_bus`, `snes.ppu1_bus`, `snes.ppu2_bus`, `snes.next_op`, `snes.wrio`. Before, the bus's byte for a DMA was a variable of bus.c outside of every
  state (`dma_last`): scene saw the comparison of level 125 differ by it. All five lie in `Snes`, which native.c keeps and puts back whole (`keep()`, `put()`), and rewind.c
  uses `state_save`;
- the line counters, the pad-reading window, the NMI and IRQ flags, `$4207-$420A`, the frame's number;
- new in version 4: `apu_sync_due` (timing.c: the sound CPU's second catch-up at line 225 is still to come);
- behind them the sound CPU between two instructions (the chip's part has a new layout since version 4), its cycle count and the port writes still on their way.

**States of version 3 load**: `from_version_3` rewrites one as version 4 (every field as it is, the chip's part by `dsp_loadOldState`), then it is checked like any other. Tested with 21 states saved by the
program of before (three plays, 7 moments each): "0 of n pictures differ" up to frame 3300, and there all 200122 bytes of the machine (everything but the sound CPU's part) are the same. States of version 2 are refused.

Not in a state, and why that is right as far as looked at: `product_read` (bus.c: the moment of the last read of `$4217`; counts for one CPU cycle), `dma_active`, `dma_clocks`
(timing.c: 0 outside a DMA), `in_hdma`, `hdma_cost` (ppu.c: inside one line), `cycle_locked` (set anew by each cycle), `interrupt_entered` and its two companions (timing.c: count
for the 40 clocks behind an interrupt's entry, and only at the handler's address).

**The battery memory is in the file but not loaded** when the player loads a slot (`state_load_keep_battery`, pc/src/ui_states.c): a state must not bring old saved games
back. So the game goes on exactly as after the saving only as long as it does not read battery memory that was written since. This game does: `tools/check_window.py states_play`,
seed 1, level 3, "saved at 1200: memory: frame 1506 differs". Found by `DKC3_DUMP=1506:<file>` in both runs: "mclk[0]: 201697E6, 201872A6", the first field that differs; all
memory was still equal, the game had needed 121536 clocks less for the 54 frames without logic before (1452-1505, a change of mode `$8045` to `$9586`). The saving run had
started with an empty battery memory and wrote it at frames 80 and 1800 ("battery: written"); the loading run began with the file of frame 1800. With the battery memory of the
saving run's frame 1200 in place the loading run is the same in every frame. What the game reads there was not looked up (probably the saved games' sums, docs/menu.md).
**So no part of the machine is missing in a state.** For tests there is `DKC3_STATE_BATTERY=1`: a slot is loaded with its own battery memory.
With it in the environment of the loading runs (a private copy of the test, one line changed): "ok states_play 72.3 s 6619 frames of logic", memory, pictures and sound.

## The sound chip against Mesen2 (area `apu`, 2026-12-25)
**In the tree since 2026-12-25, the merged version of the three projects** (the MERGED line of ../dakotas-picks/docs/dkc-board.md; docs/DECISIONS.md 6): the chip is ../dkc2's rewrite
(pc/3rd/lakesnes; its README.md says what was changed and where the knowledge of the timing comes from), the moment of catching up at line 225 and the rule of comparing are ../dkc1's.
With it the sound CPU's memory, all 128 registers of the chip and the echo buffer are what Mesen2 has in every video frame looked at.

**How it is compared:** `tools/pclockstep.py --apu N`, every N video frames, when line 225 begins. Mesen2 has then just caught its sound CPU up to the clock of that line's start, and so has the program
(`apu_sync_line`, pc/src/apu_glue.c); it is the one moment of a frame at which both stand at the same clock without the game having touched a port. A difference, a missing sample or no sample is a FAIL.
A second catch-up when the instruction of that moment is over (`unit_end`, `apu_sync_due`, pc/src/timing.c) decides only where the sound CPU stands in a saved state.

Seed 1, `--frames 2400 --apu 1` (tours, bosses and steps run to their own end), a private build with the same code as the tree's; every sample identical in all four columns, beam and logic identical:

| run | samples | what it is |
|---|---|---|
| attract | 2399 | title and demonstrations |
| m_save | 4482 | title, menu, new game, cave, saving, map |
| m_music | 3448 | the music test |
| areasa | 7434 | tour of the map |
| level:40 | 2399 | a level |
| level:39 | 2399 | a level with water |
| level:84 | 2399 | a bonus room with water |
| level:100 | 2399 | a bonus room |
| boss29 | 9499 | a boss |
| end_cast | 39999 | the ending with the cast |

"6 of 6", "3 of 3", "1 of 1 runs identical". Two planted faults (a rate counter with 30721 states; key-on read on the other sample): "0 of 10 runs identical" each.
Constructed cases in attract, the same writes on both sides (`APU_POKE`, pc/src/main.c): sample blocks with shift 13; the echo filter's last tap with -32768 in the buffer; the sound program writing to ENVX and OUTX;
noise with pitch modulation; the GAIN modes. Each "1 of 1 runs identical", and each changes the program's samples against the run without the writes.
After the installation, the tree's own build: attract, boss29, level:125 with `--apu 1` "3 of 3 runs identical" (2399, 9499, 2399 samples); without `--apu` level:1, level:58, areasa, m_save "4 of 4 runs identical".

**The game's part:** `GAME_APU_EFFECT_FLAGS` = $01E0. DKC3's sound program is DKC2's: in sound memory at frame 1500 of attract `$0660-$12FF` are the same bytes in both games, with the same 12 places that
touch `$01E0 + voice`, and in play 19 of 20 effects looked at in level 40 and 2 of 3 in attract had set the flag of their voice within three frames (the one left over in each is a word of the upload at frame 1295, no effect).
Only separate volumes for tune and effects need it, and the front end has none yet.

What was wrong before, with LakeSnes's chip (`APU_DUMP` on both sides):
- **The echo buffer.** In attract, seed 1, looked at in every video frame, the first difference is in frame 326: `$FB00-$FB03` (the buffer has only these 4 bytes then, EDL = 0) held `96 FB 96 FB`, ours `02 FC 02 FC`.
  Several causes, all in LakeSnes's chip:
  1. Its counter for envelopes and noise has 30721 states instead of 30720, so an envelope's steps come one sample later with every round. First echo value that is wrong by it: sample 173314 since
     power-on, -356 in the repaired chip, -354 in ours (voice 0's envelope 640 against 608). With only this put right 3588 of the last 85823 samples of that run still differ, the first at 199163:
  2. a note is keyed on two samples too early there (voice 2);
  3. LakeSnes works out a whole sample at one instant every 32 cycles of the sound CPU; the chip spreads it over them, so what has been written when somebody looks differs.
- **boss29's register at video frame 4320 was `$7C` (ENDX): `$80` in Mesen2, `$88` here**, voice 3's bit "the sample has ended". It is cause 3: the frame's start falls on sound CPU cycle 73696386; ours had set the
  bit at 73696384, the repaired chip sets it at 73696395. Beside it ENVX and OUTX of some voices differ, which the tool left out then because they change with every sample.
- **How far the sound CPU is when it is looked at.** Mesen2 lets it catch up at the start of line 225 and once more when its CPU is done with the instruction it was in; pc/src/timing.c did only the first.
  The game cannot tell. With the new chip alone, looked at at line 0, frames 449 and 469 of attract's first 2400 still differed in the echo buffer.

Not compared: other seeds than 1; the finished sound samples with Mesen2's; Mesen2 with a console. Measurements of both sisters' chips on this ROM: build/handoff/soundchip_dkc3.md (not in git).

## The jump into a level (LEVEL, DKC3_LEVEL)
pc/src/main.c, pc/src/sdl_main.c and tools/lua/random_input.lua must do the same. Rooms have no song of their own (the music byte of the records of levels 26-28 is 0) and keep
the one that plays, `$08`. Entered from the map they have the map's song $25, which has one tune and no table of tunes. Measured (replays in parity mode, `DUMP_AT`, `APU_DUMP`;
build/scratch/runtime/song2.py):

| way | `$08` | sound memory $1312 |
|---|---|---|
| straight from the map into level 27 or 77 (the old jump) | $25 | `00 13 1f 02 15 37 ...`: one address, then channel data; a second tune would be at $3715 |
| level 53 itself | $06 | `00 13 1e 13 30 13 42 13 54 13 66 13 a6 13 2c 14`: a table |
| level 27 by way of 53 (now) | $06 | the same table |
| level 77 by way of 41 (now) | $0E | `00 13 1e 13 30 13 42 13 54 13 66 13 8a 13 0d 14` |

**Levels 26-28 have the same cause as level 77**: a tune asked of a song that does not have it, the sound CPU leaves its driver, the next upload waits at `$B28485`.
- Kind 2 (80-160): by way of level 41, as before.
- Kind 6 (26-28): by way of the level that leads there. The exits of the levels' records say which: the fifth exit of levels 53, 54, 55 is 26, 27, 28; so the room + 27, song 6,
  what the game's own way has loaded. `$04E6` (the level to come back to) is not set, as for kind 2: the room is left to level 0.
- Kind 5 (77, the sideshow): by way of level 41. This is **not** a state the game makes: its own way is the booths' screen, which loads song 9, and no level does. Tunes 1 to 3
  exist in song $0E, so nothing stands still, but they are other tunes. The game's way is TOUR s2 (things' th_tent0 to th_tent2).
The window program had no way for rooms at all and has the same now.

## A scenario's POKE and readable C
`POKE <video frame> ...` of a replay is applied from that video frame on. With readable C in place a video frame is no moment of the game: C takes no console time, a load ends
sooner, and the same frame comes at another place of the play. th_bird (`POKES 1C71=50`, from frame 2650): tools/playcheck.py "FAIL ... first difference at logic frame 2480",
tools/culprit.py "reset_registers". Traces of both plays (program built with -DPC_TRACE, `NATIVE_ONLY=reset_registers`): the first instruction with another result is
`lda $1C71` at $B2DD3C in logic frame 2472, $8040 without the C and $8050 with it: the poke had come earlier in the play. **reset_registers' C is right.**
Repair: `RPOKE <pad reads> <address> <value>` in a replay counts the pads' reads that the game meant, which are the same in both plays. With `JOY_LOG` the program writes
`<JOY_LOG>.pokes` ("number of the POKE, reads" when it is first applied); tools/pads.py has to turn POKE into RPOKE with it (a private copy that does:
build/scratch/runtime/ptools/pads.py). With that copy: the original's code plays the new replay with the same fingerprints as the old one (pads.py's own check), and with
everybody's C and NATIVE_POISON=1 all 524 fingerprints are equal.

## The asset files in place of the ROM
`dkc3_headless [--parity|--enhanced] <folder> [replay]` and `dkc3 <folder>`: if the first name is a directory, it is taken for the folder that tools/assets_extract.py
writes (docs/assets.md), and the 4 MiB the game reads as its cartridge are made from its files alone: `assets_load()` in pc/src/assets.c (contents.txt, the forms plain, hex,
words, tiles, tiles2, colours, sample, pictures, text, and the JSON reader), pc/src/assets_pack.c (packed blocks, maps of tiles and texts: tools/pack.py in C),
pc/src/assets_png.c (PNG and its zlib stream; the unpacking is ../dkc2's, same author). It is tools/assets_forms.py `build()` in C, with the same refusals:
- every byte comes from the file that contents.txt names for it, in that file's form: a changed picture, text, table, sample or colour is what the game gets;
- a packed block whose data is unchanged is packed by the ROM's own commands (its .json) and gives the ROM's bytes; changed data is packed by our own packer, which chooses
  as tools/pack.py does, so both give the same bytes; a block or a group of text that no longer fits its place is refused (nothing moves data);
- a file that is missing, cut off or malformed ends the program with a sentence that names it ("asset files: sound/sample_003.wav: the sound and the chunk `brr ` do not
  belong together"). Nothing is replaced by something else, and the image is taken only when every byte of it is covered.
The code is in the folder, too (`code/bank_XX.bin`), because the game reads code as data; the program still runs its translated code, so changed code bytes are data to
the game and nothing more. The window program does not check a sum for a folder (changed files are what it is for) and does not keep a copy as the player's ROM.
`ROM_OUT=<file>` makes the headless program write the 4 MiB it would play with and end (for the check; the file must lie in an ignored folder).
No byte of the game is in these sources: the two addresses of the text trees' tables are.

`tools/check_assets_load.py --exe <headless program>` (2026-12-25):
```
ok   the image from 813 files: SHA-1 d737e90d91dba8620fd5c2985eb6ff2cda7f23f9, the ROM's is d737e90d91dba8620fd5c2985eb6ff2cda7f23f9
```
then one changed file of each form (plain, hex, words, tiles, tiles2, colours, sample, two texts, a dot and a head byte of pictures, two packed blocks of each of the five
kinds): each "ok ... all in the file's places; the image is build()'s", but one map of tiles, where both refuse alike ("the block has 779 bytes packed, its place holds
777": a map is packed tightly, our packer needs two bytes more); then 16 refusals (a file and a sheet taken away, wrong numbers, a PNG cut off or with a changed byte, a
colour too many, a sample whose sound was changed without its chunk, a character without a code, a group's line without its bits, a group taken away, a number that is no
byte, a .json cut off, contents.txt changed): each refused by the program with the file's name and by build(). Last line: "check_assets_load: OK".
`tools/pclockstep.py` with the folder in place of the ROM (a wrapper as `--exe`): level:1, level:58, areasa, m_save, two_team:40, bear3sale: "6 of 6 runs identical",
the same fingerprints and beam as with the ROM. The window program from the folder and from the ROM (level 40, seed 1, 1155 frames): the same lines of memory,
picture and logic.
Not tested: a play with a changed file (only that the image has the change); the window program's start screen with a folder; Windows.

## Comparisons of native C (pc/src/native.c): two repairs
- **A word behind the array.** An invented word could be written at the last byte of memory or of a mirror of the battery memory; its second byte went into what follows in
  `Snes`, and the ROM was then read one byte off (menu: "S7FF:ED(00)"). `word_cell()` now hands out the pointer for every word that is written (plant_compared, input()
  for add_to, the odd values) and gives none there.
- **The pads in a compared call.** The replay gives one value for each read of `$4218`; in a compared call no run took one, so the routine never saw a new button there
  and the replay fell behind. Now the original's run of the real call takes the values (`native_pad_read()`), and the C's run and the runs with invented values get the
  same ones again, read for read; the original's accidental reads beside a product take none, as before. The winner's screen of m_winner now lasts 330 calls with every
  setting. menu's planted fault `winpad` (Start no longer leaves): found whenever the call with the new button is compared. A quarter of the calls is left alone on purpose
  (so that routines called from there are met themselves), by chance: ccheck's settings found it with NATIVE_SEED 2, 3, 4, 6 and not with 1 and 5. `NATIVE_EVERY=1`
  leaves none alone: found with seeds 1 and 5 ("checked 330 ... fails 2").
  Through the tool, `NATIVE_EVERY=1 tools/ccheck.py winner_frame --replays m_winner` with the fault: "0 PASS ... 1 FAIL ... 1155 comparisons; 33 of 59 instructions run";
  without the switch "1 PASS ... 1039 comparisons" (the chance above); the right C: "1 PASS" both ways. tools/ccheck.py should set it for `--replays` (parity's tool).
- Whole plays after both: the 33 m_* replays, "32 of 33 plays identical, 13647 fingerprints, 2156496 calls of C, 0 places where the game itself breaks an ASSUME"; the one is
  m_lang2 (next section). `tools/ccheck.py menu_save --replays m_timest`: "10 PASS, 15 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 2 NODATA of 27 routines".

## m_lang2: a game that runs bytes which are no code
Language 2 (the menu cannot choose it) makes the game run through data. With pc/src of 2026-12-25 the scenario is identical in parity mode: "m_lang2 seed 1: OK 1305 logic
frames identical (43 of all memory) | beam identical". The FAIL at logic frame 1194 came from `build/pc/dkc3_headless` of 01:29, whose sources (build/pc/s/pc/src) do not have
the repairs of "The bus" and "brk and cop" above yet; which of them it was, was not separated (probably the read where nothing answers: the game reads its text from there).
Outside parity mode the same play cannot follow the console: where the stray run ends depends on the clock at which the NMI cuts the overlong frame, and that mode has no such
clock. The program then never ended a frame of logic again and ran for ever. Now a replay ends after 36000 video frames without one (main.c, frontend_vblank), exit 3:
"no frame of logic since video frame 1302 (now 37303, logic frame 1193): the game runs astray or stands still; the run ends here". So m_lang2 is a scenario for lockstep
only; in tools/playcheck.py it is a FAIL of the kind "the original's code alone", with or without readable C.

## The window program
pc/src/sdl_main.c (start-up, picture, sound, pace, battery memory, checkpoints), ui_menu.c (menu and start screen), ui_input.c (keys and controllers), settings.c, ui_states.c
(slots), rewind.c, ui_files.c (the player's folder, the ROM's sum), ui_draw.c, ui_font.c. Built by `make window`; checked without a display by tools/check_window.py.
- The game: the first name on the command line, a ROM or a folder of asset files; else the copy `dkc3.sfc` in the player's folder; else a ROM beside the program; else the start
  screen asks for it (USA, version 1.0, SHA-1 d737e90d...). A ROM is copied into the player's folder once; a folder of asset files is not.
- A controller that SDL does not know is named in a line on the screen; a file `gamecontrollerdb.txt` beside the program or in the player's folder (SDL's format) makes it known
  (ui_input.c, line 46).
- States: "Saved states" above. Switches for tests: `DKC3_ACTIONS` (a script of ticks and actions), `DKC3_LOG`, `DKC3_TRACE` (CHECK, PICTURE, SOUND, LOGIC lines for each
  frame), `DKC3_FAST`, `DKC3_RANDOM`, `DKC3_LEVEL`, `DKC3_DUMP`, `DKC3_STATE_BATTERY`, `DKC3_FOLDER`, `DKC3_NO_DIALOG`, `DKC3_SOUND_CLOCK`.
- A dropped folder without `contents.txt` gets the sentence of a file that is no ROM ("... cannot be read: it is a folder, and not one of asset files").
- `tools/check_window.py` on the build of 2026-12-25 08:04, without a display: 30 ok and first_start FAILED on the sentence above before it was worded so; first_start alone
  afterwards: "check_window: all passed". The other 30 were not run again after that change (sdl_main.c only).
- Never tried by a person. No Enhanced feature is built: the user chooses from a list first.

## What the game asks of the picture chip
`VIDEO_STATS=<file>` (pc/src/video_stats.c) writes at the end of a run which values each register had on how many lines, what HDMA and the CPU wrote while a line was drawn,
and how often more than 32 sprites or 34 tiles lay on a line (`over32`, `over34`: each line of each frame once; until 2026-12-25 the same line overflowing in frames that
followed each other was counted once). tools/video_stats.py adds that up over levels. **The tables it would give were never made for this game: open.**
What was compared of the picture: the beam position of every logic frame in lockstep (above), and pictures by `tools/pclockstep.py --shots`, not run in this work.

## What was run (2026-12-25)
`tools/pclockstep.py --scenario ... --exe <program>`, seed 1. Before: the unchanged program. After: the build of the tree with tools/recomp.py installed.

| run | before | after |
|---|---|---|
| level:1, level:40, level:58, level:100 | OK 3476, 3387, 3146, 3178 logic frames identical, beam identical | the same |
| areasa, end_cast, m_save, two_team:40 | OK 4685, 25194, 3411, 6350, beam identical | the same |
| bear3sale, attract, level:125 | not run before | OK 3704, 3274, 3151, beam identical |
| par_anim3b:37 | "FAIL first difference at logic frame 6249: low WRAM, beam differs in 53" | "OK 6577 logic frames identical (219 of all memory), beam identical" |
| par_anim11:37 | "FAIL the original's log ends at video frame 6100, the program has 5472 logic frames until frame 14000" | "HANG 5473 logic frames identical, then ... no logic frame in the original from video frame 6101 to the end at 14000, and none in the program" |
| tkuold (Mesen's kept log; the scenario's text is lost, so Mesen cannot be asked again) | "FAIL first difference at logic frame 8040" | "FAIL first difference at logic frame 8250" of 8272: open |
| par_sidehang (with the changed copy of random_input.lua) | "HANG 3244 logic frames identical" (docs/parity.md) | "OK 4403 logic frames identical (146 of all memory), beam identical" |
| level:26, 27, 28, 77 (the same copy) | | OK 3312, 3311, 3304, 3301, beam identical |
| th_bird | | OK 5245 logic frames identical, beam identical |
| the four levels with `--apu 60` | | sound CPU, 66 samples: registers 66, RAM that was never echo buffer 66, RAM without the present echo buffer 36/37/45/55, echo buffer 50/29/26/26 identical |

par_anim11: both sides run the same 5473 logic frames and then never reach a frame's end again; the tool compares nothing behind that. The traces of both sides
(build/scratch/runtime, `mtrace.py`, `cmp4.py`) were equal instruction for instruction, with registers and beam, as far as they were taken (video frames 6086-6101).

## Not tested, not modelled
- `mvn`/`mvp`: which byte is on the bus between the moves. `stp`. `$2137` gated by `$4201` bit 7.
- `IOR`: Mesen2 also looks at the IRQ of the cycle before (`PrevIrqSource`); here the line as it stands.
- The 40 clocks of `interrupt_entered` are a bound, not Mesen2's rule (one instruction).
- CPU writes do not get onto the bus (Mesen2); a console would differ.
- The new translated code with the old headers (COMPAT macros in the generated files) was compiled, not run.
- Readable C that reads or sends from where nothing answers: no area's comparison was rerun except scene_upload in level 125 and the kernel.
