# Enemies and what belongs to them: $B68000-$B6FFFF
C: c/enemies.h (calls into other areas, shared memory), c/enemies_shared.c (helpers), c/enemies_steps.c (89 animation steps), one file for each group of types (table below).
125 types of object: enemies, platforms, buttons, the Koin, two bosses, parts of other areas' bosses, items, lines of text. How objects run, move and touch: docs/objects.md.

Units as in docs/objects.md. How it was found: read from the code; what each type looks like was not compared with pictures, so all descriptions of what something is in the game are "probably"
unless they follow from the code alone. What the checks see and do not see: docs/acceptance.md.

## How a type's routine works
The loop enters it with Y = the object and X = A = state * 2. Almost all begin with `jmp (table,x)` and end with `jml [$04F5]`; many end by jumping to one of these:

| address | C | does |
|---|---|---|
| $B685E6 | `run_animation()` | the next picture |
| $B6F231 | `leave_or_animate()` | goes when it is away from the picture (as its place says), else the next picture |
| $B6BF79 | `remove_or_animate()` | the same, but by a fixed rule for things made in play |
| $B6F27D | `remove_object()` | is gone |
| $B6878B | `be_beaten(state, animation)` | counts EnemiesToBeat down, starts the last animation; from the next frame `beaten_flies()` |

The usual state of an enemy: was it struck (`was_struck`), does its box touch a Kong (`touch_kong(how)`; the answer: nothing, beaten, the Kong is hurt, beaten from above), move, animate.
`how` holds a few bits for each kind of attack. Who wants something of a Kong asks with `ask_kong_action(number)`; the details lie in $17CA (X speed), $17CC (Y speed), $17CE.

Things that carry somebody work in two steps: the type's routine moves the platform and puts off a second routine (`defer_call`) that runs when all objects have run and looks who stands there.
The place with the bend is kept apart from the picture's (`split_place()`: +2C, +32).

## Types
"Where": levels (hexadecimal, the first six) whose list holds it, or the code that makes it. "open" = nobody was found (numbers that are computed or lie in lists).
What +5C-+6C mean for each type: in the comment above its C.
<!-- types -->
| type | $B6 | C | file enemies_ | what it is | where |
|---|---|---|---|---|---|
| 000 | 8057 | `idle_thing` | shared | nothing | open |
| 008 | 8073 | `short_animation_2` | shared | an animation that ends by itself | open |
| 00C | 807A | `short_animation_3` | shared | the same | open |
| 014 | E263 | `falls_to_height` | parts | gone at the height $16D-$175 | made at $B5F52B |
| 018 | E290 | `flies_and_bounces` | parts | flies to a place, bounces off, falls | made at $B5F54B |
| 01C | E2E7 | `falls_for_time` | parts | falls for a time | made at $B5F702 |
| 020 | E5CC | `thrown_thing` | parts | thrown at the Kong | made at $B5F744 |
| 024 | E5EC | `bouncing_thing` | parts | thrown, bounces between walls | made at $B5F776, $B5F7A3 |
| 028 | 8D2C | `leaves_at_once` | swarm | leaves at once | open |
| 040 | 9FD0 | `missile` | hopper | thrown thing, bounces off | made at $B6F940 |
| 04C | CCB3 | `only_shows` | deep | is shown | made at $B6E567 |
| 060 | 806C | `short_animation` | shared | the same | open |
| 064 | 806C | `short_animation` | shared | the same | open |
| 090 | E828 | `stays_with_other` | parts | stays with another object | made at $B5C4EF |
| 0B8 | B240 | `bomb` | carried | the bomb | made at $B6B225 |
| 0C4 | ED4E | `drifting_platform` | parts | wide platform that goes sideways | open |
| 0D0 | 9FAC | `repeater` | hopper | starts its animation again and again | levels 30, 5A, 5B |
| 0D4 | 8D33 | `swarm_maker` | swarm | makes the swarm | open |
| 0D8 | D425 | `boss_part` | boss | one of its ten parts | made at $B2F730, $B6CD11 |
| 0E4 | C7F3 | `item_for_row` | item | flies to its place in the row when it is taken | open |
| 0E8 | D864 | `water_boss` | waterboss | boss that spits water | levels 1F |
| 0EC | BDFD | `shot` | shooters | a shot | made at $B6BD17 |
| 100 | 950D | `wheel` | wheels | wheel | levels 29, 58, 59 |
| 104 | EE51 | `text` | text | a line of text | open |
| 11C | EA44 | `leaves_to_height` | parts | goes when it is at a height | made at $B5BF0E |
| 128 | 8057 | `idle_thing` | shared | nothing | open |
| 138 | 805A | `standing_thing` | shared | only stands there | levels 4B, 3C, 35, 2C, 31, 28 ... |
| 178 | 847B | `pursuer_place` | walkers | sends the pursuer after the Kong | levels 32 |
| 17C | 9473 | `wheel_set` | wheels | a set of wheels | levels 29 |
| 180 | 9465 | `wheel_sets_keeper` | wheels | from here on the sets stay as they are | levels 29 |
| 188 | 9735 | `sky_thing_maker` | hopper | sends things through the picture, sets the haze | open |
| 18C | 9945 | `pair` | pair | leader of two that jump in turn | levels 4B, 49, 4A, 9D, 9B, 9C |
| 190 | A05C | `koin_place` | koin | place of the Koin | levels 1A, 1B, 1C, 25, 26, 27 ... |
| 194 | E66D | `standing_place` | parts | place to stand on, without a picture | made at $B59193 |
| 1E8 | CCB6 | `barrel_boss` | boss | boss of barrels | made at $BB9CE3 |
| 1F0 | ADFC | `diver_maker` | fighters | makes divers | levels 31, 98 |
| 1F4 | 96AB | `runners_display` | wheels | shows how many still run | levels 29 |
| 1F8 | B745 | `spark_maker` | fighters | throws sparks | levels 35, 64 |
| 1FC | 8E11 | `swarm_one` | swarm | one of the swarm | made at $B2DB7E, $B492CE, $B68D4E |
| 200 | C491 | `deep_fish_room` | fish | the room of the deep fish | levels 34, 26, 14, 69, 68, 90 ... |
| 208 | EBDE | `sinking_button` | parts | button that sinks | open |
| 20C | E725 | `bright_thing` | parts | picture with its own brightness | open |
| 268 | 8065 | `animated_picture` | shared | an animated picture | open |
| 26C | 8065 | `animated_picture` | shared | an animated picture | open |
| 270 | 8061 | `moving_picture` | shared | a picture that moves | open |
| 274 | 8061 | `moving_picture` | shared | a picture that moves | open |
| 278 | 805A | `standing_thing` | shared | only stands there | levels 4A, 3C, 3D, 2D, 36, 47 |
| 27C | 8272 | `platform` | walkers | platform that sinks a little under who lands | levels 3B, 2A, 29, 28, 4C |
| 2F8 | 80DE | `walker` | walkers | enemy that walks | levels 2A, 2E, 28, 30, 32, 25 ... |
| 2FC | 8170 | `buzzer` | walkers | enemy that flies, hums | levels 3E, 43, 48, 44, 40, 2F ... |
| 300 | 8221 | `swimmer` | walkers | enemy under water | levels 3F, 37, 36, 27, 35, 65 ... |
| 350 | EE51 | `text` | text | a line of text | made at $B49B46 |
| 374 | 8507 | `pursuer` | walkers | the pursuer | made at $B6847B |
| 378 | 863B | `brittle_follower` | walkers | brittle thing that follows | levels 41, 4A, 79, 78 |
| 37C | 871F | `brittle_mover` | walkers | brittle thing that moves | levels 26, 69, 16 |
| 380 | 881B | `roller` | walkers | rolling enemy | made at $B687B2 |
| 384 | 8969 | `hungry_fish` | fish | the hungry fish | levels 36, 6D |
| 388 | 8C3B | `hungry_fish_second` | fish | its second part | open |
| 38C | 923F | `button` | wheels | button of the lift | levels 28, 52 |
| 390 | 9338 | `lift` | wheels | lift | levels 28, 52 |
| 394 | 93FF | `lift_wheel` | wheels | wheel of the lift | levels 28, 52 |
| 398 | 966D | `wheel_runner` | wheels | who runs in it | made at $B6950D |
| 39C | 96B5 | `gate` | wheels | gate of a set | levels 29 |
| 3A0 | E68E | `boss_side` | parts | beside a boss: throws the Kong up | made at $B59163 |
| 3AC | 97CC | `flyer` | hopper | what it sends | made at $B69735, $BEE296 |
| 3B0 | 97FB | `hopper` | hopper | enemy that hops | open |
| 3B4 | 8C3E | `spiny` | fish | spiny ball that opens and closes | levels 37, 3F, 36, 45, 64, 54 |
| 3BC | 97FB | `hopper` | hopper | enemy that hops | levels 3D, 4A, 2A, 7F, 29, 32 ... |
| 3C4 | 9D1A | `jumper` | pair | one of the two | made at $B69945 |
| 3C8 | 9F47 | `pacer` | hopper | enemy that walks between two places | levels 2B, 2D, 25, 2C, 26, 56 ... |
| 3CC | CCA9 | `moves_and_shows` | deep | moves and is shown | made at $B2DA07, $B59862, $B5F96A, $B6CF65 |
| 3D0 | A0E7 | `koin` | koin | the Koin with his shield | levels 47, 8C, 8D |
| 3D4 | A736 | `coin` | koin | the coin | made at $B580CB |
| 3D8 | 879A | `roller_maker` | walkers | makes rolling enemies | levels 2C, 80, 81 |
| 3DC | E523 | `skipper` | parts | jumps lower and lower, slides on | made at $B59DAF |
| 3E0 | A78E | `barrel` | carried | somebody in a barrel who runs | levels 46, 48, 27, 41 |
| 3E4 | AAFE | `barrel_runner` | carried | his second part | made at $B6A8B0 |
| 3EC | D0A4 | `boss_maker` | boss | gives its parts their lists | made at $B6CD4F |
| 3F0 | D177 | `small_barrel` | boss | small barrel it throws | made at $B6D592 |
| 3F4 | D228 | `beetle` | boss | beetle, can be carried and thrown at it (probably) | made at $B6D204 |
| 3F8 | AB07 | `walker_2` | fighters | enemy that walks | levels 3C, 38, 3A, 34, 47, 49 ... |
| 3FC | CCB0 | `does_nothing` | deep | nothing | made at $B5D7BB |
| 400 | D41E | `boss_second` | boss | only moves | made at $B6CCF3 |
| 404 | E4A7 | `looker` | parts | looks up and down (probably) | made at $B5A5BD |
| 414 | AB6B | `hopwalker` | fighters | enemy that walks and hops in turn | levels 49, 3D, 48, 39, 3B, 31 ... |
| 418 | AD25 | `biter` | fighters | enemy that stops and bites (probably) | levels 46, 39, 38 |
| 41C | AE42 | `diver` | fighters | flies in, dives, sticks in the wall | levels 31, 97, 2F |
| 420 | B04C | `thrower_barrel` | carried | barrel out of which bombs come | levels 45, 89 |
| 424 | B225 | `thrower` | carried | who throws them | made at $B6B1C5 |
| 428 | B417 | `carrier` | carried | enemy that can be jumped on and carried | levels 33, 40, 62, 6B, 70, 2D ... |
| 42C | B788 | `spark` | fighters | a spark (probably) | made at $B6B758 |
| 430 | B7D0 | `cargo` | fighters | enemy with something on its back | levels 37, 45, 34, 44, 33, 3A ... |
| 434 | B7D0 | `cargo` | fighters | the same | levels 34, 45, 44, 33, 3A, 25 ... |
| 438 | B9F9 | `sliding_438` | fighters | thing that slides until it stands | open |
| 43C | BA00 | `sliding_43C` | fighters | the same | open |
| 440 | BA07 | `sliding_440` | fighters | the same | open |
| 444 | BA29 | `jumping_platform` | movers | platform that jumps while somebody stands on it | levels 2F, 30, 61 |
| 448 | BB47 | `shooter` | shooters | shoots barrels and other things | levels 3C, 4A, 47, 4B, 75, 99 ... |
| 44C | BDFD | `shot` | shooters | a shot | made at $B6BD17 |
| 450 | BF99 | `shot_switch` | shooters | switch: changes what is shot | levels 4A, 3C, 47 |
| 454 | C033 | `diving_bird` | movers | bird that dives | levels 44, 42, 45, 85, 83 |
| 458 | C33C | `wide_platform` | movers | wide platform, goes down under a weight | levels 2A |
| 45C | C541 | `deep_fish` | fish | the deep fish | made at $B6C491 |
| 460 | C6F9 | `deep_fish_second` | fish | its second part | open |
| 464 | C6FC | `item_464` | item | item (what: bank BB) | open |
| 468 | C703 | `item_468` | item | item (what: bank BB) | open |
| 474 | E838 | `boss_hanger` | parts | hangs below a boss | made at $B5C654, $B5CDA4 |
| 47C | E344 | `swinging_arm` | parts | comes out of a boss and goes back | open |
| 480 | E932 | `boss_dust` | parts | dust below it (probably) | made at $B6E8C7 |
| 484 | C886 | `far_thrower` | deep | stands far away and throws to the front | levels 3B, 6F |
| 488 | CA2F | `thrown_near` | deep | what it throws | made at $B6C95A |
| 48C | CAD0 | `thrown_far` | deep | thrown from in front of the picture to the back | made at $B2F065 |
| 490 | CBE0 | `lantern` | deep | flies about with a light (probably) | levels 37 |
| 498 | E436 | `flapper` | parts | flies up and down, bursts | made at $B5C0A4 |
| 49C | CC9A | `shows_later` | deep | is seen after a while | open |
| 4A0 | B404 | `bomb_burst` | carried | the burst | made at $B6B3A4 |
| 4A4 | EA67 | `hand_held_thing` | parts | held in the hand of another object (probably) | made at $B5D306 |
| 4A8 | EBDE | `sinking_button` | parts | button that sinks | made at $B2E5B7, $B4AD79, $B4BD80, $B58073, $B5E9C1 |
| 4AC | E725 | `bright_thing` | parts | the same | made at $B5D2C7 |
| 4B0 | E9B3 | `boss_lifter` | parts | lifts a boss (probably) | made at $B5BEE0 |
| 4B4 | EB9F | `bounces_once` | parts | falls, bounces once | made at $B5E32F |
| 4BC | DCEB | `water_boss_part` | waterboss | its eyes, lids, mouth, and the pieces that move them | made at $B6D8A8-B6DF4E |
| 4C0 | E7EA | `swaying_thing` | parts | sways between two places | made at $B5E5D3 |
| 4D0 | E24D | `waits_for_animation` | parts | waits, then another animation | made at $B58F29 |
| 4DC | E301 | `flies_home` | parts | flies somewhere: ten bananas or a prize | open |
<!-- /types -->

## Movement programs that the types use
The low byte of OBJ_MOVEMENT is the number (0-82), the high byte its step. Types whose C relies on certain numbers check them with ASSUME where the number is used: the
swarm (1FC) always 1; the shot in state 0 1; the wide platform (458) 0 and $0D; the Koin (3D0) 0, 4 and $44. The swarm really flies in the scenario
`talkb` (and tov).

## The spawn timer ($B6F371, $B6F381)
Makers of things use four words, +5C-+62: frames left, a list or a time between two, how many are left, how long the pause is (probably). Type 484 has them 16 bytes lower.

## Animation steps ($B6F54C)
A script of an animation can call one of 89 small routines (`step_...` in c/enemies_steps.c) with a number: turn to the Kong, a speed, a sound, make a thing. They hand on A and the carry flag, some also X:
Animate gives them to its callers.

`run_step` loads Y with the object, doubles the number into A and X and jumps through the table $B6F553 (`jmp (table,x)`), so the step returns to run_step's caller. The C
does the same through a table of its own functions (`step_routines`, 91 entries, 2 and 78 empty as in the ROM); no step runs as the original's code there any more.
What a step leaves in X (run_step's callers get it): the doubled number when the step does not touch X; the object for most; and for a few something else, which the C says
at the step: 44 (only one way loads X), 54 (the pair or the object), 58 and 60 (what the last spawn leaves; these two call spawn through the original's entry $BB8585 for
that reason), 62 (the new speed), 83 and 84 (the object only in state 9), 88 (the word $1BCD).

## The boss of barrels (types 1E8, 3EC, 0D8, 3F0, 3F4, 400; c/enemies_boss.c)
The boss is background: PictureX, PictureY say where. Three rounds (BossRound 3, 2, 1); each has a row of 20 words, address at $B6D7BB + (round - 1) * 2: lists for the parts, times, speeds.
Ten parts (0D8) hang on it. Type 3EC gives each a list and waits until the states of all, ored, are 0. An entry of a list: height beside the boss (signed byte, below $64), speed / 16. Commands:

| byte | does |
|---|---|
| 64 | end |
| 65 n | waits n frames |
| 66 | waits until all parts wait |
| 67 n address | goes back n times |
| 68 | makes a small barrel (3F0) |
| 69 sound | a sound |

A small barrel becomes a beetle (3F4) when it is broken; this one can be thrown. If it hits the boss in the middle of its height, the boss is thrown back (states 6-8). When it runs into the wall at X $3C0 the fight is won.
Scenario beetle29 (cfg/scenarios.json) breaks barrels with the Kong's weight and throws the beetle from beside the boss: the hit is the game's own.

## The boss that spits water (types 0E8, 4BC; c/enemies_waterboss.c), level $1F
Row of ten words for each round at $B6DFA1 + BossRound * 2. States: 2 the mouth opens (the side of the Kong, by X, says which way the spray turns), 3 it spits and turns, 4-6 the mouth shuts, the eyes open, 7-8 they can be hit, 9 again. An eye that was hit twice
is closed; both closed = round won. After three the prize appears at $1A0, $166.

The drops are no objects: 50 blocks of 20 bytes at $7E6780.

| off | meaning |
|---|---|
| 00 | its picture: address in bank B6, 3 bytes each: tile, x, y; FE = gone, FF = goes on at the address behind it; 0 = the block is free |
| 03, 07 | X and Y with 1/256 pixel, 24 bits |
| 0A, 0B | speed of the animation, its fraction |
| 0C | frames until it only falls |
| 0E, 10 | speeds; 12 is added to the second in each frame |
| 12 | 8000 has hit the Kong, 4000 falls |

`$B6DFF9` moves and draws them, one sprite each.

## Text ($B6EE51, $B6F108; c/enemies_text.c)
One object is one line of letters of 8 x 16 pixels; a sprite of 16 x 16 holds two of them, so the number is made even with a space. +4C, +5E where the text is ($7EA7BA has the addresses of the texts in the chosen language), +5C the next tile, then the number of letters, +60 an effect:

| effect | does |
|---|---|
| 0 | nothing |
| 1 | palettes in turn from the list at +62, each for +66 frames |
| 2, 3 | gets darker by +62 a frame, then it is gone |
| 4, 5 | gets brighter by +62 a frame |
| 6 | one palette, from +62 |
| 7 | goes down when its time (+6C) is nearly over |
| 8 | comes from above |
| 9 | goes up and out |

## Bugs of the original (kept)
| where | what |
|---|---|
| $B68B34 | compares the difference with $1BC, not the place (probably) |
| $B69DBD | negates a number without adding 1 |
| $B69300 | `stp`: the program stops when a button's lift has no second part |
| $B6A564 | the Koin's coin falls with animation $213 always: $214 was meant for a Koin that looks left, but `ldy #$0213` stands between the `asl` and the `bpl` (found by the scenario en_koin on 2026-12-25; the C had the meant behaviour) |
| $B6A78E (the barrel of type `barrel`, state 10) | the barrel is put where its runner is, but the runner can be gone already (+5C = 0; level 70 seed 1: four frames, then state 11; level 72 seed 3 the same): the original then reads the words $12 and $16 of the zero page as the place. Who clears +5C was not found (no step of this bank) |
| $B68240 | counts something that nobody reads |
| $B68969 | in its first frame the hungry fish goes on with its second part in X: a fish that starts angry puts state 3 into that one, not itself |
| $B6881B | the two sounds of the rolling enemy are exchanged (probably) |
| $B68272, $B6C491 | in the frame of the spawn the new object is taken for their own |
| $B6B240 | in its first frame the bomb reads +4C of the barrel, not its own; state 3 has the address 0 |
| $B6A0E7 | when the Koin turns, +66 is no picture |
| $B68CD8 | ors the two bytes of a timer |
| $B6C033 | state 13 reads +1A of the Kong that it touches |
| $B6B7D0 | two missing `clc`: a pixel more when Y is 2 or more |
| $B6BDFD | a shot of kind 1 throws the Kong sideways with its Y speed |
| $B6CBE0 | in the one frame when it lights up again it counts down +68 of the active Kong |
| $B6E2D6 | state 2 of type 018 has X = 4, not the object: gravity goes to the words $32 and $38 of memory |
| $B6E416 | when the Kong takes no request, type 47C stays 10 pixels beside its place |
| $B6E208 | the drops' picture list goes on at an address read from bank $7E, not $B6; no drop lives long enough |
| $B6F03F | puts a palette into the queue without counting it: the next one takes its place |
| $B6BB23 | the jumping platform (444) reads the Y speed of NewObject; that is the rider only in the frame in which one lands. While riders merely stand there it is whoever was made or landed last |
| $B6BDD9 | the shooter (448) notes as the asker what the contact with the Kong leaves in Y, not OtherObject. The two differ for one answer of the contact (the engine's ANSWER_SPECIAL, never seen in play) |

Where a carry flag that nobody set gets into a random number (`random_below(n, carry)`), the C says where it comes from. The routine of a sound ($B28012) can hand on the
flag it is given (when bit 15 of $044A is set), so `swarm_sounds`, `bomb_bursts` and `step_54_jumper_sound` set the flag before the sound, too.

Two known differences, in invented calls only: `pursuer_moves` ($B6861C) and `small_barrel` ($B6D177) push a word round a movement program; when the place
of the ground is an address where no ground is, the program reads the stack, and the pushed word stands there in the original and not in the C. With the same pushes in the C
the differences were gone (tried 2026-12-24), and the engine's C now refuses such a pointer (`ground_routines_exist`).

## Repaired on 2026-12-25 after a wide run with invented values
`tools/ccheck.py enemies --levels 35,58,40,84,37 --replays toa,animal58,boss33 --fuzz 60`. None of these was seen in play:
- text effects ($B6EE51): a palette list where nothing answers gives the byte that the instruction fetched last ($00), not 0xB6 (`palette_at()`);
- `find_in_group` $B6F2E8: a place that names block $1FFF reads one byte behind low memory;
- step 85 ($B6FE46): after the replacing the original's X is what the spawning left, not the object; the C always gave the object;
- type 464 ($B6C6FC): the pointer of the Kongs' test at $1864 is asked for (`test_is_known()`) as everywhere else, in the states that use it.
  Its prize's kind (+6C) is asked for, too (`win_prize()`, n < 6): the four spawn scripts of type 464 give 2, the twelve of type 468 give 0, and nobody else writes it. An invented $1203 made
  the original jump through what lies behind the table $BBD4B7;
- the pair ($B69945): whether the first jumper is away is asked of +5E of the object being run (`jsl IsAwayFar` leaves it in Y), not of the block in Y at the entry. In play it is the same block.
Last result: "46 PASS, 126 FORCED, 214 THIN, 2 WEAK, 0 FAIL, 51 NODATA of 439 routines; 8 runs, 0 broken; 1053685 comparisons".

## What of the bank is not counted as C
The 24 `jmp` of the table of entries at $B68003-$B68056 are C since 2026-12-25 (c/enemies_entries.c, each `SAME_AS` its routine). The first, $B68003, leads to the mask of a bit ($B6F359, in the middle of
`bit_of`), which ends with `rts`: no `jsl` from another bank could use it, and none does. What is left is no code that is still to write:
- $B6B35E (49 bytes): state 4 of the bomb, in `bomb()`; $B6E31A and $B6E333 (35): the two ends of type 4DC, in `flies_home()`; $B6F1C7 (35): where `jml [$1864]` at $B6F1BD comes back to, in `find_kong_in_box()`.
  The tool does not follow these three ways (a table with a hole, a table behind `jmp ($E314,x)`, a return address that is pushed), so it does not count them.
$B6B3C6 (through $B68036; an object becomes a burst) was the last routine still called as the original's; it is `becomes_burst()` in c/enemies_carried.c since 21:40.

## Never used, as far as was seen
States 5 and 6 of type 4BC do nothing.
$B69232, $B6F3DA and $B6F3F8 have places in the jump table ($B68006, $B68009, $B6800F), but no `jsl` or `jml` in the ROM goes there. They are in C and were compared in invented calls only.
Steps 2 and 78 have the address 0.

## Checked by
State of 2026-12-24, 22:30: all 19 files and c/enemies.h are published (`make publish AREA=enemies`: 15 files at 21:50, the other five at 21:55): 414 routines.
Everything below was run after the rebuild of 21:25 (pc/src/native.c of 21:10, the stricter comparison). Outputs: build/scratch/enemies/ (not in git); the scripts are named in brackets.

**Each file in the levels of its types, `tools/ccheck.py enemies_<file> --fuzz 60 --samples 100` (files.sh; k_<file>.txt): 0 FAIL in all 19.** Last lines:

| file | levels or replays | last line |
|---|---|---|
| shared | 42,75,60,59 | 11 PASS, 12 FORCED, 19 THIN, 0 WEAK, 0 FAIL, 5 NODATA of 47 routines; 4 runs, 0 broken; 66042 comparisons; 440 of 440 instructions run |
| steps | 42,54,60,73,55,74,68,51,75 | 8 PASS, 3 FORCED, 71 THIN, 0 WEAK, 0 FAIL, 8 NODATA of 90 routines; 9 runs, 0 broken; 38946 comparisons; 1317 of 1330 instructions run |
| walkers | 42,54,62,63,50,65 | 9 PASS, 3 FORCED, 8 THIN, 0 WEAK, 0 FAIL, 1 NODATA of 21 routines; 6 runs, 0 broken; 33521 comparisons; 766 of 869 instructions run |
| fish | 54,55,63,52,38 | 14 PASS, 3 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 18 routines; 5 runs, 0 broken; 53052 comparisons; 636 of 648 instructions run |
| wheels | 41,82,88 | 14 PASS, 2 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 1 NODATA of 18 routines; 3 runs, 0 broken; 46319 comparisons; 547 of 561 instructions run |
| hopper | 61,74,43,48 | 1 PASS, 2 FORCED, 4 THIN, 0 WEAK, 0 FAIL, 1 NODATA of 8 routines; 4 runs, 0 broken; 8661 comparisons; 306 of 349 instructions run |
| pair | 75,73 | 6 PASS, 3 FORCED, 2 THIN, 2 WEAK, 0 FAIL, 5 NODATA of 18 routines; 2 runs, 0 broken; 13167 comparisons; 484 of 566 instructions run |
| koin | 71,42 | 6 PASS, 2 FORCED, 2 THIN, 1 WEAK, 0 FAIL, 2 NODATA of 13 routines; 2 runs, 0 broken; 20738 comparisons; 601 of 618 instructions run |
| carried | 70,72,69,51 | 0 PASS, 3 FORCED, 11 THIN, 0 WEAK, 0 FAIL, 3 NODATA of 17 routines; 4 runs, 0 broken; 4890 comparisons; 620 of 986 instructions run |
| fighters | 60,73,49,53,55 | 5 PASS, 2 FORCED, 7 THIN, 0 WEAK, 0 FAIL, 1 NODATA of 15 routines; 5 runs, 0 broken; 28052 comparisons; 727 of 828 instructions run |
| movers | 47,68,42 | 7 PASS, 1 FORCED, 4 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 12 routines; 3 runs, 0 broken; 22085 comparisons; 383 of 559 instructions run |
| shooters | 60,74 | 8 PASS, 1 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 10 routines; 2 runs, 0 broken; 28625 comparisons; 438 of 465 instructions run |
| item | 42,71,40 | 0 PASS, 3 FORCED, 3 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 6 routines; 3 runs, 0 broken; 1798 comparisons; 80 of 90 instructions run |
| swarm | 54,42, replay talkb | 13 PASS, 3 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 16 routines; 3 runs, 0 broken; 29501 comparisons; 481 of 507 instructions run |
| boss | replays boss29, beetle29 | 15 PASS, 0 FORCED, 0 THIN, 2 WEAK, 0 FAIL, 0 NODATA of 17 routines; 2 runs, 0 broken; 84056 comparisons; 861 of 914 instructions run |
| waterboss | replay boss31 | 17 PASS, 0 FORCED, 0 THIN, 2 WEAK, 0 FAIL, 0 NODATA of 19 routines; 1 runs, 0 broken; 33487 comparisons; 920 of 969 instructions run |
| deep | 59,55 | 9 PASS, 2 FORCED, 8 THIN, 0 WEAK, 0 FAIL, 1 NODATA of 20 routines; 2 runs, 0 broken; 33474 comparisons; 444 of 474 instructions run |
| text | 29,40 | 3 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 3 routines; 2 runs, 0 broken; 9767 comparisons; 219 of 219 instructions run |
| parts | 30,32,33,35,48 | 7 PASS, 11 FORCED, 24 THIN, 0 WEAK, 0 FAIL, 4 NODATA of 46 routines; 5 runs, 0 broken; 42510 comparisons; 1238 of 1305 instructions run |

Three faults were found by this round and repaired before publishing: `shooter_throws_kong` (the asker, see the bugs' table; 36 differences in invented calls), `sinking_button` (the made
object's +0C, not +0E, gets $FFFF; 18 differences in invented calls, "NOT WRITTEN BY THE C: W09CE"), `jumping_platform_carries` (1 invented call with NewObject = $AAA0: now an ASSUME with its reason).

**THIN and NODATA: random play does not reach these routines in those levels; many types are only made in play or belong to bosses.** They get real calls in two ways:
- parts of the other bosses, `tools/ccheck.py enemies_parts,enemies_deep --replays <one of boss30, boss32-boss36> --fuzz 8 --force 0` (bossparts.sh; bp_<replay>.txt): 0 FAIL in each; 35 routines of parts and deep compared in real calls there (hand_held_thing 1451, bright_thing 1592, sinking_button 711, ...).
- objects of every type planted beside the Kong in levels 42, 55 and 75 by a test program (planted.py; pc/src/native.c with an addition, mk.py; planted2_full.txt): "298 of 414 routines with real calls; 31 with differences; 210680 comparisons".
  All 31 were read: ASSUMEs that a lone planted object breaks (a part without its boss, a button without its lift: `is_object(a)`, `group_index() < 0x3E`), the original's own `stp` at $B692FF and `brk` at $B90007 on such objects,
  "more hardware writes than can be kept" (draw_texts), and one difference in an invented call that could not be repeated: item_moves $B6C70A, 14 bytes ($3E, $1830-$1837) with OBJ_FRAME = $F576 (no such picture; open).
Together (agg.py over k_*, bp_*, planted2_full): "414 routines; 333 with real calls compared; 336498 real comparisons"; the 81 without one are listed below.

**Plays with the C in place, `NATIVE_POISON=1 tools/playcheck.py --only enemies` (play2.sh, play3.sh):** levels 111 (seeds 3-4) "3 of 3 plays identical, 1420 fingerprints, 25477 calls of C, 0 places where the game itself breaks an ASSUME";
replays areasa,tov,talkb "3 of 3 plays identical, 3011 fingerprints, 60525 calls of C, 0 places ..."; levelw_died,leave_room,leave_exit1,leave_done "4 of 4"; levelw_room5,boss29,beetle29,boss31 "4 of 4 plays identical, 2654 fingerprints, 235873 calls of C";
boss30, boss32, boss33, boss34, boss35, boss36 each "1 of 1 plays identical" (39642, 63763, 78962, 43629, 127797, 131960 calls of C); levelw_done,levelw_exit1,levelw_room,leave_again81,leave_died,leave_demo "6 of 6"; areasb,areasc,placesa,bearsa "4 of 4";
30 levels with attract, seeds 2 and 3 (41,42,54,55,60; 68,71,75,50,63; 58,72,73,74,70; 47,48,49,61,62; 43,51,52,53,59; 65,69,82,88,89): six times "6 of 6 plays identical, 2200 fingerprints". No "ASSUME BROKEN in play" anywhere:
the ASSUME of `known_object()` (c/enemies.h:26, `is_object(a)`) that the version published before broke in areasa and level 111 is quiet.

**Everybody's published C together (play4.sh, without --only):** boss29,beetle29,boss31 "3 of 3 plays identical, 2384 fingerprints, 654254 calls of C"; boss36 "1 of 1"; levels 111,60,41 and 54,75,71 "4 of 4" each.
Not identical there, identical with `--only enemies`: talkb ("first difference at logic frame 2110", "ASSUME BROKEN in play ... things_land.c:47 frame 2121: slot < 4" and :62) and boss35 ("first difference at logic frame 10780"). `tools/culprit.py all --replay talkb --exe build/enemies/dkc3_headless`: "culprit: map_carried | first difference at logic frame 2110" (c/things_land.c, area things); `--replay boss35`: "culprit: hold_effect | first difference at logic frame 10780" (area sound). Neither is a routine of this area; both went to the lead.

**One planted fault for each file, found (fault2.sh, faults7.txt, faults8.txt):** walkers (walker, 996 differences; buzzer's state 3 with a message planted, 2678), swarm 27, pair 99, shooters 3, hopper 145, item 8, koin 5, carried 3, fighters 181, movers 4, deep 48,
text 29, parts 6417 (boss_hanger in replay boss35), shared 8, wheels 84, waterboss 429, boss 28, steps 484, fish 118. Not found at first: hopper with `--fuzz 8` (found with 60), and walkers' buzzer: the branch "state 3 and struck" was never
run by any comparison until the state was planted (`PLANT_FIELDS=2FC@3:3C=20:3E=6E`). So a PASS says nothing about lines that tools/ccov.py lists.

**tools/results.py enemies, and --pushed:** "results: 0 of 414 routines with a register or flag that callers read and the NATIVE line does not name; not followed: 109 calls and 1067 jumps through pointers". "no caller known": 103, the steps
(called through the table at $B6F553 from $B9BB8A: they hand on A and the carry flag, read by hand earlier today) and the routines put off with defer_call.

**tools/ccov.py show build/enemies enemies -w:** with the gate's runs alone "ccov: 731 of 5727 lines never run in a comparison; 268 of 1051 lines with a condition never went every way" (carried 261 of 484 lines: random play does not reach its types in levels 70, 72, 69, 51).
With the planted run added (the same program with the planting addition): "ccov: 177 of 5727 lines never run in a comparison; 156 of 1133 lines with a condition never went every way". Both lists are read and kept: build/scratch/enemies/ccov_l.txt, ccov_w.txt.
Never run in any comparison, so only read, not checked: the Koin is beaten and the coin falls (koin.c:168-185, 403-405) and his shield is made (45-49); the water boss loses a round and the fight ends with the prize (waterboss.c:189, 279-285, 303-308; the replay boss31 hits the eyes but
does not win), its longer times (237-239); the swarm looks for a place to sit (swarm.c:167-188, 278-284); the barrel thrown back (carried.c:186-192), the carrier's way up and its waking (497-504, 546-551, 584-589); the beetle beaten (boss.c:558-560);
ten bananas for type 4DC (parts.c:73-95), the skipper's slide (241-244), the hand-held thing's hit (615-617); sky_thing_maker's list (hopper.c:14-22); spiny and hopwalker beaten by sound $651 (fish.c:231-234, fighters.c:353-358), fighters.c:114-117;
the fish's anger (fish.c:44-46, steps.c:349-352); a shot becomes another object (shooters.c:261-265); the lift's light (wheels.c:64-66), a runner beaten in its wheel (324-327); steps.c:287-288, 319-322; movers.c:189-191; waterboss.c:457, 492-493.

Known differences in invented calls only (ccheck still prints them with planted objects): `pursuer_moves` and `small_barrel` as described above (0 differences in the runs of 2026-12-24). The one of `run_step` (step 48) is gone since the steps run as C there (below).
does not fill alike; `pursuer_moves` and `small_barrel` as described above (0 differences in tonight's runs).

Routines without a real call so far (81; invented calls only). This list is of 2026-12-24, when a step counted only by its own entry; since 2026-12-25 a comparison of `run_step` runs the step's C, which was not counted again per step:
- carried: barrel_thrown_back runner_beaten bomb_height strikes_in_hands strikes_in_flight
- deep: far_thrower_follows_kong
- fighters: goes_way_far sliding_438 sliding_43C sliding_440 slides_out
- fish: spiny_restarts_timer animate_with_6A
- hopper: hopper_measures hopper_aims
- koin: level_prize set_level_prize
- movers: bird_holds_as_it_flies bird_flaps
- pair: jumpers_look_like_pair make_jumper
- parts: throw_kong_up
- shared: idle_thing random_step_of_16 on_screen touches_with_box flip_x limit_x_speed_far limit_y_speed_far bit_of remember_place strike_silently write_text_line clear_text_map_far clear_text_map
- shooters: shooter_contact_below
- steps: step_3_fish_bites step_9_stand_somehow step_13_jumper_waits step_23_kong_in_front step_25_throw_kong step_26_state_1 step_27_state_9 step_28_turn_with_speed step_29_state_2 step_72_state_8 step_73_state_12 step_31_state_7 step_33_second_goes step_34_state_11 step_35_state_1 step_36_both_mirrored step_37_turn step_40_turn step_41_turn_or_go_on step_90_hang_on_maker step_50_hang step_47_speed_100 step_60_shoot_up step_61_wound_up step_62_speed_up step_68_up_1 step_69_up_2 step_70_down_1 step_71_down_2 step_75_stay_longer step_77_split_place step_82_turn_and_target step_83_give_up_at_picture step_84_give_up step_86_animation_by_state step_87_counted_sound step_88_sound_39 step_89_clear_4C
- swarm: leaves_at_once swarm_push swarm_small_push
- walkers: platform_gives_way_far
- wheels: aim_light runners_left_5D wheel_byte

**2026-12-25, after the lead's rebuild (`make disasm` of 01:50, everybody's C published), published again at about 06:10** (20 files, 414 routines):
- The game broke `is_object(a)` (c/enemies.h:26) in real play: `known_object()` now names the place that uses it; it was c/enemies_carried.c, the barrel left by its runner (bugs table). With everybody's C, NATIVE_POISON=1:
  level 70 seed 1 "2 of 2 plays identical, 1200 fingerprints, 232679 calls of C, 0 places where the game itself breaks an ASSUME"; levels 70 and 72, seeds 3 and 4 (3000 frames) "5 of 5 plays identical, 2100 fingerprints, 390831 calls of C, 0 places ..." (play8.txt).
- `run_step` calls the steps' C through a table. The X that each step leaves had to be made right for that (53 steps left the doubled number or anything; now as the original). The lead's command
  `tools/ccheck.py run_step --levels 86,90,38,47,69,109,54,71 --fuzz 60 --force 300000`: "PASS ... run_step: 3489 calls, 2123 compared, 36376 changed something, 84109 with invented values (33708 impossible), 0 differences, 15173 forced | 42 of 42 instructions" (runstep.txt).
  enemies_steps: "10 PASS, 3 FORCED, 68 THIN, 0 WEAK, 0 FAIL, 9 NODATA of 90 routines; 9 runs, 0 broken; 38898 comparisons". A fault planted in step 21 is found by the comparison of run_step (4 differences).
- `test_is_known()` no longer allows the pointer $1864 to be 0 (as the engine's and the items' C): shooter_throws_kong's invented calls with 0 differed in what the jump to address 0 runs into.
- All 19 files again, --fuzz 60 (files4.txt): 0 FAIL. Plays with everybody's C (play6.txt): boss29, beetle29, boss31 "3 of 3"; areasa, tov, talkb, levelw_died "4 of 4"; boss35 "1 of 1"; boss36, boss30 "2 of 2"; 16 levels in four runs,
  one FAIL: level 39 seed 2, first difference at logic frame 2480; `tools/culprit.py all`: state_swim ($B8A85F, c/kong_states.c, not this area); with `--only enemies` the same play is identical.
  `--only enemies`: boss32-34 "3 of 3", six tours "6 of 6", six levels seed 5 "7 of 7", boss29, beetle29, boss31, tov "4 of 4" with the final program.
- `tools/results.py enemies` and `--pushed`: "0 of 414 routines with a register or flag that callers read and the NATIVE line does not name".
- $075C is `LevelKind` (bit 1: bonus room), not a flag of the Kong; found by world.
- **Scenarios with RULE for the ends of fights (cfg/scenarios.json, names en_...), each identical with Mesen2 first:**
  - `en_koin` (level 39): the Koin is beaten by a written message, the coin falls and is taken. "OK 6398 logic frames identical | beam identical", reached "koin state 2", "coin state 1", "coin gone".
    It found a fault of the C that no check had reached: the coin's animation (bugs table, $B6A564); repaired. The prize functions got their condition for the level with its reason (below $25 the original leaves memory).
    Then `tools/ccheck.py enemies_koin --replays en_koin --levels 71,42,39 --fuzz 60`: "12 PASS, 0 FORCED, 0 THIN, 1 WEAK, 0 FAIL, 0 NODATA of 13 routines; 4 runs, 0 broken; 47928 comparisons; 618 of 618 instructions run";
    playcheck of the replay, with everybody's C and with `--only enemies`: "1 of 1 plays identical ... 0 places where the game itself breaks an ASSUME" each. Published at about 07:00.
  - `en_barrel` (level 70): the running barrel gets the bit of a wall and is thrown back (states $908, $809). "OK 6381 logic frames identical"; enemies_carried in it: "4 PASS, 3 FORCED, 8 THIN, 0 WEAK, 0 FAIL, 2 NODATA of 17 routines"; playcheck both ways "1 of 1 plays identical".
  - Tried and taken out again: the beetle beaten while stunned. A written message and a Kong put over it (three ways) left it in state 6; probably $BEC033 takes the contact first. Open, as are the water boss's lost round and prize and the swarm sitting down.
  So the lines "the Koin is beaten and the coin falls" and "the barrel thrown back" of the list above are compared now.

## Open
- The ends of fights that no scenario reaches yet: the beetle beaten, the water boss losing a round and giving the prize, the swarm sitting down; `item_moves` $B6C70A's one difference with a planted object.
- Koin's places stand in the lists of levels $1A to $1C, below the first level of the prizes' bits ($25): whether the game gets there with such a StartLevel was not seen (plain play would report the ASSUME in c/enemies_koin.c).
- What most types look like and are called in the game.
- Who makes the types marked "open".
- Meaning of the row's words of the first boss that are named only by their number.
