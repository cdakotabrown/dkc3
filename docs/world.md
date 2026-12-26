# Levels: loading, map, ground, camera, bananas, status display
Ranges: $B78000-$B7A8F7, $B7B000-$B7F43C, $BB8000-$BB8083, $BB8564-$BB8EFC, $BB97AE-$BBA646, $BBADD4-$BBB87F, $BBBAAE-$BBBE26. Pictures, drawing, unpacking and colours: [world_pictures.md](world_pictures.md).
C: `c/world_load.c`, `world_leave.c`, `world_things.c`, `world_map.c`, `world_ground.c`, `world_camera.c`, `world_bananas.c`, `world_status.c`, `world_particles.c`, `world_text.c`, `world_draw.c`, `world_unpack.c`; `c/world.h` for others.
Evidence: "checked" = compared by tools/ccheck.py; everything else is read from the code. "probably" = a guess.

## Coordinates
A level's X and Y begin at $100: the map's upper left corner is (256, 256). The ground works with heights that count upwards: height = $6300 - Y.

## A level is loaded ($BB9957, called by $808493)
Level number in `$C0`, entrance in `$05B7` (0 = beginning, 1 = checkpoint, others = where an exit leads). Picture off, memory cleared, then: checkpoint, header, layout, things, scenery ($B38000), bananas, sprite colours, the Kongs,
camera, tiles and first picture ($B38003, $B38006), what is special, music. Nothing in it waits for a frame.

### Header, bank $FD ($BB97AE -> $075C...)
Word at $FD0000 + 2 * level: address of the level's own part. Kind 0 = no level (carry set).

| own part | to |
|---|---|
| word: kind | $075C. 1 levels, 2 bonus rooms, 3 bosses (probably), 4 and 5 other rooms, 6 (levels 26-28) |
| only kind 2: word | $075E. Low 3 bits: 3 and more = other colours for the bananas' group ($BB9A87); the rest open |
| byte | $0765 number of the music: 6 bits, bits 6-7 which part; +$2A for kind 2 when $053B bit 0 is set |
| word | address of the shared part |
| byte, byte | $076F, $1B57 |
| byte | $078F how the camera follows: low half, one of 7 ways |
| word | $0790 camera numbers: on foot, and first one for animals |
| byte | $0760 what is special: index into $BB9C06; bit 7 = before the scenery, not after it |
| word, word | $0793 variant (index for several tables), $0777 LevelFlags2 |
| 5 bytes for each entrance, $FF ends | the wanted one: $0792 (shift of the camera's start), $077B, $077D. $0779 = address of the first one, $0783 = number of the last one |
| only kind 1: words up to one with bit 15 | $0785-$078E: exits, low byte level, high byte entrance |

Shared part, 9 bytes and a word: $0761 (index into $B38012), $0763 (index into $B38044), $0769, $0767 (who stands at the beginning, $BB9B60), $0781, $077F, $0771, $0773, $076D layout, $0775 LevelFlags.
In game state $05E5 = 8 with $05FD bit 8, six of the places of $05E7 get another $1B57 and LevelFlags bit 15 (red colours). Open: what that state is.

LevelFlags $0775: 0001 no map is unpacked, 0008 tinted palettes, 0080 a third strip of map, 0200 ground asks for priority, 0800 to `$F8`, 1000/2000/4000/8000 other sprite colours.
LevelFlags2 $0777: 0002/0008 wind (probably) in $0519/$051B, 0020 stock of the animal is shown, 0040 floating platforms are ground, 1000 asked by $B7A8F0.

### What is special ($BB9C06, 22 entries)
0 nothing, 1-2 and 19-20 sets of unpacked pictures, 3, 8, 16, 17 clear $054F at the first two entrances, 4 walls with openings (below), 5, 7, 18 a hook for the Kongs' priority, 6 a race against the clock (level's tiles from $FC3720, time in $0535),
9 tiles from $FC3020, 10 something that follows upwards (camera starts from a list), 11-12 single values, 13-15, 21 one object. All of them but 1 end with water and music.

### Hook for the Kongs' priority: `jml [$18B1]`, once a frame for a Kong
The hooks are the end of a movement program ($B9EE0D), too, so Y and the carry flag are part of the answer (`HookAnswer` in c/world.h). $BB9A86 nothing; $BB9F1F by X from a list; $BB9F88 by Y ($2B8), both Kongs; $BB9FAF walls with openings: list of pairs of edges at $FD0000 + word at $FD16C1 + variant, 4 bytes for each edge (X, address of the Ys of its openings, 0 = end).

### Checkpoint
$BB9B06 saves level, entrance 1, the animal, letters and time in $05BB-$05C7; $BB9AD3 takes them back when the same level begins at entrance 0.

### Things ($BBA3D6)
The list in bank $FE (8 bytes an entry: flags, X, Y, script) is sorted into squares of 256 pixels: 192 words at $15FE point to lists in $7E4180; $7E6580 collects groups. An entry goes into all squares from which it can be seen.
Bug of the original: the height of the margins is always that of the first size ($BBA8C4 is read without the index).

## Layout: map, blocks, solidity
`$B7B01B`, 21 entries of 4 bytes: address of a record in bank $B7, routine for the ground. Record: 24-bit address of the map's data, word: place of the layer in VRAM, then the tile sets (list for area scene).
At the map's data: 24 bits each: the blocks' pictures, their solidity, the end of the solidity; from +9 on the map, packed. $B3D8D5 (scene) unpacks it, and then `$8C` = $7F0000.
Layouts 13 and 19 have no map: single rooms whose ground is written in code ($B7C8AC, $B7C8D2). 20 is layout 10 with borders between parts ($B7C81B).

- Map word: 3FFF number of the block (32 x 32 pixels), 4000 mirrored, 8000 upside down.
- Block picture: 32 bytes, 4 x 4 tiles row after row, words as the picture chip wants them.
- Solidity: 4 bytes a block, a word for its left and its right half: shape (low 7 bits, routines in $B7D07B), and kinds of ground.

How a map lies: `$0470` low half: 0 and 8 column after column of 16 blocks, 1 the same with 32; all others row after row: 4 = 32 blocks wide, 5 = 16, 6 and 9 = 96, the rest 80.

Each frame at most one new column and one new row of tiles are made (`$B7C731` and its sisters: one for each width) into buffers at $7E..., sent in vblank by $B7B86D and $B7BB06. $B7F328 draws the first picture with the same routines.

## Ground ($B7C766: A = X, X = Y..., see c/world.h ground_below)
`$1963` = the routine of the level. Result: height, or $FFC0 = none; kind of ground in `$A0` (GROUND_..., c/world.h); lower edge of what one is inside of in `$A4`.
A block that is solid up to its upper edge sends the search one block up; an empty one down. 84 shapes: flat in steps of 4, slopes 1:4, 1:2, 2:3, 1:1, 2:1, 4:1, ropes, undersides.
$B7C76D asks two platforms first (`$CC`, `$CE`: objects with +4C...+52 as edges). $B7C840 also changes the Kong's priority.

Bugs of the original: a `tyx` before a `beq` makes it test the place instead of the block, so the map's first block is never solid; a platform is one pixel too high when the map's ground lies above it; maps 80 and 96 wide
read a byte further above the first row.

## Camera ($B7D4B1 start, $B7D8DE each frame)
A level is covered with zones (rectangles; list $FD0000 + word at $FDC259 + 2 * level, 5 bytes each in one of three packings, table $B7D73E by map format). The camera follows a Kong; the picture stays inside the zone of the Kong and those
neighbours that it can look into. A zone between two of different height slopes. 7 ways, each with a routine for X ($B7D97F) and one for Y ($B7D98D); 0-5 are used. Numbers for speed and place: 8 bytes each at $FD17DA, for animals by way of $FD18DB.

## Bananas ($B7E4AB each frame)
No objects. Lists in bank $EC (table $ECD002, 4 bytes a group: X, Y, kind, picture), pictures: up to 16 rows, one bit a banana, 8 pixels apart. In work memory 16 bytes a group at $7E6780, bits at $7E7380, up to 32 on their way to the counter at $7E9780.
A Kong has two or three boxes that collect. Bug of the original: "table full" ends only one group, so the next one can write behind the sprite buffer.
Oddity ($B7EC49): the loop over the columns a box covers tests at its end, and taking a banana makes the index registers 8 bits wide for a moment, which cuts the column's offset to a byte. With a box whose
right edge is left of its left one (never seen in play) one column far behind the group is looked at, and after a banana "taken" there the loop goes on from the offset's low byte. Kept in the C.

## Status display ($BBADD9, called by the drawing)
Not the drawing of the objects: that is $B78857. Each sign has its own words at $18CB-$18ED: lives, bananas, stock of the animal, a gauge (`$18E9`), the clock with the time to beat (1:15, or 0:35 behind the checkpoint), a number, two objects, letters.
100 bananas are taken off by `clc, sbc #$99` in decimal, which is exactly 100 (no bug).

## Water and particles
Table $BBB7BC (level, index of the height of the water in $BBB831, motion 0-4) -> `$0505`, `$050F`. Motion 4 flows to the left. $BBB426: up to 8 bubbles, `$7E9882`-`$7E98E1`.

## Texts ($B79D35: A = group from 1, `$06D6` = language)
A tree of characters for each of 3 languages at $B79EE5 (table $B79DE6), number of characters and place in bank $FA from $B79DF5. Out: $7EA9DE + `$20`, starts of texts at $7EA7BC + `$1E`. The first character says how many lines the text has.

## Bugs of the original, all kept in the C
- Ground: the map's first block is never solid; a platform one pixel too high above the map's ground; in maps of columns 32 blocks high the search up or down ends at every 16th block, and solid up to the upper edge gives the height for 16; 80 and 96 wide read a byte further above the first row.
- Things ($BBA8C4): the height of the margins is always that of the first size.
- Bananas: "table full" ends one group only, the next one can write behind the sprite buffer.
- A level that was won ($BBA32A): the ridden animal (`$7C`) stays, the time for uploads (`$80`) is cleared in its place (probably a slip of the pen).

## Dead code (nothing reaches it, by the disassembly)
$B78439-$B78457, $B7B932, $B7BB7B, $B7BD0D-$B7BE2B (rows 16 wide), $B7CA37-$B7CB2A (ground 16 wide), $B7E47C-$B7E48B, $BB8CA5 (2 bytes). Jumps nobody calls, but in C all the same: $B78024 (-> $B787DF), $B78030 (-> $B7A88F), $BB8579 (header to another place).

## Leaving a level
$BBA211-$BBA3D5 leaves a level (c/world_leave.c). Every way out changes the mode (`jml $808003`, once `jml $80803C`) and none returns: `leave_to()`, checked at that jump. What it does:
- `$05AF` bit 15 (probably the demonstration): on to $80803F.
- The level's header is read again for the present entrance. `$195B` says why the level is left: $FFFF = a life is lost: letters and mount are cleared; lives left: the map ($B48009; with two players it is the other one's turn), else screen 6 ($B48000).
  $FFFE = to the map without that. 0 = the level is done, 1... = through exit number n.
- Level done: checkpoint and letters are cleared, bit 15 of `$05E7` tells the map; level $23 has an ending of its own ($BBA3A3).
- Exit (all kinds but 2 and 6): time, exit, level and the entrance to come back to are kept in `$0538`, `$04EA`, `$04E6`, `$04E8` (from the exits at $0785); on to $B29578, for exits from 4 on straight to the level loader $808493.
- Kinds 2 and 6, the rooms: back to `$04E6`, `$04E8`, with the number of bananas from `$18F1` if its bit 15 is set.
$BB8000-$BB8083 are tables, not code: x and a `jmp` for each of the unpacker's 2 x 16 commands.

## Not in C, and why
The entry tables at the heads of the banks ($B78003-$B78030, $B7B015, $B7B018, $B7E4A8, $BB8564-$BB8612) are C since 2026-12-25: c/world_entries.c for the jumps to this area's routines, c/engine_entries.c
for the engine's. Each is `SAME_AS` its routine. Nothing else of the ranges is the original's (`tools/progress.py --tree --banks`, read with build/scratch/world/left3.py, 2026-12-25).

## Checked on 2026-12-25 (strict comparison, `--fuzz 60`, one file at a time; logs build/scratch/world/c2_*.log)
- Faults of the C found and repaired. With invented values, none seen in play:
  the words of a standing screen in level $0F draw the panel twice (world_pictures.md, oddities); `hook_walls` asked the ground through `original($B9E027)` and now asks `ask_ground()`
  (with an invented ground routine or map pointer the original's code read scratch that the comparison had filled; the C's own ASSUMEs now throw such states away);
  In real play (replays): the ASSUMEs about pictures said more than is true (picture $0100 in end_cast: play was identical, only the ASSUME was wrong), and a set's picture without its set
  (an_kong37) was drawn with tiles where the original draws it without: the program stopped with `brk executed at $80F105`. Both in world_pictures.md. The same replay broke the ASSUME about the size of a
  banana box (world_bananas.c); it is gone, the C reads behind the tables as the original does.
- One planted fault for each of the 12 files, all found (build/scratch/world/plant3.txt).
  Again for world_draw.c and world_bananas.c as they are after the last repairs (plant4.txt, plant5.txt): 13 planted, 9 found. Found: a sprite's top one off; the panel's condition; "brings tiles" by the number
  instead of the table's place (replay an_kong37); the head's last word not copied; a small sprite's y one off; a group's left columns one off; the masks behind the table read from the ROM instead of through
  the bus (second place); the columns' loop without the cut to a byte, and with the test at its start. Not found: three that change nothing for values the game or the comparison makes (y written as a byte
  instead of a word: the upper half is written over at once; the head copied up to byte 5 instead of 6 in steps of 2: the same bytes; the loop also ended by an offset from $100: no group is that wide) and
  one real gap: the first of the two reads of the masks through the bus (`mem16(ROWS_TO ...)` for a box that begins above the group) made into a read of the ROM passed 38392 comparisons of an_kong37 at
  `--fuzz 60`: only a box more than $C000 pixels high gets behind the ROM there, and no sample had one.
- `tools/results.py world` and `--pushed`: 0. The 15 "no caller known" read by hand: the ten routines of the ground are entered by `jmp ($1963)` from $B7C766 and name what that one names; the three hooks by `jml [$18B1]`
  (Y and carry, see above); `draw_sign_above` and `mark_sprite` have no caller in the disassembly. The two "pushed: Y" notes are behind calls of engine's $BB95C4 and of $BBA0D1, which do not read Y.
- Real calls, later on 12-25: `shake_sideways` is called when the new land comes up on the map ($B4CB7B); scene's replay sc_opens gets there: PASS, 4 calls, 3 compared
  (`tools/ccheck.py shake_sideways,shake_up_down --replays sc_opens,sc_finds,sc_names`).
- **No caller in the cartridge**, so only invented calls (FORCED) are possible; a scenario cannot change that:
  - `mark_sprite` ($B787DF) and `draw_sign_above` ($B7A88F) are reached only through their entries $B78024 and $B78030 (`jmp`), and nothing goes to those: no `jsl`/`jml` to them in the whole ROM, no `jsr`/`jmp`
    to $87DF or $A88F inside bank $B7 other than the entries' own, no word $87DF, $87DE, $A88F in the bank's code half that is a table ($A88E occurs once, as the operand bytes at $B7E151), no pointer to the routines
    themselves. The three-byte patterns "24 80 B7" (6), "23 80 B7" (3), "30 80 B7" (2), "2F 80 B7" (3) all lie in animation scripts of bank $F9 and are a picture number's upper byte followed by the script command
    $80 with the routine $A1B7 (objects.md), for instance `04 C0 30 | 80 B7 A1 | 9A 00`. (Searched in the ROM's bytes, 12-25.) `draw_sign_above` stays THIN: about 55 of 3200 invented calls get past its ASSUME
    "the object at $1C87 lies in low memory".
  - `fetch_column_16` ($B7BBF2, rows of 16 blocks) is called from `FetchNewColumns` ($B7F40B) when the map's shape is 5, and through the entry $B7B018. The shape is read from the layout's record in the ROM
    while a level loads and used in the same load (`draw_first_screen`), where no RULE of a scenario can write. The 21 layouts' records have the shapes 0, 1, 4, 6, 7, 8 and 9, none has 5. Byte patterns of a `jsl`
    to $B7BBF2 or $B7B018 lie at $B3D994, $B7BE24 and $B7F44C, all three in bytes that no play has run and the disassembly does not decode ($B3D929-$B3D998 before BeginScene, $B7BD0D-$B7BE2B, $B7F43C and on):
    probably routines for a kind of level the game does not have.
- world_draw.c, FAIL with invented values (open in the morning): **closed**, 0 FAIL in both runs (`tools/ccheck.py world_draw --fuzz 60`, 15 levels: "12 PASS, 1 FORCED, 1 THIN, 1 WEAK, 0 FAIL, 1 NODATA of 16
  routines; 15 runs, 0 broken; 990782 comparisons"; levels 132, 17 and eight replays: the same counts, 787176 comparisons). The flipped variants ($B7942E, $B79496, $B79619 and on) were read: they read and write in
  the order of the unflipped one, the x or y byte is turned by `eor #$00FF`, and between the lots of small sprites they add 8 to SpriteX or SpriteY in memory, as the C does. The differences had three other causes,
  each with invented values only (world_pictures.md): the head is copied word after word (a picture on $1D-$25 is its own head); a picture below $0200 that reaches the stack page reads the original's return
  addresses (left out by an ASSUME with that reason); and, in world_bananas.c, the loop over a group's columns tests at its end and cuts the offset to a byte when a banana is taken (a box whose right edge is left
  of its left one, invented $1814: one column far behind the group is looked at). The C does all three now.
- `tools/ccov.py show build/world world -w` (after the whole sweep and a load of every level): 36 of 2920 lines never run in a comparison, 30 of 732 conditions seen one way only (build/scratch/world/ccov_l2.txt, ccov_w2.txt).
  Never run: `draw_sign_above`; the exported wrappers that only other areas' C calls (`place_on_screen`, `draw_object_at`, `ground_below`, `update_layer`, `run_level_hook`); the ends behind an ASSUME;
  specials 9, $0B, $15 of $BB9C06 and the list command $FE and the last lines of `load_picture_set` (no level asks for them, by a load of all 161); `make_reddish_sprites` was reached by that load.
  One way only, among others: the clock's entrances 0, 2-4 of the loader (plays from level to level pass them in playcheck, ccheck's samples did not), `on_platform` (5 of 8), the camera's zone loop.
- `tools/ccov.py` again for the two files after the repairs (both world_draw runs above and world_bananas over ten levels and an_kong37, all 0 FAIL): world_draw.c "3 of 516 lines never run in a comparison;
  5 of 128 lines with a condition never went every way" (the two exported wrappers, the `return DRAWN` behind an ASSUME; one way each of the row things' loop and its `continue`, of the ways' `switch`, of the
  test at line 828 of `draw_sign_above` and of the ASSUME in `mark_sprite`); world_bananas.c "0 of 313 lines never run in a comparison; 2 of 85 lines with a condition never went every way" (`is_sound`, and
  `room_to_fly` in `take_banana`) (build/scratch/world/ccov_draw_w.txt, ccov_ban_w.txt).
- Whole plays with everybody's published C (`NATIVE_POISON=1 tools/playcheck.py`, 12-25 about 04:30, build/scratch/world/play2_a.txt to play2_c.txt): the 18 leave_*, 6 levelw_*, 7 endings, 15 tk*, 7 tn*, 16 to*,
  9 th*, 9 sc_*, 8 more of the map: 95 of 95 plays identical. Levels: all that the earlier runs had not (138 levels in eight runs, each with attract): 145 of 146 plays identical; the one is level 84 seed 1, which differs at logic
  frame 1330 through kongs' `state_swim` (with world's C alone: identical). Two ASSUMEs of other areas were broken by the game in them (enemies.h:26 in level 70, scene_upload.c:300 in level 125); none of world's.
- Reads where nothing answers, 12-25 afternoon (docs/runtime.md, open bus: the original gets the last byte its instruction fetched; `mem8` gets what the bus held, so the C sets `snes.open_bus` first). Three places,
  all with invented values only: the exits of the level's header in `leave_through_exit` (`lda $0786,x`, `lda $0785,x` at $BBA2E5/$BBA2F3, bytes BD 86 07 and BD 85 07: $07; found by kongs, level_left);
  the walls' list in `hook_walls` (`lda [$42],y`: the pointer's bank byte from $44, read twice, so a list at $B646xx is $B6B6 and ends at once; found by engine, move_by "Y:0000/1990" in animal58);
  the rows' masks of a banana box (`lda $EEC9,x`: $EE). After it: `tools/ccheck.py engine_programs --fuzz 60 --levels 35,58,48,40,47 --replays throw32,boss33,animal58`: "2 PASS ... 0 FAIL ... 161595
  comparisons"; kong_requests "0 FAIL" (level_left PASS, 4 calls); leave_by_reason "1 PASS ... 18432 comparisons"; world_bananas "6 PASS ... 212670 comparisons". The gap in the planted faults above is
  closed: the first read of the masks made into a read of the ROM is found over 12 levels and two replays (2 FAIL, 4 differences, plant6): from a box $44E0 pixels high on it reads the main memory behind the bank.
- `hook_walls`, 12-25 afternoon: `ASSUME(WallBank == 0x00FD)`, proposed by kongs. `$18AF` is written at $BB9C90 only, a constant, in the routine that sets this hook ($BB9C75, the only place that writes $9FAF
  to `$18B1`). `WallList` is not asked: the game has lists below $8000.
- The fourth read where nothing answers: `take_upload_time()` (c/world_draw.c), see docs/world_pictures.md.

## Open
$0781, $077F, $0771, $0773, $076F and $075E (upper bits); LevelFlags 0800; what `$1B57` picks; which game state $05E5 = 8 is.
