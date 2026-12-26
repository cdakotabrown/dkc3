# Things to collect, goal, bonus rooms, level sounds (area `items`)

Ranges: `$BBC800-$BBDFFF`, `$BEC873-$BEE9FF`, `$B9A641-$B9BFFF`, `$BFF000-$BFF09D`. C: `c/items_sound.c`, `c/items_collect.c`, `c/items_goal.c`,
`c/items_bonus.c`, names in `c/items.h`. What is not in C yet is listed at the end. "Probably" marks a guess.

## Jumps at the start of bank BB's part

`$BBC800` collect, `$BBC806` fly_to_screen_point, `$BBC809` approach_screen_point, `$BBC80F` mix_with_color, `$BBC812` bunch_gives, `$BBC815` letters,
`$BBC818` bunch, `$BBC81B` counted item, `$BBC81E` room prize, `$BBC821` mix_palettes_of_map, `$BBC824` counted item that stays. Area enemies ends five of
its types ($438, $43C, $440, $464, $468) by going on as one of these; the Kongs call $BBC806/$BBC809; $80870E, $808737, $B2DF25 call $BBC80F and
$B2F571 calls $BBC821.

## Object types of bank BB

| type | routine | C | what |
|---|---|---|---|
| $124 | $BBC82E | flagpole | the pole at the end of a level |
| $2A0 | $BBCA0D | flag | its flag |
| $148 | $BBCBB2 | gate | between its two sides the Kongs are drawn behind the scenery |
| $294 | $BBCCEB | letter | the four letters |
| $14C | $BBCFC0 | single_banana | a banana that is an object |
| $298 | $BBD015 | banana_bunch | a bunch |
| $154 | $BBD07A | banana_maker | makes the bananas of a bonus room |
| $150 | $BBD110 | bonus_banana | such a banana |
| $29C | $BBD1B9 | life_balloon | balloon that gives lives |
| $284, $288, $2A4 | $BBD24E, $BBD26A, $BBD29F | counted_item… | things counted at the top; $288 stays also far away, $2A4 moves first |
| $28C | $BBD2CB | room_prize | the prize of a bonus room |
| $290 | $BBD381 | shown_number | a number at the top that follows a counter |
| $2A8 | $BBD6D0 | room_clock | the clock and the task of a bonus room |
| $144 | $BBD97E | plate | a plate; standing on it starts a scene |
| $158 | $BBDB10 | maker_of_list | makes the things of a list as they come into sight |
| $15C, $2AC | $BBDBA5, $BBDD5F | column, column_top | a column that grows and shrinks, and its top that hurts |
| $160 | $BBDD96 | hidden_place | gives something when struck |
| $140 | $BBDF1D | sounding_place | a place that makes a level sound |

`tools/objtypes.py BB` also lists type $260 ($BBABFC); that one is the engine's.

## Collecting ($BBD42A)

`collect(kind)` counts what the object being run is worth and turns the object into the thing that flies to the top of the screen and shows the number
there: its routine becomes `$BBD578`. Table `$BBD4B7`, 16 bytes for each kind: routine to run first, address of the counter, amount, most, where the
number stands, the point to fly to, how long it stays, the sound.

| kind | counter | most | first |
|---|---|---|---|
| 0 | $05C9 | 99 | nothing |
| 1 | $05CF | 41 | bit $20 of the level's record ($0632 + level) |
| 2 | $05CB | 85 | with bit 8 of ModeFlags it becomes kind 5 |
| 3 | $05CD | 13 | nothing |
| 4 | $05D1 | 5 | counts $0603 |
| 5 | $05CB | 85 | adds 0 |

Kind 2 changes kind by writing the new record's address over the one it has pushed (`sta 3,s`). The routine pointer is left in `$1A`, and DBR is left
as $BB: both are compared, both kept.

The thing that was taken (`$BBD578`): state 0 it flies and the number comes down; 1 the number counts up every 8 frames; 2 both stay, then leave upwards.
Only one shows its number (CounterObject, $18DF). One more of the same kind hands its amount to it and goes; one of another kind waits.
**Kept as it is:** when CounterObject is 0 the original reads the "object" at address 0, the direct page.

The flight (`$BBD650`, `$BBD68C`): the object's place becomes a place on the screen (OBJ_VISIBLE = $8000); each step is an eighth of what is left, at
least half a pixel, the last pixel at once.

## Letters ($294)

A letter that is taken flies to its place in a row at the top. The object keeps four words (+5C…+62), one for each letter: low byte not 0 = found, high
byte = its y in the row. The letter taken last draws the row (LettersObject, $18DD). With all four, the row flies to the lives (`$BBCF16`, table
`$BBCFB0`) and a life is added. FoundLetters is $05D7; its bit $10 marks the balloon that is there only once.

## Bananas, balloon

A bunch that is taken gives a banana every 4 frames and blinks (`$BBD046`). The single banana (type $14C) loads the level's banana tiles and palette in
state 0. In a bonus room type $154 draws 32 numbers into a bag and makes one banana (type $150) after the other at the places they name; the banana blinks
when its time runs out (table `$BBD181`) and tells the maker when it is gone (`$BBD1AB`); the next one comes after 32 frames.

## Pole, flag, gate

The pole's step is the upper byte of its state (+39): it waits, is touched (message $40 from the Kong), raises the flag, and the level is left. It is
drawn as a rope of pieces whose numbers follow the flag's height (`$BBC982`). In level $32 (the race) the clock is compared with the best time at
$062F/$0630 (`$BBC897`). The flag's colours go from its own palette to palette $2B as it rises (`$BBCA33`), mixed by the console's multiplier
(`$BBCB7A`: (a·n + b·(32−n))/32 for each of the three parts). The second player has other colours ($1E further in the list).
The flag's state 0 does not exist: the table's entry is 0; the spawn script begins with state 1.

## Bonus room clock ($2A8)

It is the tens; a second object (spawn $10) is the units. State 0 chooses by the room's task: 2 only the clock, 3 beat all enemies (EnemiesToBeat
$051D), 4 and 5 take all bananas, 9 probably: beat all, then take the prize in time. State 6: over; the Kong is asked to leave (request $27 lost,
$28 won). Under 11 seconds it blinks, faster under 6, and the last ten seconds tick louder.

## Plate, list maker, column, hidden place

- Plate (`$BBD97E`): a Kong that lands on it with its middle over the plate starts a scene (SceneStart $15E8, SceneTime $15E2, 32 frames, level sound
  $22); a plate whose bits are set in PlateFlags ($04C2), or a Kong that has landed with another kind of animation, only puts the start off (5 frames,
  sound $23).
- List maker (`$BBDB10`): list of 8 bytes each (x, y, height, spawn script; negative x ends); one thing a frame at most; +5C has a bit for each made.
- Column (`$BBDBA5`): its height follows the y speed; the Kong that touches it gets the column and its box routine (`$BBDCE4`, `$BBDD25`); the lowest
  column moves the camera's lower limit (SinkingMaxY $189F, CameraMaxY $04BE).
- Hidden place (`$BBDD96`): struck (message $400), or landed on by a Kong in state $4F, it changes a byte of memory and a thing flies out (spawn $6E).
  A letter that was found already becomes thing 4.

## Level sounds ($BFF000)

`$BFF00C` looks a sound up: table `$BFF09D` has 89 lists of 3-byte choices (tune, sound); the first whose tune is the playing one ($08) is taken, the
last one (bit 7) by all others. `$BFF053` plays it, `$BFF078` holds it, `$BFF02E` plays it at once.
**Kept as it is:** `$BFF00C` ends with `plb`, so the flags its callers see are those of the bank number, not of the sound: the `beq` after the call at
$BED76B ("no sound") is never taken.

## Code that nothing reaches

| where | evidence |
|---|---|
| $BBCCAB-$BBCCEA | a table of three states at $BBCCA5 with no `jmp (…,x)` before it; no entry of the type table $BB8084 points there; never seen running |
| $BFF003 → $BFF02E | no `jsl $BFF003` found in the disassembly; never seen running |
| flag state 0 | table entry is $0000 |

## Entries for the disassembly

`cfg/entries.d/items.txt` names code that only a table or a stored address reaches ($BBD43D, $BBD517…$BBD570, $BBD578 and its three states, $BFF02E).
They need `make disasm` (the lead's).

## Bank BE: barrels and what a Kong carries (`c/items_barrels.c`, `items_cannon.c`, `items_carried.c`, `items_gauge.c`, `items_makers.c`)

The range `$BEC873-$BEE9FF`. Shared names and the calls into the Kongs' code are in `c/items_barrels.h`. Names are ours and say what the code
does; what a thing is in the game is a guess where it says "probably".

| type | routine | C | what |
|---|---|---|---|
| $030 | $BEC873 | pair_leader | makes a partner from the script at +6C (drawn with its attributes + 6), moves by its program and gives the partner its place; when it is away the partner's +6C is cleared, and a partner (state 2) goes when its +6C is 0 |
| $2B8 | $BEC8C8 | barrel_part | belongs to a barrel (+4A), probably its arrow; goes when the barrel clears +4A |
| $2B4 | $BEC8E0 | cannon | the barrel that shoots the Kongs, see below |
| $280 | $BED0ED | sinking_hold | a thing a Kong holds on to (message $40): it sinks a pixel a frame from its rest (+5E) down to +60 while held and rises again when let go; drawn at +2C, +32 |
| $034 | $BED196 | moving_barrel_picture | animation and movement program |
| $2E0 | $BED1A5 | flash_barrel | taken by a Kong: ShockTime ($CA) = +5C, the barrel bursts |
| $164 | $BED1CC | maker_around | every +5E frames a thing from the script at +64 at the next of eight places around it (table $BED229), +62 - 1 times |
| $2E8 | $BED249 | striking_thing | strikes with mask $240, message $20 |
| $2C8 | $BED2B3 | halfway_barrel | saves the half-way point; when the level began there it goes on as $BEDC07 in state 3 |
| $2C4 | $BED2FE | partner_barrel | sets the other Kong free |
| $2CC | $BED326 | thrown_partner_barrel | the barrel with the partner inside, carried and thrown; broken, the partner is free |
| $2C0 | $BED39A | thrown_barrel | the plain barrel that is carried and thrown |
| $2D0 | $BED558 | explosive_barrel | as $2C0, it explodes ($BED65A) on what it hits; struck by $200 it explodes at once |
| $2D4 | $BED68B | steel_keg | rolls on after the throw, is knocked away ($BED8A1), can be ridden (deferred $BED7C3, $BED843) |
| $2D8 | $BED9B6 | sinking_barrel | sinks under a rider: the upper byte of +6C counts down from the lower one |
| $2BC | $BEDC07 | start_barrel | the barrel a level begins in (also the half-way one): puts the Kong inside and lets it out |
| $2EC | $BEDD61 | gauge_barrel | the barrel the Kong flies, see below |
| $05C | $BEDF23 | side_flame | part of $2EC |
| $2F0 | $BEDF72 | main_flame | part of $2EC |
| $2F4 | $BEE086 | speed_picture | part of $2EC |
| $2E4 | $BEE0E3 | gauge_refill | adds +5C to GaugeRefill when a Kong touches it |
| $2B0 | $BEE17B | plain_barrel_picture | animation only |
| $170 | $BEE64F | maker_of_four | makes things of the kind +6C and keeps the last four, see below |
| $174 | $BEE844 | flag_switch | sets (state 0), clears (1) or counts (2) in the words at $7E9D5A, then it is gone for good; with an address in +60 only once the word there is +62 |

`$BEDADB` bursts a barrel: the place is forgotten, the block freed, and five pieces made (`$BEDAF7`, spawns $14-$1C). While the pieces are made the
freed block has type 1, so that it is not taken. `$BED279`/`$BED25E`/`$BED28A`: a thing whose movement program moves a place of its own (+2C, +32)
while the thing stays where it is drawn.

### The shooting barrel ($2B4)

No animation and no kind numbers: +06 holds flags (the loop copies them to $6A): $0008 it does not move while empty, $0010 a fixed hit box
(number $13), $0100 it shoots by itself, $0400 only when the level was entered by +1C, $0800 the level begins inside it, $2000 it shoots at
once. +40 is the first of 16 pictures, +48 the angle ($10000 a full turn; the upper byte chooses picture and flips: tables $B9B598, $BECFD0,
$BECFF0), +44 what is added to the angle each frame, +46 the two angles it turns between, +5A two movement kinds (lower byte with a Kong inside,
upper byte after the shot; eleven kinds, table $BECC1A: wait, turn, swing, follow the Kong's x, rise or sink to a height, point by chance from
table $BECE7D, ...), +4C upper byte the animal it turns the Kongs into, lower byte how the level is left by it, +36 the shot's speed (0: it does
not shoot but leaves the level or changes the Kongs), +4A its part (the script's address first, then the object).

A Kong that touches it asks to get in (request $1A the active one, $19 the other; `$BED010`); the Kong's code then calls `$BED09F` or `$BED0C6`
through the request's pointer. States: 0 set-up, 1 empty, 2 the Kong gets in, 3 moves, 4-8 turning and waiting, the shot (`$BECA67`: only when
the angle is within $400 of one of eight directions; request $1B), 9 trembles before it shoots itself (`$BEDD39`), 10 bursts, 11-12 leave.
The picture runs ahead of the Kong (`$BECF10`: by the two bytes of +58, or along the angle).

Quirks kept: `$BECF1F` reads its argument from below the stack pointer (`lda $00,s` after `pha`), so the lower byte counts for x.
`$BECBDF` does not ask whether +4A is an object: when the part could not be made the script's address is still there and its "fields" are
read and written in bank 0. After the tests for a Kong and for being away the barrel is read from CurObject again, and those can leave another
object there (seen with invented flags, level 47): then that one's part is moved.

### Carried things ($2C0, $2CC, $2D0, $2D4, $2D8)

They share a table of states ($BED3A5): 0 lies there until picked up (`$BEDB77`: message from the Kong; `$BED907` reads it), 1-3 in the hands
(`$BEDBBC`: at the Kong's place shifted by CarryX, CarryY, drawn before or behind it; it breaks on what it hits, message 8), 4 thrown (message
$10; a wall breaks it), 5-6 in water (`$B88096`, `$B88099`, `$B880AE`, the Kongs' code that lets a thing bob: its step is +62, 0 to 5; a rider is
carried by a deferred call), 7 falls from above. `$BED8E7` asks whether it is above the water (WaterY $050F). Others call `$BEC036`
(message), `$BEC033` (picked up), `$BEC02D` (follow the hands), `$BEC039`/`$BEC03C` (does it hit).

### The barrel with a gauge ($2EC) and its parts

Probably the rocket of the last levels (level 76 holds it; random play really gets into it there). State 0: only when the level was entered by
+5C; a seat is made (spawn $4E). 1: waits for a Kong as $2B4 does, but the active Kong's request calls `$BEDECA`: the Kong is put into the
barrel, becomes the active one and gets state $3C; a picture (type $2F4, spawn $56) shows its speed. 2: until both are inside; then +6A says
how full the gauge is: bit 15 set → GaugeLevel ($18E9) = the rest with its bytes exchanged, else GaugeRefill ($18EB) = +6A and GaugeLevel = 1.
3: when the seat is gone the main flame (type $2F0, spawn $50) and two side flames (type $05C, spawns $52, $54) are made. 4: the barrel is where
the Kong is; each part is at its owner plus two signed bytes (+58 x, +59 y; `$BEE05D`). 5-8 (never played): the parts go, a new seat, the Kong
is asked to leave (request $1C).

The side flames burn while the barrel's count for their side runs (+62, +66), with sound $0769 when they begin; the main flame grows by $80 a
frame up to +62 while the barrel's +5E runs (sound $056A) and shrinks to +60, or to nothing while GaugeLevel is 1 (sound $056B otherwise); a
flame that is out strikes with mask $40, message $120. A struck main flame pushes the barrel (+$3C frames, at most $5A; never played).
Type $2F4 chooses one of nine pictures by the Kong's x and y speed (below -$30, up to $30, above; table $BEE0CD, counted from the picture at
$B9B743).

Quirks kept: in state 2, when the Kong fell in without a request (its state $1C, `$BEDEF7`), the original goes on with Y = the new picture
instead of the barrel, so that one's state and +6A are used (never played). `$BEE05D` does not ask whether there is a part: with 0 the place
goes to $12 and $16 of the zero page.

### The maker of four ($170)

+2C, +2D, +32, +33 are its region around it in 8 pixels (left, right, up, down; $100 more to the left and up). While the region is on the screen
or it still holds something it runs; else it sleeps (`$BB85A3`). Every (lower byte of +60) frames it makes a thing of kind +6C at its own
place (and a puff, spawn $76; sound $0628). The new thing's place flags are $0F | its maker's block number << 8: the away test "held" of the
engine (docs/objects.md), the number by the console's divider ((block - $080A) / $6E). The newest stays in +4C until it is carried or is +62
pixels away; then the four move up. When the two bytes +5E, +5F add up to the number held, the maker is full; with +5E ≥ $100 (never played)
the thing at place +5E gets the routine `$BEE821` instead of its type's and blinks away.
`$BEE83D` (others call it): sound $0766 when its voice is free.

## The end of bank BE: what a level's start makes (`c/items_fall.c`)

No level's list holds these three types; the level's speciality (`$0760`, table `$BB9C06`, area world) makes them when the level is loaded:

| type | routine | made by | in levels |
|---|---|---|---|
| $168 | `$BEE189` following_ground | `$BB9D44` (speciality 7): spawn $5A in level 46, $5C in level 114, $5E otherwise | 46, 114, 115 |
| $16C | `$BEE2C7` falling_list | `$BB9CBE` (speciality 13, and speciality 4 `$BB9C75`, which runs on into it), spawn $70, only if the level's variant (`$0793`) has a list in `$FF5F52` | 58 (speciality 4, variant $0C), 124, 125 |
| $2DC | `$BEE58C` falling_thing | the list (spawn $72, `$BEE55B`), one a frame | 58, 124, 125 |

Found by `grep` of the listing for the spawn numbers (`ldy #$005A` and so on) and by reading the 256 level records for the two specialities
(the reading is not kept; build/scratch/items/script_fields.py and scripts_of.py give the spawn numbers of a type). (scripts_of.py also names a spawn
number $8E6 for type $168: that is the middle of the script of $5C read as an entry, no number that anything uses.)
All three were played by the random play of these levels; ccheck there has real
calls of each.

- **$168, the ground that follows** (states 0-2): it stays at the active Kong's x; its y comes from a table by the entrance (address in +6C,
  bank of the constants) and then moves by its program around its own place. Each frame SinkingMaxY = its y - $C8, +2C = the Kong's x +
  `$18A1` - `$18A5`, +58 = ($1F - `$18A7`) * 256, it is drawn, and a deferred call (`$BEE264`) lets the Kongs stand on its box $11. In one
  column of the sinking camera (`$18A7` = $1B, below `$18A3`) it makes a thing (spawn $BC) at each x of the table `$BEE2BD` that is near the
  screen. State 1: when the active Kong is below it (or the other one, while the thing has +3A bit $20), and `ShockTime` is 0, the Kong
  gets request $23 (not while GameFlags has $2000) and the thing waits $78 frames in state 2, then goes back to 1 once the Kong's data +16
  is 0. In these levels `$18A1` (LowestColumn in the column's code) is a number, not an object.
- **$16C, the list of falling things** (states 0, 1). The level's list in bank $FF: groups of n things: word n, top, bottom, then 8 bytes a
  thing (x, y, the line below which it bursts, speed in 1/256 pixels a frame); the x of the first and of the last thing are the group's left
  and right edge; a 0 ends the list. State 0 notes each group in five rows of 11 words at `$7E9882` (left, right, top, bottom, address),
  kept sorted by the left edge (`$BEE31C`), with $FFFF behind the last. State 1, each frame: while no thing of the chosen group has an
  object, the group whose edges lie in a frame around the screen is chosen (`$BEE3C9`; when it is another one, its things are copied into
  records of 16 bytes at `$7E98FA`: x, part of x, y, speed, burst line, height of the group, bottom, object); every thing falls by its speed and
  comes back at the top below the group's bottom (`$BEE4A5`); and one thing without an object that is near the screen, but not on it, and above
  its burst line gets an object (`$BEE4E9`).
- **$2DC, a falling thing**: +5C is its record. It moves by its program around its own place, the Kongs stand on it (deferred `$BEE5D7`), and
  it holds the level's sound $1E while it is inside a frame around the screen. Outside that frame it is removed (the record is free again);
  below its burst line it bursts into the barrel's pieces with sound $060C.
- **`$BEE919` (others call `$BEC048`: the enemies' `$B69364`, `$B696EE`), a platform that is ground under a Kong only.** +5C is the height
  where it rests, +5E how far from it it still counts, +68 a pause. Its fixed box 5 becomes the edges of Platform1 (+4C to +52, +3A bit
  $1000) unless it is not Platform1 yet and a Kong's x is inside the box. A Kong that touches it (KongContactOne with $455) is thrown up:
  request argument 1 = (the box's top - the Kong's y) * 16, argument 0 = $0180 or $FE80 by its sign, and 15 frames pause. A request $14 is
  first asked as $15.
  **Bug kept:** with GameFlags $4000 clear, +3A bit $20 set and the other Kong's x left of the box, the original tests the same again for
  ever (`bcc` back to the test at `$BEE953`). The C has an ASSUME there; play never got there. `$BEE9D9-$BEE9F4` behind the routine is a copy
  of its tail that nothing reaches.

#### The list of level 58 fills its rows exactly (quirk, kept)

The five rows at `$7E9882`, `$9898`, `$98AE`, `$98C4`, `$98DA` have 11 words each. The lists of levels 124 and 125 have one group;
the list of variant $0C (level 58) has 11 groups. State 0 of `$BEE2C7` writes $FFFF behind the last left edge with `sta $7E9882,x`,
which with 11 groups is the first word of the next row (`$7E9898`, the first group's right edge after sorting). `$BEE3F1` walks the
left edges until one is at or right of the camera's right edge and so ends at that $FFFF. The C writes and reads the rows the same
way, without a limit of its own. Until 2026-12-25 the C had `ASSUME(x < 0x16)` there, which play in level 58 (seed 1, frame 1329 of
the own build) broke: the earlier scan of the levels had looked for speciality 13 only and missed that speciality 4 reaches the
same code. Two more things came out when level 58 was compared: `lda [TextAt],y` at the end of a bank (the C now reads the two
bytes singly, each wrapped at 24 bits), and an invented list address whose things would lie beyond bank $FF's end (bank 0, the
stack page): ASSUME in note_group(), reason there.

Check of 2026-12-25 after this: `tools/ccheck.py items_fall --fuzz 60 --levels 58,124,125,46,41,114,115,76`: "6 PASS, 0 FORCED,
0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 6 routines; 8 runs, 0 broken; 131010 comparisons; 247 of 247 instructions run".
`NATIVE_POISON=1 tools/playcheck.py --only items`: levels 58,124,125,46,114,41 seed 1 and replays itemva, itemvc: "9 of 9 plays
identical, 4273 fingerprints, 43829 calls of C, 0 places where the game itself breaks an ASSUME"; levels 58,45,115 seed 3 and
seed 4: "4 of 4 plays identical, 2100 fingerprints, ... 0 places where the game itself breaks an ASSUME" each. Planted fault (the $FFFF not written when it falls into the next row), level 58: "FAIL ... falling_list: ... 31 differences"; taken out again. Published 2026-12-25 02:38. ccov not measured
again after this change (no new condition besides the ASSUME).

## The step of the bobbing (+62) and `bob()`

`bob()` (`$B88099`, the Kongs' `$B8E5B3`) jumps through a table of six by +62 of the object being run. The reasons why it is below 6 stand
beside the ASSUME in `c/items_barrels.h`: the swimming states are entered only behind `start_bob()` (the types' own code; the spawn
scripts of types $2C0, $2CC, $2D0, $2D4, $2D8 start in states 0, 4, 5, 7, 9 and write none of +61 to +63; the constants give state 4 or $A
after a throw or a drop), the steps keep it in 0 to 5, and of the 203 instructions of the game that write +61 to +63 none was found that
reaches a swimming barrel from outside. Not shown: for the 112 that index with the register the routine was entered with, the callers were
not all read; and writers of the state (+38) from outside were not looked at. Without the ASSUME the check fails with invented steps
(4 routines FAIL, 148 differences): the original leaves through the stack then.

## Checks (2026-12-25, the state that is published)

Published (`make publish AREA=items`, exit 0): `c/items.h`, `items_barrels.h`, `items_barrels.c`, `items_bonus.c`, `items_cannon.c`,
`items_carried.c`, `items_collect.c`, `items_fall.c`, `items_gauge.c`, `items_goal.c`, `items_makers.c`, `items_sound.c`: 95 routines
(`tools/progress.py`: "items 95 routines 5545 instructions 13316 bytes").

- `tools/results.py items`: "0 of 95 routines with a register or flag that callers read and the NATIVE line does not name"; `--pushed`: no
  FAIL. No caller known (called through a stored pointer or deferred): other_kong_gets_in, the four note_riders_*, following_ground_riders,
  falling_thing_riders, kong_gets_into_gauge_barrel, play_level_sound_at_once.
- Every check once more with the last sources and a measured build (build/scratch/items/final_cov.sh, results in final_cov.txt): 43 runs of
  `tools/ccheck.py --fuzz 60`, **0 FAIL in each**. The lines of the main runs:
  - items_collect (levels 37,41,81, replays itemva,itemvc,itemb,itemve): "10 PASS, 1 FORCED, 7 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 18
    routines; 7 runs, 0 broken; 95074 comparisons"; planted K10A,KDE8,S7E,S80 (levels 81,37): "12 PASS, 3 FORCED, 3 THIN, 0 WEAK, 0 FAIL, 0
    NODATA of 18 routines; 2 runs, 0 broken; 99820 comparisons". THIN after both (no real call): letter_to_lives, counted_item_that_stays (type $288, no
    script makes it), room_prize (it had 90 real calls on 12-24; the room must be won). The same plants in level 41 end the run (`cop` at $B9FC81), so 37 was taken.
  - items_sound (levels 41,37,81,48,76): "1 PASS, 1 FORCED, 2 THIN, 1 WEAK, 0 FAIL, 0 NODATA of 5 routines; 5 runs, 0 broken; 11676
    comparisons; 117 of 117 instructions run". WEAK level_sound (4 real calls that change nothing), THIN the two play_* that no play called.
  - items_bonus (levels 81,41,40,68,80,89, replays itemva,itemvc): "5 PASS, 4 FORCED, 2 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 11 routines; 8
    runs, 0 broken; 60212 comparisons"; planted S2A,S5D2,SA3C,S30,K92 (levels 114,41): "10 PASS, 0 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 0 NODATA
    of 11 routines; 2 runs, 0 broken; 95743 comparisons". The columns and the list maker have real calls only when planted.
  - items_fall (levels 46,114,115,124,125,41,76, nothing planted): "4 PASS, 2 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 6 routines; 7
    runs, 0 broken; 68615 comparisons; 247 of 247 instructions run". FORCED: the two deferred calls.
  - items_goal (planted KC2,KC4, levels 41,37): "4 PASS, 0 FORCED, 3 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 7 routines; 2 runs, 0 broken; 68370
    comparisons"; the gate planted (K11A,K11C,K11E, level 53): priority_gate PASS, 3837 calls, 892 compared (levels 53,54,55 and itemvd do
    not get to a gate by themselves). THIN still: mix_palettes_of_map, mix_with_color (no call in any play).
  - items_barrels (planted, levels 48,46): "10 PASS, 2 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 12 routines; 2 runs, 0 broken; 89117
    comparisons". items_makers (planted, levels 41,62): "2 PASS, 2 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 4 routines; 2 runs, 0 broken;
    36166 comparisons".
  - items_carried (13 kinds planted, levels 51,52): "8 PASS, 7 FORCED, 2 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 17 routines; 2 runs, 0 broken;
    138677 comparisons". THIN start_barrel (kind $472 planted ends the run) and carried_message_far.
  - items_gauge (planted, levels 76,77): "5 PASS, 0 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 6 routines; 2 runs, 0 broken; 88185
    comparisons; 257 of 257 instructions run". items_cannon (planted K366,K368, levels 48,47): "3 PASS, 6 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0
    NODATA of 9 routines; 2 runs, 0 broken; 38091 comparisons; 380 of 384 instructions run".
  - Planted states (`PLANT_FIELDS`, one run each, all 0 FAIL): the shooting barrel's movement kind 10 in state 1 with four settings
    (`2B4@1:5A=0A0A:48=F000:68=0:46=00FF:g6A=0` and three more), kind 10 with a Kong inside, the ends of kinds 1 and 2, kinds 6 to 9, the shot
    with and without priority, state 4, state 11, state 0 with a part; the main flame's state 1 with an owner that burns, one that does not,
    and none; the gauge barrel's state 2 with a Kong that falls in; the steel keg's landing; the start barrel's states 0 to 3 (as any object,
    `FFFF@n`); the pole's steps 1 to 4.
- `tools/ccov.py show build/items items -l -w` after these 43 runs (build/scratch/items/ccov_final.txt): "13 of 2369 lines never run in a
  comparison; 50 of 522 lines with a condition never went every way". Never run: items_cannon 0 of 361, items_barrels 0 of 86, items_goal 0
  of 179, items_makers 0 of 117; items_gauge 1 of 217 (a `return` behind a switch that always returns); items_carried 1 and items_sound 1
  (both a `default:` with an ASSUME); items_fall 2 of 242 (the choice between two groups on the screen at once, lines 152-153);
  items_bonus 4 of 308 (the hidden place of state 0 when it is struck, and the pieces when it gives nothing); items_collect 4 of 395 (the room's
  prize when a Kong takes it, lines 562-568). Those lines are read, not checked.
- `tools/playcheck.py --only items` with NATIVE_POISON=1 and these sources: levels 46,114,115,124,125,41,76 and replays itemva,itemvc,itemb:
  "11 of 11 plays identical, 4985 fingerprints, 57668 calls of C, 0 places where the game itself breaks an ASSUME"; levels
  51,52,48,47,81,37,68,80,40,62,77 and replays itemve,itemvd,itemvf,tkt,top,boss33: "18 of 18 plays identical, 11426 fingerprints, 47618
  calls of C, 0 places where the game itself breaks an ASSUME".
- Planted fault in items_fall (kong_platform, `>=` → `>`): "4 differences", FAIL; restored.
- Lockstep, `tools/pclockstep.py --scenario itemc,itemvc --exe build/items/dkc3_headless`: itemc "OK 3311 logic frames identical", itemvc
  "OK 4162 logic frames identical", "2 of 2 runs identical". **The FAIL of itemc reported before ("first difference at logic frame 1695 ...
  W00C0:29/51") was the program file**: that run had no `--exe` and so took build/pc/dkc3_headless, which is of 13:49 on 12-24 and older
  than the step in pc/src/main.c (18:59) that loads level 41 before a room (level 81 is a room), as the probe does. Frame 1695 is the jump
  into the level: the old program goes to 81 at once, Mesen to 41. Repeated with the old file: the same FAIL; with a present build: OK.
  Neither the scenario nor the probe nor the present program is wrong; build/pc is stale (`make -n pc` wants to build it).

What the checks of this day found in the C that was published before (all fixed, all only with invented values or planted things):

- items_bonus, growing_column state 2: the original clears bit 7 of `$0777` (LevelFlags2), the C cleared it in `$0775`. Never played.
- items_bonus, maker_of_list: after the spawn the original reads the entry again through `[$1A]` with the bank it has just read again from
  `$6C`; the C used what it had read before (132 differences with a list maker planted).
- items_bonus, growing_column state 1: the lowest column is read with `lda $16,x`, that is in bank 0 with a 16-bit sum; the C had an
  ASSUME that it is an object. In the levels of type $168 `$18A1` is a number, and a column planted there broke the ASSUME in play.
- items_cannon, state 4: the buttons are read with `lda $0002,y` through the data bank; with ActiveKongData = $FFxx (invented) that is the
  next bank's low memory. Found by the planted states (3 of 15 runs FAIL before the fix).
- Shapes in the stack page: a box whose shape lies at $00F9-$01FF is made of return addresses, which the C does not have. `load_own_hit_box()`
  (items.h) and `place_struck()` (items_bonus.c) have an ASSUME for it now (the engine's C has the same in shape16(), but the original is
  called here for the registers it leaves).
- bonus_banana: 8 differences in replay itemvc with `$186B` (what a Kong carries) = $01EC and an animation $53 that is none of a banana's:
  the animation's routines of bank $B9 then write the "carried object" in the stack page. Not this routine's code; it has an ASSUME that
  `$186B` is 0 or at least $0200, with this reason. The same can meet every routine that calls `animate()`: an ASSUME in the engine's or
  anims' C at the place that writes the carried object would be the right place (told to the lead).

Why items_collect reached none of its own code in levels 64,67,45,80,82 ("1 PASS, 2 FORCED, 14 THIN, 0 WEAK, 0 FAIL, 1 NODATA"): the random
play does not get to the things there. Level 64: the camera stays at x 512 from logic frame 1500 to 2100 (the Kong at x 656-671), the
nearest thing of the list is at x 896. Level 67: the play has left the level by logic frame 1800 (levels 2, then 1). Level 45: `played.py`
"520 level frames ... last mode $B4B179" (the map). 80 and 82 are rooms without these types but the prize, which is taken only at the end.
(build/scratch/items/where.py prints this.) Levels 37,41,81 and the replays are the ones to use.

## Checks of 2026-12-24 (earlier state, kept for the causes)

Published (23:5x, `make publish AREA=items`): `c/items.h`, `items_barrels.h`, `items_sound.c`, `items_bonus.c`, `items_goal.c`, `items_collect.c`,
`items_barrels.c`, `items_cannon.c`, `items_carried.c`, `items_gauge.c`, `items_makers.c`: 89 routines.

- `tools/results.py items`: "0 of 89 routines with a register or flag that callers read and the NATIVE line does not name"; `--pushed`: no FAIL.
  No caller known (called through a stored pointer): other_kong_gets_in, the four note_riders_*, kong_gets_into_gauge_barrel,
  play_level_sound_at_once.
- `tools/ccheck.py <file> --fuzz 60` with native.c of 21:10, outputs in build/scratch/items/. "planted" = with things made near the Kong every
  50 frames by a test program (build/scratch/items/t.sh, pl.sh: native.c plus PLANT, taken over from the enemies' scratch tool; K = kind of
  the levels' lists, S = spawn number; scripts_of.py lists the numbers of a type):
  - items_collect (levels 37,41,81, replays boss33, itemva): "10 PASS, 2 FORCED, 6 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 18 routines; 5 runs, 0
    broken; 64169 comparisons". THIN: letter_to_lives, single_banana, counted_item, counted_item_that_stays, counted_item_that_moves,
    shown_number: types $14C, $288, $290, $2A4 are in no level's list.
  - items_barrels (levels 48,46, planted K260,K270,KB32,KCFE,K25E): "10 PASS, 1 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 12 routines; 2 runs,
    0 broken; 89422 comparisons". THIN: plain_barrel_picture (type $2B0, only made by others). partner_barrel: 1214 calls, 858 compared.
  - items_cannon (levels 48,47, planted K366,K368): "3 PASS, 6 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 9 routines; 2 runs, 0 broken; 38091
    comparisons; 380 of 384 instructions run". FORCED: the helpers that only the barrel itself or the Kong's request calls.
  - items_carried (levels 51,52, planted K45C,K464,K468,K46E,K268,K372,S1E): "9 PASS, 7 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 17
    routines; 2 runs, 0 broken; 132783 comparisons; 1060 of 1089 instructions run". THIN: start_barrel: random play begins no level inside a
    barrel, and planting kind $472 ends the run (`brk` at $B805AF). Without planting only thrown_partner_barrel is called at all
    (levels 51,52,47,58,48,46: "1 PASS, 9 FORCED, 7 THIN").
  - items_gauge (levels 76,77, not planted): "4 PASS, 0 FORCED, 2 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 6 routines; 2 runs, 0 broken; 35893
    comparisons"; planted K62,S52,S50,S56,K64,S54,K5E in level 76: "5 PASS, 1 FORCED, 0 THIN, 0 WEAK, 0 FAIL". The request's routine
    $BEDECA has no real call (FORCED/THIN).
  - items_makers (levels 41,62, planted K70,KA,KC,KE): "2 PASS, 2 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 4 routines; 2 runs, 0 broken;
    36166 comparisons". FORCED: blinks_away and sound_766_if_free, never called in play.
  - items_sound, items_bonus, items_goal: as at 20:5x (unchanged files): 0 FAIL each; goal's NODATA mix_with_color is still open.
- `tools/playcheck.py --only items` with NATIVE_POISON=1: levels 51,52,48,47,46,58,37,41 and replays itemva,tkt,top,boss33: "13 of 13 plays
  identical, 9095 fingerprints, 39226 calls of C, 0 places where the game itself breaks an ASSUME"; levels 76,77,51,52,48,47 and itemva,boss33:
  "9 of 9 plays identical, 6372 fingerprints, 25445 calls of C, 0 places ..."; levels 41,68,73,62,42,76 and itemva,itemvc: "9 of 9 plays
  identical, 4273 fingerprints, 53069 calls of C, 0 places ...".
- One planted fault in each new file, found: cannon (shake_before_shot, $12 → $13: 1 difference in 11962 invented calls), carried (swims,
  `>= 2` → `> 2`: 34 differences), gauge (speed_column, `<` → `<=`: 90), makers (the timer's compare: 2 differences). Two of the four were found
  by one or two calls only: a PASS of these files is weak evidence for the rarer branches.
- Lockstep against Mesen (`tools/pclockstep.py --scenario`): itema "OK 3385 logic frames identical", itemva "OK 5575", itemb "OK 3128 logic
  frames identical", itemvb "OK 5569", itemvd "OK 6398", itemve "OK 5244", itemvf "OK 5256" ("4 of 4 runs identical"); itemvc has a replay.
  itemc: "FAIL first difference at logic frame 1695: low WRAM ... 1 bytes differ (original/program): W00C0:29/51": LevelNumber, so the two
  sides are in different levels (41 and 81): solved on 12-25, see above (a stale build/pc, not the scenario).
- `tools/ccov.py show build/items items` after the checks above with a measured build (planted runs through build/items/cov/plant_exe, and
  the barrel's movement kinds 6-10 and its shot planted as states, `PLANT_FIELDS=2B4@3:5A=0808` and so on): items_barrels 0 of 86 lines never
  run, items_makers 0 of 117, items_carried 4 of 437 (a sound of the steel keg, the Kong's state after the start barrel), items_gauge 10 of
  217 (the main flame's state 1, which nothing made), items_cannon 10 of 359: the choice of a direction by chance (movement kind 10,
  `point_by_chance`) and the end of kind 7 were never run by any comparison; that C is read, not checked. `-w` lists 25 conditions of the four
  new files that went one way only (build/scratch/items/ccov_show2.txt).

Causes that cost time (all three were reads of something the original reads again):

- $164: the table $BED229 is read through the data bank, and `move_by_program()` can leave $B9 there (invented values of the program). This is
  probably why the first C of $164 differed.
- $030 and $2B4: CurObject is read again after a spawn, after the test for a Kong and after the test for being away; those can leave another
  object there. This is probably why the first C of $030 differed (1 difference in 37530 invented calls). The same in state 0 of $2B4
  was found only with a planted state (1 difference in 12760).
- A build keeps the other areas' C as it was staged: a difference "hardware write 4 of 24/16" of thrown_barrel was engine_spawn.c of an hour
  before; `make pc` again took the published one, and it was gone.

Open differences, all with invented values only:

- room_prize `$BBD2CB`: solved by engine_anim.c of 22:21 (90 calls, 69 compared, 6331 invented, 0 differences).
- flagpole `$BBC82E`: solved. The differences (a Kong's animation, "NOT WRITTEN BY THE C: W0040, W0041") were neither in `move_by_program()`
  nor in the Kongs' `$B8807E`, as written here before, but in step 0: the level's record is read with `lda $0632,x` through the data bank $BB,
  and with a level number that is none (invented $E9xx) that is the bank's ROM, while the C read memory. `record_read()` in items_goal.c
  reads as the original does. After it: replays itemb,itemvb,itemvd,itemve,itemvf,itemvc "0 PASS, 2 FORCED, 5 THIN, 0 WEAK, 0 FAIL";
  with poles planted near the Kong (KC2,KC4, levels 41,37): "4 PASS, 0 FORCED, 3 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 7 routines; 2 runs, 0 broken;
  64383 comparisons; 287 of 337 instructions run": flagpole 6988 calls, 1805 compared. Each step also with its state planted
  (`PLANT_FIELDS=124:38=0100:3C=40`, `...0200:46=5`, `...0300:60=0`, `...0400`): PASS, 0 differences each (pp_flagpole.txt is the last).
  THIN still: mix_palettes_of_map, mix_with_color (no real call in any play; 518 invented, 490 impossible), priority_gate.
- The visit rule (build/scratch/items/rule_visit.lua) loses the Kong in level 41 at logic frame 3037 (a place at y $B74), so it reaches few places.

## Repaired on 2026-12-25 after a wide run with invented values
`tools/ccheck.py items --levels 35,58,40,84,37 --replays toa,animal58,boss33 --fuzz 60`: "31 PASS, 47 FORCED, 34 THIN, 2 WEAK, 0 FAIL, 2 NODATA of 116 routines" (it had 4 FAIL). None was seen in play:
- `cannon`, `show_direction`: `lda f:table,x` with an index that leaves the table reaches places where nothing answers. The byte read there is the operand's bank ($B9), not the bank of the sum (`far_word()`).
- `falling_list`: the same for the list's address ($FF) and for the list itself (the pointer's bank byte, `list_word()`).
- `banana_bunch`: an invented place in the script made a bunch of bananas drink (the elephant's $B9B22F) in a level without water walls; the original's search has no end there and runs into the registers.
  Not the bunch's fault: the script reader asks for it now (`drink_places_end()` in c/anims_animals.c, used in c/engine_anim.c).
- `flagpole`: `lda $0632,x` with an invented level ($2Bxx) reads where nothing answers, twice the operand's $06 (`record_read()`).

## Not in C yet

Nothing of `$BEC873-$BEE9D8`. The jumps for other banks ($BBC809-$BBC826, $BEC02D-$BEC04A, $BFF000-$BFF00B) are in c/items_entries.c. `$BEE9D9-$BEE9F4` is not reached by anything. `$B9A641-$B9BFFF` is area `anims` now, not this one.
