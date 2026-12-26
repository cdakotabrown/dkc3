# Scenery: a level's frame, layers, HDMA, colours: $B38000-$B3FBFF
C: `c/scene_upload.c` (what is sent in the vertical blank), `scene_hdma.c` (tables and channels at the start), `scene_setup.c` (loading), `scene_water.c`, `scene_logic.c`, `scene_frames.c` (the frame itself and the 37 logic programs), `scene_boss.c` (what is worked out each frame);
`c/scene.h` for others. This area decides how a level looks: how fast each layer goes by, how water bends the picture, light and weather, blocks that change, and the scenery of the bosses.
"probably" = a guess from the code; the meaning of a kind of level is mostly guessed from its pictures' behaviour, not looked at on the screen.

## Four numbers make a kind of level
| number | from | table | runs |
|---|---|---|---|
| setup `$0761` | level's shared header | $B38012, 25 | once: pictures, registers, palette, what is drawn into the layers |
| HDMA `$0763` | same | $B38044, 25 | once: tables from $7EA15A on, the channels, `DmaAndHdma` $04E4, the vblank's budget `$80` |
| upload `$56` | same | $B380AC, 36 | each frame, first thing, in the vertical blank |
| logic `$58` | same | $B3A62E, 37 | each frame, after it |

In all levels setup and HDMA number are the same number ("s" in the table below). Upload and logic number are the same, too, but for level 19: logic program 24 ($B3D820), the last of its table, which has 37 entries.

## Which level uses which program
Numbers hexadecimal for programs, decimal for levels.

| program | s | levels | upload | logic | what it is (probably) | done besides the ordinary frame |
|---|---|---|---|---|---|---|
| 00 | 00 | 19 | $B3810B | $B3D820 (24) | dark room | no input in it; $B3A678 (logic 00) is used by no level, but it runs when a number that is no level is loaded (1-7, 23-25, 78, 79: kind 0; probably the header is not read then and `$58` keeps its 0) |
| 01 | 01 | 37-39 80 81 84 85 104 105 | $B3813E | $B3A6C1 | pier on a lake | `ripple_lake`, `watch_surface`, `change_block` |
| 02 | 00 | 68 70 | $B383F8 | $B3AC96 | brown woods | `change_block` |
| 03 | - | none | $B38EF6 | $B3B226 | coral reef | |
| 04 | 00 | 65 66 74 76 | $B384B5 | $B3B2E8 | white cliffs | `change_block` |
| 05 | 00 | 71-73 140 141 146 147 158-160 | $B382EC | $B3B340 | red factory | `run_belts`, `change_block` |
| 06 | 00 | 59-61 110 111 116 117 126 127 | $B38351 | $B3B402 | dark pipes | `run_pipes` |
| 07 | 00; 0D: 0 40 41 | 82 83 88 89 9 13; 0 40 41 | $B39359 | $B3B555 | mill | `open_door`, `fade_mill` (setup 0D) |
| 08 | 09 | 50-52 92 93 98 99 144 145 20 | $B3939E | $B3B934 | river bank at night | `ripple_river`, `watch_surface`, light with a round window |
| 09 | 00; 14 | 75 130 131 137 142 143 155-157; with water 26-28 69 136 | $B383F8 | $B3ACC2 | woods | `bend_woods`, `watch_surface`, `change_block` |
| 0A | 06 | 43-45 86 87 122 123 128 129 10 12 21 | $B39BA5 | $B3BC48 | snow | `find_weather`, `run_snow` |
| 0B | 02; 07 | 46 114 115; 47-49 90 91 96 97 150-152 | $B38259 | $B3BF82 | tree houses | `run_tree_house`, `open_tree` |
| 0C | - | none | $B39781 | $B3C281 | like 1A without its water | |
| 0D | 0E | 56 | $B3858F | $B3C3BF | waterfalls | `run_waterfall` |
| 0E | 03 | 77 | $B397A2 | $B3C48B | the throwing game's booth | $B6804B |
| 0F | - | none | $B397A2 | $B3C48B | the same | |
| 10 | 04 | 30 | $B39816 | $B3C4B4 | boss in a hanging garden | `bend_stem` |
| 11 | 05 | 42 94 95 | $B39863 | $B3C639 | mill with lamps that swing | `choose_lamp`, `swing_lamp`, `open_door` |
| 12 | 08 | 33 | $B39E6A | $B3CB21 | boss with snowballs | |
| 13 | 0A | 29 | $B39EB1 | $B3D174 | boss in a mill | `spot_on_boss`, `open_door` |
| 14 | 0B | 34 | $B39F19 | $B3D1A4 | boss of the reef | `draw_reef_boss` |
| 15 | 00 | 64 112 113 | $B39781 | $B3C396 | plain | |
| 16 | 0C | 53 54 100 101 108 109 8 | $B38EF6 | $B3B253 | coral reef | |
| 17 | 0E | 57 58 102 103 106 107 124 125 | $B3858F | $B3C3EB | waterfalls | `run_waterfall` |
| 18 | 00 | 67 120 121 132 133 138 139 153 154 11 22 | $B384B5 | $B3B314 | blue cliffs | `change_block` |
| 19 | 0F | 63 | $B39637 | $B3C243 | cave, flooded | `ripple_pool`, `watch_surface` |
| 1A | 10 | 62 118 119 | $B39631 | $B3C23E | cave | `ripple_pool`, `watch_surface` |
| 1B | 0E | 31 | $B3853C | $B3C417 | boss at a waterfall | `run_waterfall`, $B6804E |
| 1C | 11 | 35 | $B3A0AD | $B3CB46 | boss in a laboratory | `run_laboratory`, `run_liquid` |
| 1D | 12 | 32 | $B3A237 | $B3CF8B | boss in a factory | `draw_beam`, `run_liquid` |
| 1E | 13 | 55 14 | $B38EFC | $B3B2B4 | dark reef with a fish that shines | `run_reef_light`, `place_spot` |
| 1F | 15; 16 | 15 17; 16 | $B3A3A4 | $B3D552 | room that stands still | no input, no camera |
| 20 | 17 | 18 | $B3A3BD | $B3D571 | the lake without a level | `ripple_lake` |
| 21 | 18 | 36 | $B3A3EC | $B3D5B1 | boss in a castle | `run_castle`, `run_floor` |
| 22 | 13 | 134 135 | $B38EFC | $B3B280 | dark reef | as 1E |
| 23 | 0F | 148 149 | $B39637 | $B3C262 | cave, flooded | as 19 |

## Flow of a level's frame ($B38076, the routine in `$4E`)
1. Upload program. It starts the sprites' DMA, `send_uploads` ($B3D843), the map's new column and row, one palette, then the scroll registers and what HDMA would show half done, then the picture is switched on.
2. If bit 7 of $4212 is no longer set, the vblank's budget begins at 0 again (`$1560`, `$155E`); both are set to 0 in any case.
3. Logic program: input ($808015), things that come into sight, objects, camera ($B7B009), the scenery's own routine, map strips, sprites, fade, pause; ends with `jml $808006`, which waits for the next NMI. An object can end the level from inside of the objects' loop: it jumps to $808003, and the rest of the frame does not happen.
Frozen (`$05AF` bits 12-14, pause and such): $B3A694: only $808021 (fade), and `LeaveLevel` when the picture has gone dark.
All of it is C (`scene_frames.c`): $B38076, the 37 logic programs, $B3A694 and $B3D59E (the end of the lake's view, level 18, which jumps to $808003) are routines that never return (LEAVE, docs/PORT.md); the C's last act is `leave_to()`.

`send_uploads`: queue at $1562, 8 bytes an entry: size, VRAM address, source, bank | $8000; an entry whose last word is not negative ends it. 14 entries fit, and a 15th if a sprite's picture came in two parts.

## Memory that each kind uses for itself
`$15E2 SceneTime`, `$15E4 SceneNow`, `$15E6 SceneWanted`, `$15E8 SceneStart`, `$15EA SceneTask`, `$15EC SceneLine`: set by the level's things (other areas) and read here.

| kind | what they mean |
|---|---|
| lake, woods, cliffs, factory | SceneWanted n = a thing asks for change n of `$B3A7C0` (block number, place, VRAM), one step a frame |
| tree houses | SceneNow 1-5 = a piece of the trunk opens |
| mill | SceneStart which door, SceneTime its steps; $A1BA.. light on or off: `fade_mill` turns 320 bytes of tiles into the other set in 40 pieces that lie scattered |
| night | SceneNow brightness of the light, two frames for each of 10 steps; it flickers before it goes out |
| snow | SceneNow weather 0-5 that is shown, SceneWanted the one of the place ($FF9E08: lists of weather and X by the level's variant $0793), SceneTime step of the change, SceneLine where two weathers meet on the screen |
| dark reef | SceneNow brightness 0-$1F of the fish, SceneWanted it is lit, SceneTime colours are to be sent. Up one step in 2 frames, down one in 9 |
| reef's boss | the mouth: lines between two halves of the picture are pulled apart at MouthY |
| laboratory | SceneNow part of the fight: at 2 and 4 the two big layers change places; SceneTime bytes of a big picture sent so far |
| factory's boss | SceneTime frames the beam still burns |
| castle | SceneWanted 1 posts lit, 2 the beam burns, 4 it comes from the right, 8 something is in it; SceneNow place of the floor's belt, SceneTime its speed |

`BackX $1B77`, `BackY $1B79`: place of the layer that moves by itself (a boss, a light).

## HDMA
Tables from $7EA15A on. Where a table is made anew each frame there are two sets, and `$04E4` or the channel's address says which one is shown (woods, waterfalls, spot light, reef's boss).
Bending water: a ring of 16 values (+0 +1 +2 +1, four lines each) that each entry of the table points into, one further every few frames; so only the pointers change.
The lake's reflection is the picture above the shore upside down, pressed together: the division unit gives how many lines of it stand for one line of water.
Waterfall ($B3EA00, once): the place on each line is a sum of a sum, so it falls ever slower; `run_waterfall` moves all 224 lines by three.
Round window: left and right side per line from a table of circles, cut at the picture's edges (`spot_sides`).
`$52/$54` hold a routine that the NMI calls when it comes while the logic is still running: $B394FF for the night, whose colours go on being shown.

## Tables in ROM
| address | what |
|---|---|
| $B38012, $B38044, $B380AC, $B3A62E | the programs, above |
| $B3A7C0 | changes of blocks: VRAM address, place in the map, rows, block (0 = the big one of 2 * 2) |
| $B399C5 | the sky's colours for the weather, 16 steps |
| $B3DB31 | sizes of the big maps, 10 shapes, width and height |
| $B3DB59 | in which order a map is cut (by row or by column) |
| $B3F23F | colours of the lamps' light, 2 * $2E8 bytes |

## Bugs of the original (kept)
- $B39C49 and the snow's setup: a step of the sky's colours sends 11 bytes, half a colour more than a step has.
- $B78012 (upload queue) counts the carry that its caller happens to have as time taken: the scenery's calls pass their stray carry on.
- $B3DD51 copies the same 512 bytes four times.
- $B3A8E4 `ripple_lake` counts with S as a second accumulator and leaves S - 1 in `$22`. Later things in the frame mostly overwrite it (seen once in attract mode where they do not); C that calls it directly has to make S what it is behind the `jsr`.
- $B38076 asks $4212 for the end of the vertical blank and goes on at the same place either way.
- $B3D257 `place_spot` ends with `rts`, two logic programs call it with `jsl`: a byte stays on the stack. The next frame begins with a new stack, so nothing comes of it.
- $B3DC99: the garden's setup writes one word too many into VRAM.
- $B3EA00 begins its fraction with what `$1B` happens to hold.
- $B3A8E4: every 4th step of the reflection is left out.
- $B3CB76: the liquid's picture goes on even when the last one still waits for its upload.
- $B38609, the waterfall's column for layer 3, in level 125: the map's line for it ($B387AA) is one column too short. With the camera at its right end ($0160) the column that comes in takes the first byte of the pictures ($B387B6, $A9) for a waterfall's number; its "pictures" are at $B32FF6, where nothing answers, and 64 bytes of what the bus still holds go into VRAM. Seen in play with seeds 1 and 4, once each; the other waterfall levels (31, 56, 57, 58, 102, 103, 106, 107, 124; seeds 1, 3, 4) never leave their lines. An ASSUME had said that the pictures are in the ROM; it was wrong (world found it: "ASSUME BROKEN in play", level 125). It now allows the ROM and the place where nothing answers.
  Repaired on 2026-12-25: the C did not say which byte the bus holds when this transfer begins (`snes.next_op`: the opcode behind the write to $420B, $A9), and an invented map line where nothing answers gave
  another byte than `lda ($1E)`. `tools/ccheck.py send_waterfall_column,upload_waterfalls,upload_waterfall_boss --levels 104,125 --fuzz 60`: "2 PASS, 1 FORCED, 0 THIN, 0 WEAK, 0 FAIL" (it was 3 FAIL).
- $B3D5DC: of four uploads only the last one's result is looked at; the budget runs out for all that follow, so that is enough.

## Never used
Programs 03, 0C, 0F (upload and logic), logic 00: no level's header names them. Evidence for the logic program 03 ($B3B226), read from the ROM on 2026-12-24: `LogicProgram` ($58) is written at two places only, $8084B1 (from `$0773`, the 8th byte
of the level's shared header) and $8084C9 (`BeginLevelMode`, reached only through the jump at $808039, which no instruction calls and no run has ever entered). The other `$58` of the listing ($B7E1B4-$B7E259) is the camera's, with D = $0400.
The table at $FD0000 has 512 entries, 161 of them levels (the others point to offset 0); their 46 shared headers hold the logic numbers 01, 02, 04-0B, 0D, 0E, 10-24: never 00, 03, 0C, 0F (00 is what a number without a level leaves, see the table). So logic 03 runs only if something
writes `$58` or `$0773` through a pointer; a search for the addresses cannot see that. Its C (`logic_unused_03`) is therefore compared with invented calls only. $B3D929-$B3D998 and $B3F938 on: left over (probably); $B3D5AE: a `jmp` nothing reaches. $B3D90A: a hook the setup may leave in `$88`/`$8A`; none does.

## Checked by
Levels (one and more for each program): 19 37 68 65 71 59 82 0 40 50 51 20 75 26 43 10 46 47 56 77 30 42 33 29 34 64 53 57 67 63 62 31 35 32 55 14 15 16 18 36 134 148 41 (27 is left out of whole plays: with seed 1 the original's own code
stands still in the sound upload, docs/TODO.md).
Results of 2026-12-25, 00:11, native.c of 21:10 (build/scratch/scene/):
- Real calls: `tools/ccheck.py 'scene_*' --force 0 --fuzz 0 --samples 300 --levels <those>`: "scene_*: 101 PASS, 0 FORCED, 0 THIN, 9 WEAK, 0 FAIL, 64 NODATA of 174 routines; 43 runs, 0 broken; 78191 comparisons; 8022 of 10236 instructions run" (fin14_scene.txt).
- The NODATA are called by C only (the setups, the HDMA makers and their helpers). Asked for alone, round by round (layers.py, 22:42-22:47): "rounds 4; 0 FAIL, 54 PASS, 2 WEAK, 0 FORCED, 0 THIN, 8 NODATA of 64 routines". The eight:
  - level_frozen, logic_room: with pauses (`START_EVERY=150`, levels 1, 19, 31, 50, 63, 14): level_frozen "128 calls, 95 compared", logic_room "590 calls, 451 compared", 0 differences (sc_pause.txt). logic_room runs in "level 1", a number without a level.
  - leave_lake_view: level 18 for 9000 frames: "1 calls, 1 compared, 1 changed something", 0 differences (sc_l18.txt).
  - logic_unused_03, stream_picture, multiply_far, draw_one_part, send_grey: no real call anywhere; invented calls only (sc_rest.txt): stream_picture, multiply_far, send_grey FORCED with 0 differences, draw_one_part and logic_unused_03 THIN (1187 of 1212 and 940 of 1330 invented calls impossible, 0 differences). logic_unused_03 cannot have one, see "Never used".
  - watch_surface alone (levels 37, 50, 26, 63, 62, 148, 69): "1 PASS ...; 3418 comparisons; 27 of 27 instructions run" (sc_surface.txt; seed 2 does not leave the menu in seven of the 14 runs).
- Invented calls of 00:11, `--fuzz 60`, one file at a time, levels 37 71 59 40 50 26 43 47 56 30 33 34 35 36: scene_boss "8 PASS, 2 FORCED, 0 THIN, 1 WEAK, 0 FAIL, 0 NODATA of 11; 95324 comparisons", scene_hdma "12 PASS, 10 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 22; 64560 comparisons",
  scene_logic "9 PASS, 7 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 16; 140765 comparisons" (their C did not change since); the four others had FAILs then and are below.
- The layers with the measuring program (covlays.txt, 00:41): "rounds 5; 0 FAIL, 155 PASS, 11 WEAK, 0 FORCED, 0 THIN, 8 NODATA of 174 routines; broken runs: none" (the same eight as above). `tools/ccov.py show build/scene scene -w` after that: scene_boss 52 of 259 lines never run, scene_frames 32 of 313, scene_hdma 0 of 292, scene_logic 66 of 355, scene_setup 20 of 251, scene_upload 105 of 684, scene_water 0 of 196
  (the levels are played at random for 2500 frames: no boss is fought there, weather and day do not get far).
- First published 2026-12-25 00:38 (`make publish AREA=scene`).
- Planted fault of 00:11: scene_setup setup_waterfalls (one tile less filled) in level 63: "calls 1 checked 1 ... fails 1". The predecessor's plants.sh has those for watch_surface and the others.

### Results of 2026-12-25, 03:45 (this area's C of 03:46, native.c and the others' C as they were published then)
- Real calls: `tools/ccheck.py 'scene_*' --force 0 --fuzz 0 --samples 300 --levels <those> --replays exitpause,leave_tomap,leave_exit1,leave_room,boss29,boss31,sc_leave37,sc_leave71`:
  "scene_*: 103 PASS, 0 FORCED, 0 THIN, 8 WEAK, 0 FAIL, 63 NODATA of 174 routines; 51 runs, 0 broken; 103015 comparisons; 8727 of 10236 instructions run" (re33_scene.txt).
- The layers again: "rounds 5; 0 FAIL, 155 PASS, 11 WEAK, 0 FORCED, 0 THIN, 8 NODATA of 174 routines; broken runs: none" (slay34.txt, 04:13-04:16). The eight: stream_picture, multiply_far, draw_one_part, send_grey, logic_unused_03 (no real call anywhere, as above), and three that the levels played at random do not reach:
  logic_room "878 calls, 434 compared", level_frozen "1197 calls, 906 compared" with pauses (`START_EVERY=150`, levels 1, 19, 31, 50, 63, 14: "2 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 2 routines; 6 runs"), leave_lake_view "1 calls, 1 compared, 1 changed something" in level 18 for 9000 frames; 0 differences.
- Invented calls, `--fuzz 60`, one file at a time, the same 14 levels (fzs_*.txt), for the four files that had FAILs:

| file | last line | differences, and what became of those of 00:11 |
|---|---|---|
| scene_water | 5 PASS, 1 FORCED, 2 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 8; 75878 comparisons | none. bend_woods' 6 were the C's fault: with a line count from $8000 to $807F the first entry of the table is written and the second with it; repaired in sway_below |
| scene_upload | 23 PASS, 16 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 1 NODATA of 41; 490860 comparisons | none. change_weather's 7 were the C's fault: behind SceneTime $C0 the original shifts the negative difference as a word; repaired (the game probably never gets there) |
| scene_setup | 4 PASS, 8 FORCED, 20 THIN, 0 WEAK, 0 FAIL, 5 NODATA of 37; 62870 comparisons | none. set_up_scene: `$0781`, the level's set of pictures, beyond the 68 of the table $FD1B03: ASSUME. run_hook: no setup leaves a hook, ASSUME that there is none. cut_out_map: a map's bank whose lower half is main memory makes the copy read the stack: ASSUME ($7F or the cartridge). place_blocks' 446: the way for a map that is not packed ($B3DB04-$B3DB13) ran in no level; ASSUME |
| scene_frames | 9 PASS, 24 FORCED, 0 THIN, 0 WEAK, 6 FAIL, 0 NODATA of 39; 430098 comparisons | level_frame 51 of 264292, logic_laboratory 45, logic_red_factory 9, logic_mill 3, logic_night 3, logic_waterfalls_56 3 (24 FAIL and 1146 in level_frame at 01:46, before these ASSUMEs). See below |

  What the frames' differences were, and what is left. Found and said with an ASSUME in every frame (`LEVEL_IS_SANE()`, c/scene.h): an object's routine that is none (as c/engine_run.c), a grid of more than 192 squares (`$15FA`), the groups' table outside its place (`$1780`); leave_lake_view: a file number above 2.
  Left, each seen with the invented byte beside it (18 printed in the last run): nine with an object's state (+38) that its type does not have (`$0AD6` = $FFEE, level 35; `$09FA` = $41, level 37; in earlier runs a Kong's $78 of 120, levels 43 and 56), two with the Kong's data outside low memory (`$04FC` = $21: through the data bank $80 that is a register, probably),
  one with a pointer into the stack page (`$7A` = $01EA, level 40; the thrower's `$1BB9` = $0178 in level 33 the run before), and six that were not examined (logic_mill with `$0AAD` and `$1966`, level_frame in level 30 with five bytes, logic_waterfalls_56 with twelve, logic_laboratory with `$08BB-$08BE`).
  A frame runs every object and the camera, mostly as the original's code on both sides; with such a value that code runs what is no code or reads the stack page, and the stack below the frame is not the same on both sides (the C's own calls push nothing). The game cannot have these values (each is written only by the code that owns it, and that code's C asks where it uses them),
  but the frame cannot say so at its head: three such ASSUMEs were tried and were wrong in real calls of the comparison and never in play (c/scene.h). So these FAILs stay, and each new run shows other bytes; only real calls check a frame.
- Whole plays with the C in place (`NATIVE_POISON=1 tools/playcheck.py --only scene --levels <those>`): "44 of 44 plays identical, 18100 fingerprints, 182285 calls of C, 0 places where the game itself breaks an ASSUME" (pl34_plevels.txt); the tours are in [map.md](map.md).
- Published: 2026-12-25 03:58 (`make publish AREA=scene`), all 17 files.

### Level 125's waterfall (2026-12-25, 05:01)
- With everybody's C in place (`NATIVE_POISON=1 tools/playcheck.py --levels 125,124,107,106,103,102,58,57,56,31 --seeds 1`, then 3, then 4): "11 of 11 plays identical, 4900 fingerprints, 815781 calls of C, 0 places where the game itself breaks an ASSUME", "... 811890 calls of C, 0 places ...", "... 823484 calls of C, 0 places ...".
- Real calls, every call compared (`tools/ccheck.py scene_upload --force 0 --fuzz 0 --samples 100000 --levels <those> --seeds 1-4 --frames 3400`; seed 2 does not leave the menu, 10 runs broken):
  "scene_upload: 6 PASS, 0 FORCED, 0 THIN, 0 WEAK, 1 FAIL, 34 NODATA of 41 routines; 40 runs, 10 broken; 111896 comparisons": upload_waterfalls, level 125 seed 4, "VE018:00/0E ... 64 differences": the 64 bytes from where nothing answers.
  That is the comparison's, not the C's: the runtime answers such a read with the last byte of the transfer before (`dma_last`, pc/src/bus.c), and the comparison does not put that byte back before the C runs.
  With a copy of bus.c and native.c that keeps and restores it (build/scratch/scene/dmalast/): "scene_upload: 7 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 34 NODATA of 41 routines; 40 runs, 10 broken; 111896 comparisons".
- Invented calls (`--fuzz 60`, levels 125 124 107 106 103 102 58 57 56 31 37 71 40 50): with that copy "scene_upload: 13 PASS, 25 FORCED, 2 THIN, 0 WEAK, 0 FAIL, 1 NODATA of 41 routines; 14 runs, 0 broken; 604014 comparisons";
  with the published runtime "11 PASS, 25 FORCED, 2 THIN, 0 WEAK, 2 FAIL, 1 NODATA" (upload_waterfalls 223, upload_waterfall_boss 3: the same byte).

### Results of 2026-12-25, 07:15 (this area's C of 07:15 with everybody's C as published at 06:30)
- The frames ask the objects' routines where the loop is run (scene.h, run_objects_of_level()), with object_routine_exists() of c/engine.h; the own copy is gone.
- The state (+38) against the number of states of the routine's `jmp (list,x)` (as c/sound_intro.c) was tried at the same place and is wrong there in real calls of the
  comparison, never in play: "scene_*: 99 PASS, 0 FORCED, 0 THIN, 8 WEAK, 4 FAIL, 63 NODATA" (re40_scene.txt: level_frame 16, logic_waterfall_boss 4, logic_reef_boss 3,
  logic_woods 1; levels 75, 34, 31, replay boss31), e.g. block `$0A9E` of type $0054 ($B5ACF6) with the states $ECC2, $9079, $0111, block `$0B0C` of type $03C4 ($B69D19) with
  $73B9: the comparison's junk in a state that another object writes before the block's own turn in the same loop. So it is not asked in a level; the map asks it
  (docs/map.md). It could only be asked for each object at its turn, which is the engine's loop (c/engine_run.c, run_object()), not this area's.
- Real calls: "scene_*: 103 PASS, 0 FORCED, 0 THIN, 8 WEAK, 0 FAIL, 63 NODATA of 174 routines; 51 runs, 0 broken; 102954 comparisons; 8727 of 10236 instructions run"
  (re44_scene.txt, program of 07:38 with native.c of 07:28). Whole plays: "44 of 44 plays identical, 18100 fingerprints, 182285 calls of C, 0 places where the game itself breaks an ASSUME" (pl42_plevels.txt).
- Level 125 with native.c of 07:28, which keeps the bus's last byte: `tools/ccheck.py scene_upload --force 0 --fuzz 0 --samples 100000 --levels 125 --seeds 1-4`:
  "scene_upload: 6 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 35 NODATA of 41 routines; 4 runs, 1 broken; 7779 comparisons" (seed 2 does not leave the menu);
  "upload_waterfalls: 640 calls, 485 compared, 485 changed something ... 0 differences". The FAIL of 05:01 is gone without a change here.
- `--fuzz 60`, 14 levels, twice (programs of 06:41 and 05:01, before that native.c): this program "9 PASS, 20 FORCED, 0 THIN, 0 WEAK, 10 FAIL, 0 NODATA of 39 routines; 14 runs, 0 broken; 431206 comparisons", the program
  of 05:01 run again "10 PASS, 22 FORCED, 1 THIN, 0 WEAK, 6 FAIL, 0 NODATA of 39; 428566" (its run before: "9 PASS, 24 FORCED, 0 THIN, 0 WEAK, 6 FAIL; 430098", with other
  routines): the fuzz finds other samples each time. Constant: level_frame 50, 50, 51; logic_laboratory 45; logic_red_factory 9. The invented values of all printed samples:

| invented | where seen | can the game have it |
|---|---|---|
| state +38 of a block beyond its type's: `$09FA` = $41, `$0AD6` = $FFEE, `$098C` = $FFF7, `$0B44` = $FFFE, `$0A68` = $0D | levels 37, 35, 71 | no; not asked, see above |
| high byte of a Kong's state: `$08B1` = $CC, $D8, $01; `$091F` = $1E, $FF ("brk executed at $B80001", $B87E97, $80B459, $FEB482 ...) | levels 37, 26, 47, 59, 35 | no (a Kong has 120 states, probably); at the frame's head wrong in real calls |
| Kong's data `$04FC` = $21 | levels 50, 56, 71 | no; as before |
| Companion `$7A` = $01EA, $01D9, $01E3, $2135: a block in the stack page or outside | levels 40, 50, 30, 56 | no: an object or 0 |
| logic_mill: `$1966` = $8B (was $CB), the high byte of MapGroundRoutine, with `$0AAD` = 8 (+0F of block `$0A9E`) | level 40 | no: the routine comes from the level's table |
| MapAddress `$8C` = $FFEA, $FFED | levels 26, 30 | no: from the level's header |
| logic_laboratory: `$08BB-$08BE` = $F7, $FF, $F7, $67 (were $04, $00, $01, $68): the Kong's animation, time, speed, and the script's address one byte lower | level 35 | no: the address would lie inside a command |
| level_frame: DemoMode `$0523` = 1 with `$08C2/$08C3`, `$090B/$090C`, `$0310/$0311` | level 30 | probably not: no demonstration plays in a boss's level |
| level_frame: `$09E7/$09E8` = $6B, $00 (were $23, $02): +25 of block `$09C2`, the picture wanted | level 50 | not looked at |
| logic_waterfalls_56: `$7A-$7C`, `$0479`, `$08FA/$08FB`, `$0A30`, `$0B4E`, `$A6C6/$A6C7`, `$A6FA/$A6FB` together | level 56 | Companion as above; the rest not taken apart |
| logic_white_cliffs: `$09B0` = 8 (+5C of block `$0954`); logic_night: `$04BC/$04BD` = $016F (CameraMaxX) with `$0A68` | levels 34, 35 | not looked at |

### The frames' objects (2026-12-25, afternoon)
"So these FAILs stay" above is out of date. Two causes, both in how the frames' C called the loop of objects, `original(0xBB85C1)`:
- under original() no C runs in a comparison, so nobody asked for an object's state at its turn. Now `run_all_objects()` (c/engine_run.c) is called, and a frame returns when that says that the level was left;
- original() leaves a made-up return address on the stack. What is no code reads the stack, so the two sides did different things. Each of the 36 programs, the seven frames of the map and `begin_camera`
  now hand over the address behind their own `jsl $BB85C1` (all 44 compared with the ROM: the four bytes before are that `jsl`).
The earlier trials without gain (docs/objects.md) had only one of the two. Measured with `tools/ccheck.py scene_frames --fuzz 60`:
- 15 levels, the true address alone: 5 FAIL and 278 differences before, 2 FAIL and 73 after, 453856 comparisons both times;
- level 58, k_fly58, k_fly29: the address alone "2 FAIL", 119533 comparisons, 22.5 % of the invented calls impossible; both "3 PASS, 33 FORCED, 3 THIN, 0 WEAK, 0 FAIL", 114862 comparisons, 22.8 % impossible.
  So it is not that more is thrown away.
- Plays that leave a level in each way (13 levelw_), the flights, a boss, endings, the map, with everybody's C: "25 of 25 plays identical, 15791 fingerprints, 2230109 calls of C, 0 places where the game
  itself breaks an ASSUME".
- Owed (long): the whole scene run and all levels and tours with this C.

### The weather's time (2026-12-25, after the lead's note)
A play broke `SceneTime < $100` in run_snow() and change_weather(): the replay k_vehicle45, level 45, frame 2736, weather 2 on its way to 3 (SceneStart 4), times $100 to
$193. The bound was wrong, the C was not: the line that moves down the screen counts two frames a line up to line $FE, so the time ends at $194 (2 to 3) or $1FC (to 1).
Now `< $200`. `tools/ccheck.py run_snow,change_weather,upload_snow,weather_has_changed --fuzz 60 --replays k_vehicle45 --levels 45,44,43`: "4 PASS, 0 FORCED, 0 THIN, 0
WEAK, 0 FAIL, 0 NODATA of 4 routines; 4 runs, 0 broken; 87814 comparisons; 529 of 532 instructions run". Whole plays with everybody's C, k_vehicle45 and the 13 sc_ replays:
"14 of 14 plays identical, 6491 fingerprints, 1139659 calls of C, 0 places where the game itself breaks an ASSUME".

## Open
- scene_frames with invented values: see "The frames' objects" above; the run over scene's 14 levels and the tours has not been made with it (owed).
- What the things on the screen really are: nobody has looked at each level.
- Who sets SceneWanted and the others: objects, not traced here.
- Which weather number looks how (0-3 differ in light, 4 and 5 snow behind and in front, probably).
