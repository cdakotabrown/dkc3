# The map and the screens in its places: $B48000-$B4CFFF (lists up to $B4FFFF)
The jumps for other banks at $B48000-$B48020 are in c/scene_entries.c, with scene's $B3800F.
C: `c/map_walk.c` (places, paths), `map_areas.c` (nine areas), `map_screens.c` (six screens), `map_steps.c` (what the bears say and do), `map_text.c` (text boxes, uploads), `map_kongs.c` ($BCF800-$BCFA43: how the Kongs come in and go out of a screen, a cabin's picture turned round); `map_modes.c` (how the map and a screen begin); `c/map.h` for others.
From here the player goes into levels and into caves, shops and cabins; it also keeps what has been done and what is open.
"probably" = a guess. The names of things in the conversations are guesses from what is done with them; no text of the game is quoted here.

## Flow
Mode routines (`$4E/$50`). `map_modes.c` has the two that load, `map_frames.c` the frames. A frame ends in $808006 (the next one is of the same mode) or, when the picture is dark, in $808003 with the next mode:

| address | what |
|---|---|
| $B4B087 | a map area is loaded: colours, pictures, registers by the area's record, Kongs, area's maker, marks of the places. Then $B4B179 |
| $B4B179 | a frame of the map: area's upload routine, input, area's frame routine, objects, sprites. Its end ($B4B2AB-$B4B390) decides where to |
| $B4807B | a screen is loaded: record by the low byte of `$05E3`, its maker ("+6"), then the screen's own frame ("+8") |
| $B49930, $B4813A, $B4874E, $B49CD3, $B49ED0, $B48D82 | frames of the screens 0-5 |

Where a place leads ($B4B2D5, by its kind):

| kind | leads to |
|---|---|
| 0, 1, 2 | screen 0, 1, 2 |
| 3-$0F | screen 5, bear = kind - 3 (`$05E3` = bear << 8 \| $0A) |
| $10-$1C | screen 4, high byte = kind |
| $1D-$7F | level of that number ($808493); the Kongs' places are kept in $05F1-$05FA |
| on the big map with bit 6 | area kind & $3F; `$05E9` = the place one came from |
| $80 and more | screen 4 with high byte 0 |

The seven frames are C (`map_frames.c`, each a routine that never returns: LEAVE). What they call of the kernel (`read_pads`, $8089CA) makes bank $80 the data bank first; the C sets `cpu.db` as the original leaves it.
Three things a frame relies on are said with ASSUME there: every object's routine lies in the ROM with its bank in both bytes (the loop of the objects jumps to it; not more: the ball of the throwing game, type $04DC, runs $BBD577 and not its type's routine), DMA is started on channels 0 and 1 only, and the workshop's list is no longer than its buffer.

If the place is 0 the Kongs have walked out: `leave_area` marks the area as done when all its places are, opens what follows, and the big map is loaded.

## Areas
Record: 10 bytes at $B4CFCB (table $B4CFB9): pictures, registers, palette, places, paths. Three tables by area: maker $B4BBE5, upload $B4BBFF, frame $B4BC19.
`L` = level, "bear n" = screen 5, "bird n" = screen 4, `~` = the Kongs swim or stay unseen there (mark bit 6, probably).

| area | places in order | moves |
|---|---|---|
| 0 | cave, workshop, bear 0, area 1, area 2, bear 1, area 3, area 4, bear 2, area 5, bear 3, area 6, area 7, area 8, birds 5 3 2 0 1 4, kind $80 ~, a crossing | the camera follows; layers of $7E4180/$7E6180 are sent row by row; sky of 127 lines and more by HDMA; land comes out of the lake (`$1C95` steps 1-6), another picture for bear 5's gift (`$1D39`) |
| 1 | L37 L40 cave L39 L43 L42 booth L29 bear 4 bird 6 | water |
| 2 | L48 cave L50 L41 booth L47 bear 5 L52 L30 bird 7 | two layers in a sine; $B4C719 shakes the picture |
| 3 | bear 6 L53~ L56 cave L38 booth L57 L54~ L31 bird 8 | five puffs of smoke (probably) clear when `$0668` bit 1 is set |
| 4 | L59 bear 7 L64 booth L46 cave L60 L62 L32 bird 9 | water below |
| 5 | L65 L45 L58 L61 L44 booth L33 cave bear 8 bird 10 | two layers in a sine |
| 6 | cave L68 bear 9 L66 L55~ L69 booth L67 L34~ bear 10 bird 11 | two lifts between bears 9 and 10 (probably) |
| 7 | L72 bear 11 L70 L51 cave L71 booth L63 L35 bird 12 | light that flickers |
| 8 | bear 12 cave L73 L74 L75 L49 L76 L36 | it gets dark; explosions when bear 12 has opened a place |

## A place (11 bytes)
| off | name | meaning |
|---|---|---|
| +0 | name | number of its name, bit 7: none |
| +1 | kind | above; also the index of its flags: `$0632 + kind`; kinds 0 and 2 have one for each area ($4D + area, $55 + area), areas $5C + n; $FF: no flags, always open |
| +2, +4 | X, Y | |
| +6..+9 | paths | in the four directions; $FF none, bit 7 hidden until the place is done, bit 6 backwards |
| +10 | mark | bits 0-5 which place of the area's list of marks ($B4CEDB), bit 6 no Kong is seen there, bit 7 behind all |

Flags: 1 open, 2 done, 4 8 10 for what was found in the level ("!" behind the name when all three are set), $20 and $40 more of it, $80 does not count for "area done".

## A path (6 bytes)
The places at its two ends (bit 7: out of the area; bit 6 a place that is only passed), first address of its points, end. Points: byte 0, then X and Y as words; any other byte is a step of its own (probably for the animation).
`walk_path` writes them to $7EA8DE as words, turned round if the way goes back; the point the first Kong comes from goes before them, so that the second one can walk behind.
In area 8 a place opens only if its number is not above `$05FF` (bear 12 raises it).

## Screens
Record (table $B4F638 of six addresses): +0 pictures, +2 registers, +4 palette, +6 maker, +8 frame, and settings.
A screen's course is a table of steps; `$1C39` counts frames until the next one, `$1C3B` is its number (negative: none).

| screen | what | steps | frame's own work |
|---|---|---|---|
| 0 | cave: a bird's cage or bed (probably), save | $B49A15 | two things to choose from, by left and right |
| 1 | workshop: up to four vehicles (probably) in a list | $B483F3 | the list moves in 17 steps, `$0611` which are there |
| 2 | booths with the throwing game | $B48A8A, $B48A98 | lamps, a light, the list slides, faster until half of the way |
| 3 | a round opening that closes (game over, probably) | none | circle $15E4 0..$7F |
| 4 | cave with a bird that is still there | none | the picture shakes |
| 5 | the bears' cabins | per bear, $B4F77A on | text box that opens, choices |

Bears: 13 records of 16 bytes at $B4F6AA: +0 texts, +2 palette, +3 first step (bit 7: show the coins), +4 palette of the bear, +6 pieces of the cabin's picture, +8 title, +9 choices (address, 0 = none), +11 steps, +13 palette and +14 number of the thing, +15 number of the picture.
A step is 3 bytes: routine, next step. Each routine shows a text and says how long it stays; the longer the text, the longer.

| bear | what the steps do (probably) | flags |
|---|---|---|
| 0 | sells two things for bear coins, one after the other | `$0615` 4, 8 |
| 1 | counts something in six places | |
| 2, 3, 4, 6, 7, 8 | take one thing and give another: a chain of gifts, a bit for each in `$0605` | `$0615 + 2n` |
| 5 | opens something as long as `$0630` is below 277 | |
| 9, 10 | carry the Kongs to the other side; bear 10 for coins | `$05FB` bit $0800 |
| 11 | sells for coins | |
| 12 | opens the five places of area 8 for bonus coins (15, 15, 15, 15, 25) and builds five wheels into a machine | `$05FF`, `$0603` |

## Text
32 * 32 tiles in $7EF000. $7EA7BA: where each text begins, texts from $7EA9DE (unpacked by area world). A text's first byte is its number of lines. Two letters are replaced: the player's name ("NN" pattern) and the number of the choice.
`show_text` draws, the box slides in two points a frame (`$7EA171`), only 256 bytes go to VRAM each frame.

## Memory
`cfg/ram.d/scene.txt`. Many addresses from $1C35 on mean another thing in each screen; the C names them where they are used.

## Bugs of the original (kept)
- $B4932C, $B49345: `bit $4000` and `bit $2000` where `bit #$4000` and `bit #$2000` were meant: they read places where nothing answers. On the console such a read gives the last byte on the bus, the high byte of the address ($4040, $2020); the bear's sale for 10 coins hangs on it. The PC program had 0 there until 2026-12-24 (found by a tour, confirmed with Mesen).
- $B48F1E gives back a carry that is left over from a comparison: true also while the text stands still and nothing is pressed.
- $B4BAC8: when walking the path finds a cave of a bird, the map is patched first, and that overwrites `$1A`, which holds the address of the path's record: that one walk then takes its points from low memory.
- $B49A41: two of the cave's texts take the speaker's animation from Y, and nothing sets it there. Y still holds what send_light ($B49F4B) put in earlier in the frame, the number of the first colour, 0: the speaker keeps the animation it has. Only the reading of the pads ($8089CA) can change it on the way, to 0 as well, or to the place in the recording in a demonstration.
- $B485D5 waits by reading what `($00)` points to, in vain.
- $B48A31: at one speed the slide to the left jumps into the code of the slide to the right.
- $B4A0E7: a name that was put in counts as the end of a line.
- $B4B24C: after the big map's sprites A is compared with the areas 8 and 3 although it holds what the drawing left there. No effect seen.
- $B4CBF5: the places of the rocks take the random number's carry along.
- $B4B804 `place_record` works out place * 11 + the list's start with four additions of which only the first begins without the carry of the one before. No number that is a place carries; the numbers of the entry above do, and the record is then one or two bytes further.
- $B4B89D: the copy of a name counts its source in Y, which goes from $FFFF back to 0 (bank $7E), and its target in X behind $7EFFE0, which goes on into bank $7F.
- $B4B89D `show_place_name` does not look whether the place has a name. With name 0 the index is -1: the word before the list of texts' starts is read from bank $7F ($7FA7B8), and whatever text begins there is copied to $7EFFE0 up to its first zero byte. Seen in the tour tov (the Kongs set on place 0 of the whole map when the land has come out of the lake); the C does the same.
- $B4BD4F, the maker of the whole map, is also run with a place number that is no place (tours too and tov: `$05E7` = $6C44, $4891, both after the tour's last jump; where the number comes from was not looked for). It reads a record far behind the list. The C says nothing about the number there and reads the same bytes.
- Not the map's own, but the map's makers stand on it: the palette's loader ($BB8E38, $BB8E53: `pea $8E7E`, `plb` ... `plb`) leaves the data bank $8E when it tints a palette, that is with bit 3 or bit 14 of `$0775`.
  What is read through the data bank afterwards comes from bank $8E. Which levels have these bits was not found (level 37 has $0100 in `$0775` while it is played).
  On the map `$0775` was 0 where it was looked at (behind level 37: scenario sc_leave37), and in every real call of the tours the texts' lists are read with the data bank $B4;
  `say_one_of`, `say_next`, `make_booths` and `make_cave` say that with an ASSUME (found with invented calls: ten failing calls of make_cave, all with the data bank $8E).
- $B4BD4F runs the objects once (`jsr $B4C4C1`). If one of them ended the frame there, the maker's return address would stay on the stack; the C counts the two bytes for that case. Seen with invented values only.

## Never used
$B496D4-$B496DC (behind a jump, nothing leads there). $B498B9 is a table (prices), not code; $B48C41, $B48CB1, $B48CEC are data. $B4BC2B opens all places; only $808471 calls it, in a routine that makes a game with everything open (probably for the demonstrations).

## Checked by
`tools/ccheck.py scene` over levels, the lead's tours (TOUR in cfg/scenarios.json) and own ones that press buttons where the conversations want them (TAPS); numbers in docs/coverage.md when the lead makes it.
A tour sends the game from place to place by writing `$05E3/$05E5/$05E7/$05E9` and `$4E/$50`; that is not possible in the game itself, but both sides get the same.
What the steps need, `$0615 + 2n` = flags of bear n (bit $8000: its first words are over), `$0605` = what is carried, `$05C9` = coins:

| bear | reached with |
|---|---|
| 0 | coins 99; flags 0, 4 (first thing bought), $C (both); coins 1 for "too expensive" |
| 2 | `$0605` = $40 |
| 3 | exchange: `$0605` = 8, flags $80; sale: `$0605` = $FFFF, flags 8, those of bear 11 = 0 |
| 4, 6, 7 | `$0605` = 4, $10, $20 |
| 8 | flags $10 |
| 10 | `$0605` = $80, flags $80; to pay: flags $4080, `$0605` = 0 |
| 11 | `$0605` = 8; to buy: `$0605` = $8000, flags $1008, those of bear 3 = $80 |
| 12 | `$05CB` bonus coins, `$05FF` places, `$0603` and `$05D1` wheels |
| workshop | `$0611` = $8200 with `$05CF` below and at 41; $8000 with `$0605` = $2000, 2, 1 |

### Scenarios of this area (cfg/scenarios.json, names with sc_; each identical with Mesen2 first: `tools/pclockstep.py --scenario <name>`)
| name | what it reaches | Mesen2 against the program |
|---|---|---|
| sc_opens | every place done and open (written), the land that comes up (`$05FD` bit 3) | "OK 4936 logic frames identical" |
| sc_names | all flags of every place (the name with '!'), walking from place to place, bear 5's shaking text | "OK 6693 logic frames identical" |
| sc_finds | the vehicle on the big map at the three hidden places, B and directions: `find_new_place`, `announce_place` | "OK 4073 logic frames identical" |
| sc_next | on the path that leads out of areas 3, 4, 7, 2, B: areas 3 and 2 are left (4 and 7 are not: why was not looked for), `leave_area`, `open_next`, `open_place` | "OK 4576 logic frames identical" |
| sc_swap | on the map with the other player's turn written (`$05FB` bit 13): the picture goes dark, map_frame calls $80804B ($B4B330) | "OK 2629 logic frames identical" |
| sc_enter | every place done and open (written); the big map at places 4, 5, 7, B: the area is entered as the game does it ($B4B31F-$B4B32E) | "OK 5862 logic frames identical" |
| sc_bird | as sc_enter at places 15 and 16: into the bird caves by B ($B4B35E-$B4B377 without $B4B364) | "OK 4160 logic frames identical" |
| sc_out4 | as sc_next in areas 4 and 7, with B and each direction in turn: one area is left and the two places behind place 5 open ($B4B4AB-$B4B4B7) | "OK 5512 logic frames identical" |
| sc_demo0, sc_demo2, sc_demo5 | cave, booths, cabin with `$05AF` = $8001 (written; the game shows no demonstration there): the frame ends it ($80803F) | "OK 3072", "OK 3268", "OK 3049 logic frames identical" |
| sc_leave37, sc_leave71 | a level is left (as the lead's leave_done) and the map is made behind it | "OK 2947", "OK 3074 logic frames identical" |

The workshop's frame did not end a demonstration that way ($B48201-$B48207 never ran); a scenario for it was taken out again.

### Results (2026-12-25, 03:45; this area's C of 03:46, native.c and the others' C as they were published then; build/scratch/scene/)
- Real calls, all files: `tools/ccheck.py 'map_*' --force 0 --fuzz 0 --samples 300 --replays <the 66 tours>,sc_opens,sc_names,sc_finds,sc_next,sc_demo0,sc_demo2,sc_demo5,sc_leave37,sc_leave71,two_contest,two_team40,end_turns,m_turns,m_team,leave_demo,leave_done,leave_tomap`:
  "map_*: 234 PASS, 0 FORCED, 0 THIN, 9 WEAK, 0 FAIL, 92 NODATA of 335 routines; 83 runs, 0 broken; 801228 comparisons; 8438 of 8903 instructions run" (re33_map.txt). The 66 tours: areasa-c, placesa-b, bearsa-e, bear3sale, talka-k, th*, tk*, tn*, to* (not tkuold).
  The frames: map_frame 49545 compared, 173 of 197 instructions; cabin_frame 38117, 110 of 112; cave_frame 29386, 76 of 80; workshop_frame 8564, 110 of 115; booths_frame 4670, 139 of 148; bird_cave_frame 1029, 30 of 42; opening_frame 781, 26 of 47.
  Never run in map_frame's real calls: the wreck's second picture ($B4B240), the way to $B284D0 ($B4B2B3), an area entered from the big map ($B4B31F-$B4B32E: the tours jump there), a bird's cave by its kind ($B4B35E-$B4B377), and with 300 samples a run the wait for the other player's turn ($B4B1C1; compared when every call is, see the planted faults).
- The NODATA are routines that only C calls. Asked for alone, round by round, so that the original's code enters them (layers.py over the same replays): "rounds 4; 0 FAIL, 315 PASS, 13 WEAK, 0 FORCED, 0 THIN, 7 NODATA of 335 routines; broken runs: none" (lay34.txt, 03:58-04:11). Among them open_next "6 calls, 6 compared, 1 changed something", open_place "1 calls, 1 compared", announce_place "1 calls, 1 compared".
  The seven: late_frame, make_new_mark, coins_missing, booth_back, set_digits, send_first_lines, find_new_place_far.
  Alone over sc_next and sc_opens, sc_names, sc_finds (`tools/ccheck.py <name> --force 0 --fuzz 0 --replays ...`): open_next "2 calls, 2 compared, 1 changed something ... 15 of 20 instructions" (not: the two places behind place 5, $B4B4AB-$B4B4B7: area 4 is not left by the tour),
  open_place "1 calls, 1 compared, 1 changed something ... 5 of 5 instructions", find_new_place "42 calls, 35 compared, 35 changed something ... 33 of 35 instructions", announce_place "1 calls, 1 compared, 1 changed something ... 10 of 10 instructions", all PASS.
  Of the seven, coins_missing, set_digits and make_new_mark run inside their callers' comparisons only (22 of 22, 10 of 10 instructions; make_new_mark in run_area_0's, sc_opens); late_frame ($B4C685, only when a frame comes too late), booth_back, send_first_lines and find_new_place_far ($B4B965; its caller $B2CF05 was not reached) never ran. Also never: swap_players' call in map_frame, the demonstration's end in the workshop.
- Invented calls, `--fuzz 60`, one file at a time, tours areasa, placesa, bearsa, bearsc, talkg, tov (fzm_*.txt; map_walk, map_steps, map_modes as at 00:11, their C did not change):

| file | last line | differences, and what became of those of 00:11 |
|---|---|---|
| map_walk | 22 PASS, 4 FORCED, 15 THIN, 1 WEAK, 0 FAIL, 2 NODATA of 44; 157405 comparisons | none |
| map_steps | 11 PASS, 43 FORCED, 34 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 88; 156765 comparisons | none |
| map_modes | 2 PASS, 0 FAIL of 2; 117 comparisons | none |
| map_areas | 44 PASS, 13 FORCED, 3 THIN, 3 WEAK, 0 FAIL, 1 NODATA of 64; 720437 comparisons | none. make_area_0's 257 ("S:01F2/01F4") were the C's fault: the objects run once inside `jsr $B4C4C1`, one of them ends the frame, and the C had not counted that `jsr`'s two bytes on the stack; repaired (498 differences before, 0 after). begin_camera: a Kong of the map with a state it does not have, and an object with a routine that is none: ASSUME where the objects run. draw_flags 1: `$82` = $FDDF, ASSUME for the sprites' buffer |
| map_screens | 53 PASS, 9 FORCED, 7 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 69; 601835 comparisons | none. make_cave: the data bank $8E behind a tinted palette (see the bugs), ASSUME. make_booths and cave_talk: forced calls in which the Kongs' blocks were not free; show_kongs asks that now. workshop_talk 1: the builder's object at $BCC2, which is the cartridge through the data bank; ASSUME |
| map_text | 30 PASS, 2 FORCED, 6 THIN, 0 WEAK, 0 FAIL, 1 NODATA of 39; 281859 comparisons | none. show_text: forced with animation $1412 of 877, ASSUME in set_animation; say_next: gone with the ASSUME for the data bank |
| map_kongs | 14 PASS, 3 FORCED, 5 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 22; 38811 comparisons | none. show_kongs: with a type left in one of the first two blocks the second Kong is made in the third and its script runs astray; 51 real calls of five tours have both free: ASSUME |
| map_frames | 3 PASS, 0 FORCED, 0 THIN, 0 WEAK, 4 FAIL, 0 NODATA of 7; 254464 comparisons | cabin_frame 501 of 69956, map_frame 99 of 112095, workshop_frame 4 of 22838, booths_frame 1 of 34442. Of the ten printed, nine have an object's state (+38) invented, among them `$098C` = 8 for the thing of type $00E0 ($B2E07B, 7 states) and `$091E` = $18 for a Kong of a screen (type $0310, $B2BF9A, 5 states); the tenth has +42 of an object and `$18E0-$18E3`: not examined. See below |

  What is left in the frames: a frame runs every object as the original's code on both sides. With a state outside its type's table the jump there runs what is no code, and what that does depends on the stack below the frame, which the C does not share (its own calls push nothing).
  The game cannot have such a state: only the type's own code writes it. But the frame cannot say so: the tables' lengths are known to the C of each type (c/things_*.c, which asks it there), and an ASSUME at the frame's head for what the frame itself writes is wrong in real calls of the comparison (c/scene.h says which were tried). So these FAILs stay; only real calls check a frame.
  THIN and FORCED here mean "no real call inside this run"; the real calls are in the lines above.
- Whole plays with the C of both documents in place of the original's code (`NATIVE_POISON=1 tools/playcheck.py --only scene`): the 66 tours, exitpause, leave_tomap, leave_exit1, leave_room, boss29, boss31, the nine sc_ scenarios, two_contest, two_team40, end_turns, m_turns, m_team, leave_demo, leave_done: "88 of 88 plays identical, 71765 fingerprints, 730576 calls of C, 0 places where the game itself breaks an ASSUME" (pl34_ptours.txt); the 43 levels of [scene.md](scene.md): "44 of 44 plays identical, 18100 fingerprints, 182285 calls of C, 0 places where the game itself breaks an ASSUME" (pl34_plevels.txt).
- `tools/ccov.py show build/scene scene -w` at 00:41, before the scenarios above: map_areas 68 of 596 lines never run in a comparison, map_frames 19 of 319, map_kongs 26 of 117, map_modes 0 of 59, map_screens 70 of 948, map_steps 30 of 343, map_text 20 of 275, map_walk 41 of 351 (not measured again).
- Planted faults that no tour had found, real calls only and every call compared (plants4.sh; "fails" is what the check says): map_frame's wait for the other player's turn in two_contest: "calls 858 checked 519 ... fails 2"; its name after arriving in sc_names: "calls 4592 checked 966 ... fails 4";
  show_place_name's '!' in sc_names: "calls 34 checked 27 ... fails 27"; run_cabin_text's ShakeStep in sc_names: "calls 353 checked 258 ... fails 2". Those of 00:11 (workshop_frame, map_frame's fade, show_place_name's end, place_record, make_area_0, run_cabin_text's line) were all found then.
- Published: 2026-12-25 03:58 (`make publish AREA=scene`), all 17 files.

### Results (2026-12-25, 07:15; this area's C of 07:15 with everybody's C as published at 06:30; build/scratch/scene/)
- The objects' loop is asked where it is run (scene.h, run_objects_checked(): the frames and begin_camera()): each live object has a routine the game gives
  (object_routine_exists() of c/engine.h; the own copy is gone), and where that is its type's, a state that the routine's `jmp (list,x)` has
  (screen_object_is_sane() of c/screens.h). booths_frame, cabin_frame and bird_cave_frame also ask that `$18DF`, `$18E1`, `$18E3` are objects or 0 before the display
  ($BB8606) reads their blocks: the sample that was not examined had `$18E0` = $01 and `$18E2/$18E3` = $EA, $FF, i.e. a counter in the stack page and a pair that is no block;
  the game puts an object's address or 0 there.
- Real calls, as above with sc_swap, sc_enter, sc_bird, sc_out4, the program of 07:38 (native.c of 07:28): "map_*: 236 PASS, 0 FORCED, 0 THIN, 8 WEAK, 0 FAIL, 91 NODATA
  of 335 routines; 87 runs, 0 broken; 818875 comparisons; 8470 of 8903 instructions run" (re44_map.txt). map_frame: "214940 calls, 51715 compared ... 191 of 197
  instructions, not: B240 B243 B2B3 B2B6 B2B9 B364"; open_next alone over sc_next, sc_out4, sc_opens: "5 calls, 5 compared, 3 changed something ... 20 of 20 instructions".
- bear3_wants ($B4932C) differed once native.c of 07:28 kept the bus's last byte: "bear3_wants: 19 calls, 19 compared, 3 changed something ... 12 differences" (re43_map.txt,
  tours thc, thd, tkn). The C read the two places where nothing answers through the bus, where no instruction of its own had left the byte. Now it takes what the
  instruction leaves there ($4040, $2020; "Bugs of the original"): "19 calls, 19 compared, 15 changed something ... 0 differences".
- `--fuzz 60` over the six tours (program of 06:41, before that native.c): "map_frames: 6 PASS, 0 FORCED, 0 THIN, 0 WEAK, 1 FAIL, 0 NODATA of 7 routines; 6 runs, 0 broken; 256842 comparisons" (before: 4 FAIL with
  501 + 99 + 4 + 1 differences). Left: cave_frame "27 differences", three printed, each with `$107B/$107C` = $EC, $2F (was $4D, $30): +47/+48 of the block at `$1034`, the
  routine after an animation's step, "more hardware writes than can be kept at $B62023", which is no code. +48 is not asked here: other types use the word for something else
  (c/engine_anim.c asks it where it is called). "map_areas: 43 PASS, 13 FORCED, 3 THIN, 3 WEAK, 1 FAIL, 1 NODATA of 64 routines; 720907 comparisons": begin_camera 1 difference
  (`$0D40/$0D41`, with `$70/$71` = $1110, `$01F7/$01F8` and `$0D8F` invented; not examined). The fuzz finds other samples in each run, also with the same program.
- Whole plays, this area's C in place: "91 of 91 plays identical, 73164 fingerprints, 744703 calls of C, 0 places where the game itself breaks an ASSUME" (pl42_ptours.txt, program of 06:41). With everybody's C in place, program of 07:38: "92 of 92 plays identical, 73580 fingerprints,
  14621653 calls of C, 0 places where the game itself breaks an ASSUME" (pa44_atours.txt); the 43 levels and level 125: "45 of 45 plays identical, 18500 fingerprints, 3410431
  calls of C, 0 places where the game itself breaks an ASSUME" (pa44_alevels.txt).

## Open
- map_frames, map_areas with invented values: cave_frame (+48 of an object), begin_camera (one sample, not examined); see the results of 07:15. Since the afternoon of 2026-12-25 the frames call engine's
  loop as C, with their true return address (docs/scene.md, "The frames' objects"); "So these FAILs stay" above is out of date. Not run over the tours again (owed).
- map_frame, two differences of invented calls, both examined on 2026-12-25: `$1561` 00/0D and 02/0F was the C's (the drawing, docs/world_pictures.md); `$7EB80A` 33/41 was `AreaPaths` ($1C4F) with a value
  that does not belong to the area's record: ASSUME before the objects run, since $B4B0CE and $B4B436 write the two together. With `$xx03` nearly every record read there is a "path" through low
  memory, thousands of bytes long. Which byte the two sides read differently was not traced (probably a dead one in the stack page).
- Not reached by a real call: the wreck's second picture ($B4B240), a place of the big map whose kind has bit 7 ($B4B364), $B4B2B3-$B4B2B9, find_new_place_far, late_frame, the demonstration's end in the workshop ($B48201).
- Nobody has looked at the screens; what is said about birds, wheels, gifts and vehicles is read from code and texts' numbers.
- The step bytes of a path. What `$0630` counts.
