# The routines that animation scripts name: $B9A641-$B9BF68
C: c/anims.h, c/anims_walk.c, anims_kong.c, anims_carry.c, anims_hurt.c, anims_animals.c, anims_things.c, anims_enemies.c, anims_scenes.c, anims_waits.c
(published), c/anims_steps.c (held back, see "Not in C").
An animation is a script in bank $F9 (docs/objects.md, "Animation"; c/engine_anim.c runs it). Besides pictures and times a script can
name routines of bank $B9: questions that decide where the script goes on, calls, and a routine that runs after every step for as long
as the animation lasts. Most of what a Kong does between two button presses is decided here: when standing becomes walking, when a
roll ends, what state follows a jump, how a carried barrel leaves the hands. The enemies' and things' animations use the same door to
turn round, to run numbered steps of their own code, and to remove themselves.

Units and words as in docs/objects.md. "o" = the object in X when the routine is entered. Numbers are hexadecimal.
"seen" = called in play and compared there with the original's code; "read" = from the code only; "probably" = a guess.
Animation numbers are those of the table $F90100; a Kong's animations are numbered for Kong 1, Kong 2 shows the one $87 further.

## How a script names a routine
| command | the routine is entered with | what it gives back | in C |
|---|---|---|---|
| $81 address, target | X = CurObject, A = its own address, data bank $B9 | `rts`; carry set = the script goes to the target | `asks_...`, result C |
| $83 address | the same; +46 is already behind the command | `rts`; it may move the script (below) | result none |
| $84 address, word | the same, A = the word | `rts` | the word is the argument |
| $86 address, animation | as $81 | `rts`; then the other animation begins | |
| $85 address | nothing happens yet: the address is kept in +48 and the routine runs after every step, with X = the object of that step | `rts` | |
| $80 address | Y = the place behind the command; the place and the data banks are on the stack | never returns: `jmp $B9A1B0` = the script goes on, `jmp $B9A1B7` = the same command is asked again at the next step | not in C (below) |

- **Which object.** After command $81-$86 X is CurObject. After a step (+48) X is the object whose animation was stepped: for
  Animate that is CurObject, for SetAnimationOfNew ($B9A078) it is NewObject, while CurObject is still the maker. About a third of the
  routines begin with `ldx CurObject` and so work on the maker in that case; the others use X as it comes. The C says which for each
  one: `run_object()` or `script_object()`.
- **Moving the script.** A routine of the kinds $83/$84 can make the script go on elsewhere: it writes the new place to +46 and to
  the copy that the reader keeps on the stack (4 bytes above the routine's return address): $B9A221, `move_script_to()`. Only $B9AB12
  does that. Writing +46 alone (many routines after a step do) takes effect at the next step; from a routine of the kind $83 it ends
  the present step (the reader sees that +46 has changed).
- **Registers afterwards.** The reader uses the carry of a question and nothing else; it loads X again. A routine after a step
  returns to the caller of Animate with A and Y as it leaves them. The C names results only where a caller was found reading them:
  the "show" routines of c/anims_walk.c (A, X, Y: the Kongs' code hands A on to the routine that makes the Kong's box, $BCE2D4, and goes
  on with X), `show_turning` (X, carry), three helpers. `tools/results.py anims` and `--pushed`: 0.
- **The data bank is $B9.** `lda $0006,y` with Y = a block reads low memory through bank $B9's mirror; tables of this bank are read
  the same way ($B9BD8B, $B9BF27, $B9BF59).

## The Kong on the ground (c/anims_walk.c, $B9A65D-$B9A91D)
State and animation always change together here.

| what the Kong does | on foot | with a thing | with the partner on the shoulders | on an animal | on an animal with a thing |
|---|---|---|---|---|---|
| stands, `show_standing` $B9A6F2 | state 1, animation 1 | 10, 11 | 3F, 2B | table $B9A753 | 26, the animal's 0 |
| walks, `show_walking` $B9A763 | 1, 2 | 10, 12 | 3F, 2C | table $B9A7C4 | 26, its 1 |
| runs, `show_running` $B9A7D4 | 1, 4 | 10, 12 | 10, 12 (as with a thing) | table $B9A823 | 26, its 2 |
| turns round, `show_turning` $B9A833 | animation 3 | 13 | 2D | its 3 | swordfish: its $C; else Kong and thing are turned at once, its 1 |
| falls, `show_falling` $B9A8D9 | 7, C | 7, C | 43, 31 | elephant 24, others 68; its 6 | the same |

The three tables have a pair (state, animation of the animal's row) for each kind of animal, in the order elephant, bird, swordfish,
spider: states 23, 2D, 63, 67. "The animal's n" is animation n of the row of that kind (SetKongAnimationAsAnimal $B9A067).
- `pace` ($B9A625, engine's): 0 nothing wanted and no speed, 2 only speed, 4 only wanted, 6/8/A both. Standing ends when it is 4 or
  more (`walk_when_wanted` $B9A65D, after each step of the standing animations); walking and running end when it is 0, or 2 with a
  speed below $20 (`stand_when_slow` $B9A683, called by their scripts).
- Walking becomes running while the run flag is set (KD_RUNS, bit 2 of the Kong's flags; kongs set it from button Y), and back
  (`walk_on` $B9A6A0, `run_on` $B9A6C7, after each step). Both ask `show_turning` first.
- `show_moving` $B9A8B0 picks standing, walking or running; `show_landing` $B9A8A7 is the common end of actions: on the ground (now
  or in the frame before) `show_moving`, else `show_falling`. Other banks reach these as $B9A595 (land) and $B9A598 (stand).

## The waits (command $80; c/anims_waits.c)
They jump back into the script's reader ($B9A1B0 goes on, $B9A1B7 asks again at the next step) and never return, so none has a NATIVE of its own.
In C each is a case of `wait_is_over()`, which the reader (`run_script()` in c/engine_anim.c) asks; they are compared as a part of `animate`
$B9A101. A wait that goes on waiting leaves the carry flag of its last comparison to whoever called `animate`; `WaitAnswer.carry` is that.
Checked on 2026-12-25 with the script's place (+46) planted on each wait, `--fuzz 60`: 22 of the 23 routines run in the comparison, 0 differences;
the answer turned round and the carry turned round, one at a time, were found for all 22 (44 of 44). $B9B883 is named by no script and only read.
A run of the original's instructions is no proof: three waits (partner, state 6B) showed every instruction run while the C threw all those states away as
impossible, until a second Kong was planted, too. What each asks:

| address | the script goes on when | else |
|---|---|---|
| $B9A96D | the speed in y is -$100 or more (it rises slower than a pixel a frame, or falls) | waits |
| $B9A97B | o is not the carried object | waits |
| $B9A99A | o stands on ground (now or before), or is $F0 or more below the picture's top | waits while it falls inside the picture |
| $B9A9B3 | it does not rise | |
| $B9A9BA | it rises | |
| $B9A9C1, $B9B879 | it stands on ground now | |
| $B9A9CB | it stood on an object in the frame before; or the water's surface is less than $48 below it; or ground is less than $48 below (not where the tile has bit 11, not without ground) | |
| $B9A9F5 | the partner is not in state 49 or 4F (thrown upwards) | |
| $B9AA6C | its speed in x is below a pixel a frame; bit 1 of +4A is cleared each time | |
| $B9AD9E | nothing is carried | |
| $B9B08A | the partner is in state 40 (on the shoulders): then kongs' $B8EFE7 (carry_partner) and Unfreeze are called | |
| $B9B3D2 | the ground is less than $10 below: then state 6B, no speed in x, movement 0, falling gravity and limit, $0473 = $10 (byte), CameraNormal | |
| $B9B582 | bits 0 and 1 of +68 are both set | |
| $B9B662, $B9B68B | by chance: 1 time in 64 the script skips the next 3 bytes and goes on; else 1 time in 64 it goes on; else the picture is $1135 (Kong 2: $1987) + 5 * the animation number of the object in +5C, and it waits | |
| $B9B85B | the speed in y is -$200 or more | |
| $B9B883 | it rises (no script names it) | |
| $B9B8FF | $15FE is not 0; it is cleared | |
| $B9B94D | +5E is not 0 | |
| $B9B9C4 | CarryFlags, counted up by one each time, has bit 14 set | |
| $B9BA29 | +5E is not 0, while +5C is not 0. With +5C = 0 it runs into `remove_and_tell` $B9BA37, which ends with `rts`: see bugs | |
| $B9BA6A | the object in +4A is in state 0B | |

## The other groups (what they are for; each routine's meaning is the comment above it in the C)
- **The Kong in the air, rolling, on ropes (c/anims_kong.c, $B9A91E-$B9AD69).** Questions about speed and ground; the end of a roll
  (`roll_on` $B9AAEE: brake, or go on walking when the button was pressed again within the last 5 frames); the jump itself
  (`begin_jump` $B9AB3F and its kin set the speed in y from the Kong's numbers and mark the action as one in the air); what follows
  it (`come_down` $B9ABC8, `landed_on_foot`); the ropes (states 9, animations $16-$1D probably): hanging, moving, turning, leaving with
  a speed; the first half of carrying (taking a thing up, the order in which Kong and thing are drawn).
- **Carrying and throwing (c/anims_carry.c).** The thing is put beside the Kong and out of the walls (`out_of_walls`, $B9E021),
  thrown (`throw_carried` $B9ADFB: movement, state and animation of the thing's kind, speeds from the Kong's numbers), put down, let
  go by an animal; how it is held (before or behind the Kong, looking which way); the partner thrown from the shoulders
  (`fling_partner` $B9B0C3).
- **Hurt and lost (c/anims_hurt.c).** The hurt Kong runs about, leaps away, bounces; `fade_out_lost` $B9AFE7 ends the level when
  the active Kong is lost (brightness step 2, GF_LEAVING, reason $FFFF); the two bits that change a Kong's colours.
- **Animals (c/anims_animals.c, $B9B1CC-$B9B57B).** The elephant draws things near, takes water in and sprays it (portions counted),
  the bird strikes, the spider shoots and stands on its webs, the protest cry of an animal that is not allowed further. Which
  animal each routine belongs to is from the rows of animations that name it: probably.
- **Things (c/anims_things.c).** Turning to where the object wants to go, or to the nearer or farther Kong; pictures that follow
  another object's animation; removing itself and ending the script (`remove_and_end_script` $B9B592: the reader must not go on
  with an object that is gone); small switches (flip, next state, a flag of the level).
- **Enemies (c/anims_enemies.c).** `turn_with_<animation>` and their kin: routines that differ only in the animation of turning
  round, and in whether the object turns to where it wants to go or to a Kong; animations chosen by the direction of flight or
  by an angle; small switches.
- **The doors to other areas' numbered routines (c/anims_steps.c).** `enemy_step_<n>`: 29 routines `lda #n : jmp
  $B9BC42` into the enemies' numbered steps ($B6F54C, c/enemies_steps.c; 91 numbers, 2 and 78 empty); two that turn the object
  after such a step; two into the things' numbered calls ($B5F358, 47 numbers). $B9BC42 and $B9BCA0 themselves take the number
  from the script (command $84).
- **Map and scenes (c/anims_scenes.c).** Chance (one of two, 31 of 32), steps of the objects of the map and the cut scenes, a
  count that goes to the sound area as a pitch (`count_up_pitch` $B9BEC3).

## Tables in ROM
| address | entries | layout |
|---|---|---|
| $B9A753, $B9A7C4, $B9A823 | 4 each | state, the animal's animation (words), by animal: elephant, bird, swordfish, spider; for standing, walking, running |
| $B9B1B3 | 8 words | engine's (first animations of the animals, docs/objects.md) |
| $B9BD8B | 8 words | which animation of a row for each eighth of the circle (`animate_by_angle`, $B9BD33) |
| $B9BF27, $B9BF59 | 8 words each | places in the script for `go_on_by_chance` ($B9BF05) and its second form ($B9BF37): four, and four more for when $1D47 is 2 (3) |

The code ends at $B9BF68. Behind it, up to $B9BFFF, lies a copy of older code of this bank, shifted; nothing reaches it.

## Bugs of the original (kept)
- **`show_turning` $B9A833 on an animal** returns without setting the carry: the answer "it turns" is whatever the first step of the
  new animation left in the carry. The C hands that on.
- **`leave_rope_speed` $B9AC50** halves the rope's speed for a Kong that leaves to the right and forgets it to the left. Never
  seen running in play; compared with invented values only.
- **`tint_off` $B9B063** clears the two colour bits of the other Kong's byte ($195A) also when it is called for the active Kong,
  whose byte ($1959) keeps them.
- **`asks_random_carry` $B9BDC0** answers with the carry that the random number routine leaves (bit 15 of Random1 before the call);
  the `and #7` behind the call does not touch the carry. Probably "one time in eight" was meant; it is one in two.
- **`let_go_riding` $B9AEC5**: the least speed of a thing that an animal lets go is tested on the wrong side when the Kong looks
  left: a Kong going right faster than a pixel a frame leaves the thing a small speed to the right.
- **`hold_reversed` $B9B372, `hold_behind` $B9B399, `hold_looking_right` $B9B533 with nothing carried** work on "object 0": they change
  the word at $1E. The C does the same.
- **`show_running` $B9A7D4 with the partner on the shoulders** takes the row of "with a thing" (state $10, animation $12): there is
  no running for the team. Probably never reached, the team's states do not set the run flag.
- **`show_part` $B9BBAF, `hide_part` $B9BBC6 before the part exists.** They work on the object in +68, the owner's second part,
  which the owner makes in its first turn. The owner's first animation begins earlier, when the owner itself is made, and its
  script calls `show_part` at once: +68 is still 0, and the routine works on "object 0" (bit 14 of the word at $1E follows the
  owner, the word at $26 becomes 0). Seen in plain play: the hungry fish (type $384, animation $1B9), level 54, seeds 1, 3 and 4,
  logic frame 1339. The C does the same; its ASSUME allows 0 or an object.
- **Wait $B9BA29** (animation $180) falls into `remove_and_tell` ($B9BA37), which ends with `rts`, not with one of the two jumps of a wait: with
  +5C = 0 the processor returns to the address that the reader left on the stack for something else. No animation was
  seen doing it; the C has an ASSUME there (+5C is not 0).

## Never used (no script names them, no code calls them)
$B9A966 `asks_not_rising`, $B9AA94 `asks_roll_hit`, $B9B1C3 (`animate_mount`, the ridden animal's animation A), $B9B883 (a wait),
$B9BBE5, $B9BC12, $B9BC2B, $B9BC56, $B9BC65 (`enemy_step_58`, `_29`, `_1f`, `_12`, `_18`), $B9BCB4 `state_0`, $B9BE74
`asks_scene_start_200`. They are in C all the same and are compared with invented values only.
"No script names them" is from reading every script of the table $F90100 from its start to the next one's start
(`tools/anim_sweep.py`; the engine's list of the routines of command $85 was made the same way and agrees).

## Not in C, and why
- **$B9BC42 and $B9BCA0 were not in C at first**: the two doors with the number in the script's word (`jsl $B6F54C : rts`, `jsl $B5F358 : rts`; command
  $84, the animations $353-$355 and others). Their C would be one call of `original()`. It was written and compared: of 34447 and
  5088 real calls 17626 and 1543 were compared, and of 536689 and 100656 calls with invented values 33 and 2 differed
  (`tools/ccheck.py anims --levels all --fuzz 60`, levels 86 and 33). **The cause is in the comparison, not in the C**, and it is
  one cause for both:
  - `original(addr, RTL)` (pc/src/native.c, `original_pushed`) pushes the bank and the word $FFFE as the return address and runs
    until the program counter is $FFFF of that bank. The original's own `jsl` at $B9BC42 leaves $B9BC45 there (at $B9BCA0: $B9BCA3).
  - A step that reads through a pointer which an invented value has turned into an address of the stack page therefore reads
    another word on the two sides. Step $42 ($B6FCFA) loads X from +5C of the object being run and takes `$30,x`, negated, as a
    speed into $1A. With +5C = $01C4 that is the word at $01F4, the return address: the original has $BC45 and writes $43BB, the C
    side has $FFFE and writes $0002. Printed: "W001A:BB/02 W001B:43/00" (level 90, 1 of 25139 invented calls of `enemy_step_42`).
  - The "second kind" (call $1A, $B5F997: does the ball touch the Kong that throws, the object in $1BB9): the box of that object
    is read through $1BB9. The two box words that differed do so by the same amount on both, $BE83 against $01DE and $EF24 against
    $327F, each $BCA5 apart = $BCA3 - $FFFE: the two return addresses. Printed again with the routine alone
    (build/scratch/anims/steps_plain.txt, level 33): "STATE thing_call_1a: 001F7:FE(DF) 001F8:FF(80)" with "W00D3:A5/00(was 01)
    W00D4:4A/8D(was 3F)". That the pointer is $1BB9 is shown by the ASSUME on it: with it, and `original()` as it is, the same run
    has no difference ("4 PASS, 28 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 33 routines; 6 runs, 0 broken; 553931 comparisons").
  - Tried: a test build in which `original()` can be given the caller's return address (`original_from(addr, ret, to)`, three
    lines in native.c; the patch is build/scratch/anims/original_from.diff, proposed to the lead). The same six levels, `--fuzz
    60 --force 100000`, both doors and the 33 routines: without it "3 PASS, 29 FORCED, 0 THIN, 0 WEAK, 1 FAIL", with it "4 PASS,
    29 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 33 routines; 6 runs, 0 broken; 585091 comparisons".
  **Since then** `original_from()` is in pc/src/native.c (the lead's), c/anims_steps.c uses it, and the two doors are in C
  (`script_enemy_step`, `script_thing_call`: 35 routines in the file). The two ASSUMEs that named the fields' writers
  (`enemy_step_42`: +5C; `thing_call_1a`: $1BB9) were taken out again: they were true, but with the right return address nothing
  needs them, and they threw invented calls away.

## Who calls what: seen in play
`c/anims.h` has a switch for this: a program built with `PC_DEFS=-DANIMS_WATCH` prints a line for every entry into a routine of
this area (address, type and animation of the object in X, type of the object being run). `tools/anim_watch.sh` plays one
level or replay with this area's C in place and adds the lines up; `tools/anim_map.py` makes the table below from that, from the
scripts (`tools/anim_sweep.py`: which animation names which routine with which command) and from the comparison's output;
`tools/anim_map.py --list` and `tools/anim_where.py` say for a routine that nothing entered which kinds of things begin with the
animations that name it and in which levels they stand.

Columns: "named by" = command and the animations (numbers of $F90100, hexadecimal; more than ten are cut) whose scripts name the
routine; "no script" = only code reaches it. "entered in play" = how often plain play entered it from a script or from the
original's code, and the types of the objects that were in X (the C of this area calling its own function does not count, so
`show_walking` and four others show less than they are used). "Kong placed" = entries in the scenarios an_visit and an_animal (below), in which the Kongs' place is written but everything else
plays: counted apart from plain play. "planted" = entries in the scenario an_kong, in which the animation itself is written: not counted.
"compared" = the result of the comparison with the original's code and the number of real calls compared.

### c/anims_walk.c
| address | name in C | named by (command, animations) | entered in play: by | compared: result, real calls compared |
|---|---|---|---|---|
| $B9A65D | walk_when_wanted | $85 1 88 2B B2 42 72 F9 | 523051: ScreenKong, Kong 1, Kong 2; Kong placed: 31161: ScreenKong, Kong 1, Kong 2; planted: 34 | PASS 22989 |
| $B9A683 | stand_when_slow | $83 2 4 89 8B 12 99 2C B3 43 44 | 21150: ScreenKong, Kong 1, Kong 2; Kong placed: 2930: Kong 1, ScreenKong; planted: 18 | PASS 4138 |
| $B9A6A0 | walk_on | $85 2 89 43 | 191063: ScreenKong, Kong 1, Kong 2; Kong placed: 32925: Kong 1, ScreenKong; planted: 37 | PASS 14711 |
| $B9A6C7 | run_on | $85 4 8B 44 | 29269: Kong 1, Kong 2; Kong placed: 1299: Kong 1; planted: 148 | PASS 12060 |
| $B9A6EE | show_standing_far | no script; code | 25: $063, Kong 1, IdleThing | PASS 12 |
| $B9A6F2 | show_standing | $83 10 97 52 53 5D 61 6C 6D 70 7A | 48: Kong 1, Kong 2; Kong placed: 2: Kong 1; planted: 2 | PASS 167 |
| $B9A763 | show_walking | no script; code | not entered | PASS 190 |
| $B9A7D4 | show_running | no script; code | not entered | PASS 110 |
| $B9A833 | show_turning | $85 2C B3 59 63 65 | 4067: Kong 1, MapMovingPicture, Kong 2; Kong placed: 1904: Kong 1; planted: 85 | PASS 15141 |
| $B9A8A3 | show_landing_far | no script; code | 57: Kong 1, IdleThing, Kong 2; Kong placed: 40: Kong 1 | PASS 61 |
| $B9A8A7 | show_landing | $83 15 9C 32 B9 50 51 54 | 104: Kong 1, Kong 2; Kong placed: 27: Kong 1; planted: 13 | PASS 94 |
| $B9A8B0 | show_moving | $83 5 7 8A 8C 8E 14 9B 2A 2D B1 ... (14) | 1910: Kong 1, ScreenKong, Kong 2; Kong placed: 12: Kong 1; planted: 10 | PASS 593 |
| $B9A8D9 | show_falling | no script; code | not entered | PASS 18 |

### c/anims_kong.c
| address | name in C | named by (command, animations) | entered in play: by | compared: result, real calls compared |
|---|---|---|---|---|
| $B9A91E | asks_up_held | $81 54 | Kong placed: 2: Kong 1 | WEAK 2 |
| $B9A928 | asks_on_ground | $81 5 8C | Kong placed: 5: Kong 1 | WEAK 5 |
| $B9A931 | asks_in_air | $81 5 8C | Kong placed: 2: Kong 1 | WEAK 2 |
| $B9A93C | asks_faster_than_2 | $81 5 | 929: Kong 1; Kong placed: 7: Kong 1; planted: 7 | WEAK 379 |
| $B9A94F | asks_not_slow | $81 5 | 893: Kong 1; Kong placed: 6: Kong 1; planted: 6 | WEAK 370 |
| $B9A962 | asks_rising | $81 1F A6 | not entered | NODATA 0 |
| $B9A966 | asks_not_rising | no script; code | not entered | NODATA 0 |
| $B9A983 | asks_falling_in_picture | $81 21 A8 | not entered | NODATA 0 |
| $B9AA07 | return_on_protest | $85 5 8C | 22298: Kong 1, Kong 2; Kong placed: 191: Kong 1; planted: 188 | PASS 8633 |
| $B9AA15 | look_along_52 | $85 6 8D 36 | not entered | THIN 0 |
| $B9AA24 | return_after_duck | $85 7 8E | Kong placed: 5497: Kong 1 | PASS 1575 |
| $B9AA34 | asks_outside_level | $81 88 | 50: ScreenKong, Kong 2; Kong placed: 9: ScreenKong | WEAK 14 |
| $B9AA3F | partner_sound | $83 88 | not entered | THIN 0 |
| $B9AA84 | want_roll_speed | $83 5 8C | 926: Kong 1, Kong 2; Kong placed: 6: Kong 1; planted: 7 | PASS 385 |
| $B9AA94 | asks_roll_hit | no script; code | not entered | FORCED 0 |
| $B9AAA4 | end_roll | $83 5 8C | Kong placed: 4: Kong 1 | PASS 4 |
| $B9AAEE | return_on_ground | $85 9 | 5736: Kong 1; Kong placed: 6188: Kong 1; planted: 70 | PASS 4078 |
| $B9AAFA | roll_on | $85 A | 17559: Kong 1; Kong placed: 689: Kong 1; planted: 285 | PASS 3394 |
| $B9AB12 | skip_from_pictures | $83 B | 2060: Kong 1; Kong placed: 221: Kong 1; planted: 17 | PASS 52 |
| $B9AB24 | land_at_touch | $85 D 38 BF 94 96 | Kong placed: 35: Kong 1 | PASS 30 |
| $B9AB2F | asks_no_counter | $81 39 C0 | not entered | NODATA 0 |
| $B9AB3F | begin_jump | $86 8 8F 24 AB 2F B6 | 2395: Kong 1, Kong 2; Kong placed: 36: Kong 1; planted: 23 | PASS 624 |
| $B9AB62 | begin_ride_jump | $83 46 76 | Kong placed: 25: Kong 1 | PASS 20 |
| $B9AB85 | begin_drop | no script; code | not entered | FORCED 0 |
| $B9AB97 | hurry_when_falling | $85 90 95 77 10B | Kong placed: 4: Kong 2 | PASS 4 |
| $B9ABA2 | hurry_near_ground | $85 9 E 90 93 47 58 77 78 FF 84 | 35179: Kong 1, ScreenKong, Kong 2; Kong placed: 1702: Kong 1; planted: 249 | PASS 8664 |
| $B9ABC0 | landed_if_standing | $83 9 E 25 AC | 3438: Kong 1; Kong placed: 138: Kong 1; planted: 48 | PASS 1008 |
| $B9ABC8 | landed_on_foot | $83 9 C E 90 93 30 31 B7 B8 | 629: Kong 1, Kong 2; Kong placed: 192: Kong 1; planted: 10 | PASS 411 |
| $B9ABCD | landed_riding | $83 47 48 77 78 FF | Kong placed: 14: Kong 1 | PASS 13 |
| $B9ABD2 | come_down | $83 B 91 26 AD | 1162: Kong 1, Kong 2; Kong placed: 181: Kong 1; planted: 9 | PASS 546 |
| $B9ABE6 | leap_off_rope | $83 A0 A5; $86 19 1E | 72: Kong 1; Kong placed: 15: Kong 1; planted: 4 | PASS 49 |
| $B9ABF7 | drop_off_rope | $83 A1; $86 1A | 17: Kong 1; planted: 2 | PASS 3 |
| $B9AC04 | hang_or_move | $85 16 9E | 3919: Kong 1, Kong 2; Kong placed: 20091: Kong 1, Kong 2; planted: 11 | PASS 3974 |
| $B9AC15 | rope_animation_speed | $85 18 9F | 2589: Kong 1, Kong 2; Kong placed: 1117: Kong 1; planted: 353 | PASS 1739 |
| $B9AC31 | hang_when_stopped | $83 18 9F | 239: Kong 1; Kong placed: 105: Kong 1; planted: 25 | PASS 198 |
| $B9AC50 | leave_rope_speed | no script; code | not entered | PASS 5 |
| $B9AC95 | speed_up_and_ask_5e | $81 9D | 6: Kong 2; Kong placed: 1: Kong 2; planted: 1 | PASS 5 |
| $B9ACA9 | climb_or_turn | $85 1B A2 | Kong placed: 295: Kong 1 | PASS 224 |
| $B9ACBD | turn_on_rope | no script; code | 247: Kong 1; planted: 99 | PASS 289 |
| $B9ACD1 | climb_on | $85 1C A3 | Kong placed: 8: Kong 1 | PASS 6 |
| $B9AD05 | hang_when_not_climbing | $83 1C A3 | not entered | FORCED 0 |
| $B9AD21 | carry_in_front | $83 10 C3 | 12: Kong 1, Kong 2; planted: 2 | PASS 9 |
| $B9AD28 | carry_behind | $83 14 6A | not entered | FORCED 0 |
| $B9AD2F | set_carry_flag_14 | $83 10 97 6A | 14: Kong 1, Kong 2; planted: 4 | PASS 12 |
| $B9AD36 | carry_or_land | $85 11 | 30: Kong 1 | PASS 12 |
| $B9AD41 | carry_on | $85 12 99 | not entered | FORCED 0 |
| $B9ADAA | slow_and_turn | $85 28 AF | Kong placed: 61646: Kong 1, Kong 2 | PASS 4286 |
| $B9ADC7 | carry_or_land_2 | $85 98 | not entered | FORCED 0 |

### c/anims_carry.c
| address | name in C | named by (command, animations) | entered in play: by | compared: result, real calls compared |
|---|---|---|---|---|
| $B9AD6C | set_down | $83 14 9B 53 | not entered | FORCED 0 |
| $B9ADD2 | drop_and_brake | $83 15 9C 54 | 8: Kong 1, Kong 2; Kong placed: 2: Kong 1; planted: 4 | PASS 8 |
| $B9ADFB | throw_carried | $83 15 9C 54 | 8: Kong 1, Kong 2; Kong placed: 2: Kong 1; planted: 3 | PASS 7 |
| $B9AEAD | drop_state | $83 70 | not entered | FORCED 0 |
| $B9AEC5 | let_go_riding | $83 70 | not entered | FORCED 0 |
| $B9AF4B | put_carried_beside | no script; code | not entered | THIN 0 |
| $B9AF6E | set_down_riding | $83 6C | not entered | FORCED 0 |
| $B9B0C3 | fling_partner | $83 32 B9 | not entered | FORCED 0 |
| $B9B372 | hold_reversed | $83 52 | Kong placed: 2: Kong 1 | PASS 2 |
| $B9B399 | hold_behind | $83 53 | not entered | FORCED 0 |
| $B9B533 | hold_looking_right | $83 6C | not entered | FORCED 0 |
| $B9B9D2 | carry_begins | $83 158 15D 15F 14F 152 165 168 16D 234 | 14: $2C0, $2CC, $2D4, Beetle; Kong placed: 2: $2C0; planted: 2 | PASS 12 |
| $B9B9D9 | put_down | $83 159 15E 160 150 153 166 169 16E 235 | 3: Beetle | PASS 3 |

### c/anims_hurt.c
| address | name in C | named by (command, animations) | entered in play: by | compared: result, real calls compared |
|---|---|---|---|---|
| $B9AF9C | spawn_0a | $83 1F | not entered | FORCED 0 |
| $B9AFA4 | sound_in_kind_3 | $83 1F 21 A6 A8 | not entered | FORCED 0 |
| $B9AFB4 | begin_hurt_run | $83 21 A8 | not entered | THIN 0 |
| $B9AFCD | leap_away | $83 22 A9 | not entered | THIN 0 |
| $B9AFD8 | fallen_bounce_slower | $83 1F 34 | not entered | FORCED 0 |
| $B9AFDF | fallen_bounce | $83 A6 | not entered | THIN 0 |
| $B9AFE7 | fade_out_lost | $83 1F A6 4B 62 6E 7B | not entered | FORCED 0 |
| $B9B000 | asks_flag_15_clear | $81 1F 21 A6 A8 | not entered | NODATA 0 |
| $B9B015 | tint_1 | $83 1F 21 A6 A8 | not entered | THIN 0 |
| $B9B03C | tint_2 | $83 1F 21 A6 A8 | not entered | THIN 0 |
| $B9B063 | tint_off | $83 1F 21 A6 A8 | not entered | THIN 0 |
| $B9B0A2 | slow_down_in_air | $85 BA | not entered | FORCED 0 |
| $B9B0BD | asks_speed_wanted | $81 BD | not entered | NODATA 0 |

### c/anims_animals.c
| address | name in C | named by (command, animations) | entered in play: by | compared: result, real calls compared |
|---|---|---|---|---|
| $B9B1CC | go_on_when_active_moves_2 | $85 C8 | not entered | FORCED 0 |
| $B9B1D1 | go_on_when_active_moves | $85 41 | Kong placed: 543: Elephant | PASS 407 |
| $B9B1E4 | asks_active_wants_speed | $81 41 C8 | Kong placed: 45: Elephant | WEAK 38 |
| $B9B1EF | sound_by_facing | $83 43 44 57 | Kong placed: 51: Kong 1 | PASS 46 |
| $B9B1FE | stand_or_state_6c | $83 4A | not entered | FORCED 0 |
| $B9B20C | animate_by_speed | $85 4D 112 | not entered | THIN 0 |
| $B9B21B | suck_on | $85 4E | not entered | THIN 0 |
| $B9B22F | drink_at_water | $83 4F | Kong placed: 11: Kong 1 | PASS 9 |
| $B9B2A5 | drink_on | $85 4F | not entered | THIN 0 |
| $B9B2D4 | take_water | $83 4F | not entered | FORCED 0 |
| $B9B2E7 | watch_buttons_until_landed | $85 51 | Kong placed: 65: Kong 1 | PASS 51 |
| $B9B2FF | stand_and_watch_buttons | $85 50 | Kong placed: 506: Kong 1 | PASS 359 |
| $B9B30C | asks_no_spray | $81 50 51 | Kong placed: 26: Kong 1 | WEAK 22 |
| $B9B312 | asks_looks_against | $81 50 51 | not entered | NODATA 0 |
| $B9B31D | asks_up | $81 50 51 | not entered | NODATA 0 |
| $B9B327 | asks_spray_and_6c | $81 50 51 | not entered | NODATA 0 |
| $B9B335 | asks_protest | $81 50 51 | not entered | FORCED 0 |
| $B9B340 | spray | $83 50 51 | not entered | FORCED 0 |
| $B9B359 | spray_2 | $83 50 51 | not entered | FORCED 0 |
| $B9B3B3 | asks_looks_unlike_5e | $81 55 | not entered | NODATA 0 |
| $B9B3BE | push_off | $86 55 | not entered | THIN 0 |
| $B9B3FD | begin_state_6c | $83 56 58 | not entered | FORCED 0 |
| $B9B413 | spawn_22 | $83 57 | not entered | FORCED 0 |
| $B9B41B | spawn_24 | $83 57 | not entered | FORCED 0 |
| $B9B423 | begin_state_6d | $83 58 | not entered | FORCED 0 |
| $B9B43A | launch_by_kind | $83 110 115 11C 118 | not entered | THIN 0 |
| $B9B45E | begin_strike | $83 5D | not entered | THIN 0 |
| $B9B473 | protest_as_animal | $85 5D | not entered | FORCED 0 |
| $B9B487 | stand_unless_held | $85 5E | not entered | THIN 0 |
| $B9B49A | charge_when_let_go | $85 5E | not entered | THIN 0 |
| $B9B4D0 | stand_when_slower_60 | $85 60 | not entered | THIN 0 |
| $B9B4DF | asks_looks_against_2 | $81 69 | Kong placed: 120: Kong 1 | WEAK 97 |
| $B9B4EA | fire_shot | $83 69 | Kong placed: 60: Kong 1 | PASS 48 |
| $B9B50D | forget_protest | $83 50 51 69 | Kong placed: 60: Kong 1 | PASS 46 |
| $B9B514 | go_on_at_protest | $85 69 | Kong placed: 600: Kong 1 | PASS 420 |
| $B9B525 | turn_or_stand | $85 6B | not entered | FORCED 0 |
| $B9B547 | animate_by_speed_and_turn | $85 73 FA 7C 103 119 | not entered | THIN 0 |
| $B9B55C | leave_web_when_gone | $85 122 | not entered | THIN 0 |
| $B9B57B | clear_web_flag | $83 122 | not entered | FORCED 0 |

### c/anims_things.c
| address | name in C | named by (command, animations) | entered in play: by | compared: result, real calls compared |
|---|---|---|---|---|
| $B9B592 | turn_with_11f | $85 11E | Kong placed: 110: RunCompanion | THIN 0 |
| $B9B667 | follow_unless_0 | $85 3B | not entered | THIN 0 |
| $B9B66F | follow_unless_6 | $85 3B | not entered | THIN 0 |
| $B9B690 | follow_unless_0_kong_2 | $85 C2 | not entered | THIN 0 |
| $B9B698 | follow_unless_6_kong_2 | $85 C2 | not entered | THIN 0 |
| $B9B6DC | five_times_its_animation | no script; code | 1239: Kong 1 | WEAK 1069 |
| $B9B837 | turn_over_this | $83 20F 24F 2CB | Kong placed: 66: Missile | PASS 53 |
| $B9B841 | remove_when_away | $85 18C | not entered | FORCED 0 |
| $B9B84C | remove_and_end_script | $83 128 173 178 179 17A 12B 12C 12D 133 134 ... (12) | 922: FallAndLand, MovingPicture, AnimatedPicture, MovesAndShows and 5 more; Kong placed: 215: PlainPicture, FallAndLand, AnimatedPicture, MovingPicture and 1 more; planted: 32 | PASS 545 |
| $B9B867 | turn_to_wanted | no script; code | 12854: Swimmer, LabBoss, Beetle, Carrier and 5 more | PASS 7183 |
| $B9B88A | next_state_of | $83 123 144 145 146 147 1C4 21A 25F 269 270 ... (24) | 137: SwingingArm, Spiny, WaterBossPart, LabBoss and 7 more; Kong placed: 33: Bomb, Koin, KongLetter; planted: 1 | PASS 95 |
| $B9B88D | turn_to_far_kong | no script; code | 18197: Buzzer, Swimmer | PASS 8013 |
| $B9B8B1 | turn_to_near_kong | no script; code | 7328: Carrier, Lantern, Cargo; planted: 3004 | PASS 4143 |
| $B9B8D5 | go_on_when_told | $85 124 | 2714172: OnlyAnimate; Kong placed: 126720: OnlyAnimate; planted: 7920 | PASS 215748 |
| $B9B8E8 | asks_1600_clear | $81 125 | 1015: FallAndLand; Kong placed: 48: FallAndLand; planted: 3 | PASS 576 |
| $B9B8F4 | leap_up_right | $83 125 | 1016: FallAndLand; Kong placed: 48: FallAndLand; planted: 3 | PASS 577 |
| $B9B90D | set_1602 | $83 128 | 338: FallAndLand; Kong placed: 16: FallAndLand; planted: 1 | PASS 192 |
| $B9B914 | show_layer_1_only | $83 128 | 338: FallAndLand; Kong placed: 16: FallAndLand; planted: 1 | PASS 192 |
| $B9B921 | shift_none | $83 129 | 339: HangBelow; Kong placed: 16: HangBelow; planted: 1 | PASS 192 |
| $B9B927 | shift_4_8 | $83 129 | 339: HangBelow; Kong placed: 16: HangBelow; planted: 1 | PASS 192 |
| $B9B92D | shift_8_16 | $83 129 | 678: HangBelow; Kong placed: 32: HangBelow; planted: 2 | PASS 384 |
| $B9B933 | go_on_when_a35a | $85 129 | 14917: HangBelow; Kong placed: 704: HangBelow; planted: 44 | PASS 6493 |
| $B9B93F | asks_all_three | $81 17F | Kong placed: 4: GoalFlag | WEAK 4 |
| $B9B957 | next_tiles | $83 14C | Kong placed: 455: BonusBanana | PASS 308 |
| $B9B963 | asks_state_set | $81 144 145 146 147 | 323: KongLetter; Kong placed: 138: KongLetter; planted: 22 | WEAK 212 |
| $B9B969 | asks_exit_bit | $81 14A | not entered | FORCED 0 |
| $B9B98A | effect_without_partner | $83 15C | 535: HalfwayBarrel, PartnerBarrel, $2CC, SecondKongWaits; Kong placed: 77: PartnerBarrel, $2CC; planted: 3 | PASS 240 |
| $B9B99A | two_palettes_on | $83 15E 163 | not entered | THIN 0 |
| $B9B9A2 | two_palettes_off | $83 15D 161 162 163 | not entered | FORCED 0 |
| $B9BA23 | stay_on_water | $85 179 | Kong placed: 2064: PlainPicture | PASS 957 |
| $B9BA37 | remove_and_tell | $83 180 | 1: $2EC | PASS 1 |
| $B9BA43 | animate_by_5e | $85 181 | Kong placed: 4933: $2F0 | PASS 995 |
| $B9BA52 | go_on_when_5e_clear | $85 182 | not entered | THIN 0 |
| $B9BA5E | animation_182_when_5e | $85 182 | not entered | THIN 0 |

### c/anims_enemies.c
| address | name in C | named by (command, animations) | entered in play: by | compared: result, real calls compared |
|---|---|---|---|---|
| $B9BA7A | asks_faces_kong | $81 138 | not entered | NODATA 0 |
| $B9BA89 | asks_kong_not_far_right | $81 138 | not entered | NODATA 0 |
| $B9BA96 | turn_with_136 | $85 135 | 11091: Walker, WheelRunner; Kong placed: 698: Walker; planted: 1022 | PASS 3788 |
| $B9BA9C | turn_with_13f | $85 13E | Kong placed: 13570: Swimmer | PASS 1328 |
| $B9BAA2 | turn_far_with_142 | $85 141 | Kong placed: 4972: Swimmer | PASS 1009 |
| $B9BAA8 | turn_far_with_13a | $85 139 | Kong placed: 12064: Buzzer | PASS 3114 |
| $B9BAAE | turn_swinging_13c | $85 13B | Kong placed: 5804: Buzzer | PASS 1037 |
| $B9BAB7 | turn_when_swinging | no script; code | 6688: Buzzer | PASS 2987 |
| $B9BB02 | next_tiles_2 | $83 132 | Kong placed: 663: SpatBall | PASS 421 |
| $B9BB0E | animation_half_speed | $83 1CA | Kong placed: 698: SwarmOne | PASS 541 |
| $B9BB14 | animation_full_speed | $83 1CA | Kong placed: 694: SwarmOne | PASS 534 |
| $B9BB19 | shift_kept_0 | $83 215 | 3: Koin; planted: 1 | PASS 5 |
| $B9BB1E | shift_kept_4 | $83 215 | 6: Koin; planted: 2 | PASS 11 |
| $B9BB23 | shift_kept_8 | $83 215 | 3: Koin; planted: 1 | PASS 6 |
| $B9BB3E | lower_priority | $83 2A1 | not entered | FORCED 0 |
| $B9BB46 | turn_to_kong_with_2b4 | $85 2B3 | not entered | THIN 0 |
| $B9BB4C | shift_up_0 | $83 279 | Kong placed: 14: JumpingPlatform | PASS 10 |
| $B9BB4F | shift_up_2 | $83 279 | Kong placed: 11: JumpingPlatform | PASS 9 |
| $B9BB54 | shift_up_4 | $83 279 | Kong placed: 6: JumpingPlatform | PASS 6 |
| $B9BB5A | turn_with_2aa | $85 2A9 | 2495: LabBoss | PASS 19 |
| $B9BB60 | turn_with_2c7 | $83 2A9 | 33: LabBoss | PASS 1 |
| $B9BB66 | turn_with_2bf | $85 2CC | not entered | THIN 0 |
| $B9BB6C | turn_to_kong_with_272 | $85 271 | not entered | THIN 0 |
| $B9BB72 | turn_to_kong_with_278 | $85 277 | Kong placed: 2262: Cargo | PASS 1445 |
| $B9BB78 | turn_with_275 | $85 274 | not entered | THIN 0 |
| $B9BB96 | turn_with_22c | $85 22B | not entered | FORCED 0 |
| $B9BBA9 | turn_to_kong_with_23a | $85 239 | not entered | THIN 0 |
| $B9BBAF | show_part | $83 1B3 1B4 1B5 1B7 1B8 1B9 1BA 1BB 1BD | Kong placed: 475: DeepFish, HungryFish | PASS 358 |
| $B9BBC3 | show_it | $83 21E 268 291 292 | Kong placed: 8: Thrower | PASS 95 |
| $B9BBC6 | hide_part | $83 1B3 1B4 1B7 1B8 | Kong placed: 399: DeepFish, HungryFish | PASS 269 |
| $B9BBC9 | hide_it | $83 267 268 291 292 | Kong placed: 10: Thrower | PASS 71 |
| $B9BBCF | animation_faster | $85 261 | not entered | FORCED 0 |
| $B9BBDA | animation_slower | $85 263 266 | not entered | FORCED 0 |
| $B9BC79 | asks_boss_not_rising | $81 1D2 | not entered | NODATA 0 |
| $B9BC83 | asks_boss_slower | $81 1D2 | not entered | NODATA 0 |
| $B9BCA5 | animate_by_direction_unless | $85 309 30A 30B 30C 30D | 26323: MapKong; Kong placed: 684: MapKong | PASS 3074 |
| $B9BCB4 | state_0 | no script; code | not entered | THIN 0 |
| $B9BCB7 | animate_by_direction_80 | $85 2E9 2EA 2EB 2EC 2ED 348 349 34A 34B 34C | 198610: MapKong, EndWithParts; Kong placed: 2181: MapKong; planted: 6 | PASS 10583 |
| $B9BCBC | animate_by_direction | no script; code | not entered | PASS 8173 |
| $B9BD14 | animate_as_owner | $85 2EE 2EF 2F0 2F1 2F2 2F3 2F4 2F5 2F6 2F7 ... (27) | 26320: MapKong | PASS 1524 |
| $B9BD33 | animate_by_angle | $85 313 314 315 316 317 | 243928: MapKong; Kong placed: 3517: MapKong | PASS 12194 |

### c/anims_scenes.c
| address | name in C | named by (command, animations) | entered in play: by | compared: result, real calls compared |
|---|---|---|---|---|
| $B9BD9B | asks_coin | $81 2D7 | 1942: MapWalker, MapMovingPicture | PASS 253 |
| $B9BDA8 | step_left_8 | $83 2DB | 6: MapWalker | PASS 1 |
| $B9BDB1 | animation_2e3_from_picture | $83 2E1 | 54: MapBoothKeeper | PASS 3 |
| $B9BDC0 | asks_random_carry | $81 2E5 | 43: MapMovingPicture | PASS 2 |
| $B9BDC8 | clear_map_flag_8 | $83 32C | 1: MapPicture | PASS 1 |
| $B9BDD7 | count_down_062d | $85 32E | not entered | THIN 0 |
| $B9BE03 | restore_5e | $83 332 | 8: MapBear | PASS 2 |
| $B9BE0C | tell_owner | $83 332 | 8: MapBear | PASS 2 |
| $B9BE11 | set_061f_bit_13 | $83 330 | 5: MapBear | PASS 4 |
| $B9BE18 | asks_mostly | $81 87 10E 32E 345 358 35A C7 | not entered | FORCED 0 |
| $B9BE25 | asks_5c_clear | $81 333 | 18926: MapPicture | PASS 1139 |
| $B9BE2F | asks_not_five_wheels_sound | $81 342 343 | 2791: MapAnimated | PASS 165 |
| $B9BE45 | asks_not_five_wheels | $81 344 | 163: MapAnimated | WEAK 4 |
| $B9BE54 | step_y_by_6c | $83 321 | 37: MapCarrier | PASS 9 |
| $B9BE6B | set_5c_of_18 | $83 321 | 20: MapCarrier | PASS 5 |
| $B9BE74 | asks_scene_start_200 | no script; code | not entered | NODATA 0 |
| $B9BE7B | camera_at_100 | $83 351 | not entered | FORCED 0 |
| $B9BE85 | script_xtarget | $84 353(A=0) 353(A=F930) 353(A=400) 354(A=190) 354(A=0) 354(A=40) 354(A=80) 354(A=100) 354(A=180) 354(A=200) ... (13) | not entered | THIN 0 |
| $B9BE88 | script_yspeed | $84 353(A=F440) 354(A=FD80) | not entered | THIN 0 |
| $B9BE8B | spawn_3ea | $83 353 | not entered | FORCED 0 |
| $B9BE93 | spawn_3ec | $83 354 | not entered | FORCED 0 |
| $B9BE9B | spawn_3ee_and_keep | $83 357 | not entered | FORCED 0 |
| $B9BEA9 | lead_kept | $85 357 | not entered | THIN 0 |
| $B9BEC3 | count_up_pitch | $83 35F | not entered | THIN 0 |
| $B9BED4 | spawn_34e | $83 35E 362 361 360 35F | not entered | FORCED 0 |
| $B9BEDC | go_on_unless_69 | $83 364 | not entered | THIN 0 |
| $B9BEEA | stop_kept_animation | $83 364 | not entered | THIN 0 |
| $B9BEF3 | run_kept_animation | $83 364 | not entered | THIN 0 |
| $B9BEFC | x_speed_0 | $83 366 | not entered | THIN 0 |
| $B9BEFF | x_speed_180 | $83 366 | not entered | THIN 0 |
| $B9BF05 | go_on_by_chance | $85 369 | not entered | THIN 0 |
| $B9BF37 | go_on_by_chance_2 | $85 36C | not entered | THIN 0 |

### c/anims_steps.c
| address | name in C | named by (command, animations) | entered in play: by | compared: result, real calls compared |
|---|---|---|---|---|
| $B9BB7E | step_38_and_turn | $85 26E | not entered | FORCED 0 |
| $B9BB8A | step_35_and_turn | $85 22A | not entered | FORCED 0 |
| $B9BBE5 | enemy_step_58 | no script; code | not entered | FORCED 0 |
| $B9BBEA | enemy_step_00 | $85 1B9 1BA 1BB 1BC | Kong placed: 2260: HungryFish | PASS 781 |
| $B9BBEF | enemy_step_4c | $85 28C | not entered | FORCED 0 |
| $B9BBF4 | enemy_step_42 | $85 1BF | Kong placed: 26896: DeepFishSecond | PASS 2548 |
| $B9BBF9 | enemy_step_41 | $85 1B6 | Kong placed: 21142: DeepFish | PASS 2443 |
| $B9BBFE | enemy_step_3e | $85 288 28D 2A5 | not entered | FORCED 0 |
| $B9BC03 | enemy_step_39 | $85 27A | Kong placed: 268: JumpingPlatform | PASS 205 |
| $B9BC08 | enemy_step_2c | $85 25D | not entered | FORCED 0 |
| $B9BC0D | enemy_step_2a | $85 258 | Kong placed: 392: Biter | PASS 295 |
| $B9BC12 | enemy_step_29 | no script; code | not entered | FORCED 0 |
| $B9BC17 | enemy_step_27 | $85 250 251 | Kong placed: 25: Hopwalker | PASS 17 |
| $B9BC1C | enemy_step_26 | $85 23B | Kong placed: 1655: Walker2 | PASS 917 |
| $B9BC21 | enemy_step_21 | $83 224 | not entered | FORCED 0 |
| $B9BC26 | enemy_step_20 | $85 21F | not entered | FORCED 0 |
| $B9BC2B | enemy_step_1f | no script; code | not entered | FORCED 0 |
| $B9BC30 | enemy_step_01 | $85 1C6 | 13438: SwarmOne | PASS 865 |
| $B9BC35 | enemy_step_0c | $85 1F7 | not entered | FORCED 0 |
| $B9BC3A | enemy_step_0a | $85 1F6 | not entered | FORCED 0 |
| $B9BC3F | enemy_step_06 | $85 1EE | Kong placed: 189: Hopper | PASS 152 |
| $B9BC42 | script_enemy_step | $84 1AF(A=18) 1B4(A=4) 1B5(A=3) 1B5(A=4) 1C2(A=4A) 1C2(A=43) 1C3(A=4A) 1C3(A=43) 1C4(A=46) 1C4(A=47) ... (75) | 61631: Pacer, Hopwalker, Diver, DeepFishSecond and 29 more; planted: 5713 | PASS 572 |
| $B9BC47 | enemy_step_07 | $85 1A9 1AA 1AB | Kong placed: 430: BrittleFollower | PASS 321 |
| $B9BC4C | enemy_step_08 | $85 1AC | 1108: BrittleMover, BrittleFollower; Kong placed: 7190: BrittleMover | PASS 1300 |
| $B9BC51 | enemy_step_11 | $85 1FE | not entered | FORCED 0 |
| $B9BC56 | enemy_step_12 | no script; code | not entered | FORCED 0 |
| $B9BC5B | enemy_step_13 | $85 203 | Kong placed: 2832: Pacer | PASS 1229 |
| $B9BC60 | enemy_step_15 | $85 20B | Kong placed: 468: Pacer | PASS 1029 |
| $B9BC65 | enemy_step_18 | no script; code | not entered | FORCED 0 |
| $B9BC6A | enemy_step_1c | $85 201 | not entered | FORCED 0 |
| $B9BC6F | enemy_step_52 | $85 217 | Kong placed: 550: Koin | PASS 654 |
| $B9BC74 | enemy_step_53 | $85 219 21B | Kong placed: 57: Koin | PASS 63 |
| $B9BC98 | thing_call_2a | $85 297 | not entered | FORCED 0 |
| $B9BC9D | thing_call_1a | $85 1E0 1E4 1E9 | not entered | PASS 52 |
| $B9BCA0 | script_thing_call | $84 1C3(A=23) 21F(A=25) 22A(A=24) 258(A=25) 248(A=23) 291(A=2C) 291(A=2B) 291(A=E) 292(A=2C) 292(A=27) ... (66) | 11178: BossDust, Snowball, SeaShot, FallsToHeight and 18 more | PASS 38 |

## Scenarios of this area (cfg/scenarios.json)
- **an_visit:n**: the Kongs are put beside each thing of the level's list in turn (a write of their place and speed, 200 frames
  each; the list is read from the ROM by the rule), the pads change with each thing, the Kongs are kept alive. Everything else
  plays: the things' scripts run because a Kong is near. 27000 frames. Made for levels 38, 43, 47, 48, 52, 53, 56, 59, 65, 66,
  69, 71, 109 (chosen so that the things whose animations name not yet entered routines stand there): 58 routines more are
  entered than by plain play.
- **an_animal:n**: a level with an animal's crate. While no crate is in sight the Kongs are put beside each thing of the list in
  turn, 40 frames each; then the pads lead the Kong to the crate, every 150 frames it is put above it and falls on it, until an
  animal is ridden; then the buttons are pressed in turn, 20 frames each. Level 69: the swordfish ($23C) is ridden from logic
  frame 1775 to the end; level 37: animal $234 from 3122 to 7312. In 41, 70, 159 the crate is found and not opened, in 56 none
  is found (open; 136 and 158 were not tried again: their program's side did not end the first time, and the lead deleted them).
- **an_kong:n**: planted. Every 40 frames, when the active Kong is on the ground, it gets the next animation of the Kongs' on foot
  ($01-$44, $88-$CB) by a write of what SetAnimation writes (+40, +42, +44, +46, +48, +4A); when it is not on the ground again
  after 90 frames, or falls, it is put back where it stood. At the end one of the animations that end the level. The animations
  $45-$86 belong to animals and vehicles; without one the original itself stops (seen with $45 and $46), so they are left out.
  **Result: nothing gained for this area.** an_kong:37 writes 128 animations and enters 52 routines, every one of which plain play
  enters, too: the Kong's own state sets its animation again before the written script gets to its routines (probably). The
  animation would have to be written together with the state it belongs to. It did find the three things under "Open".
- A scenario that gave other objects the animations beside their own was tried and given up: the second write stopped the
  original (a thing's script counts its state up, and the state then points outside the type's list).

## Checked by (2026-12-25)
Results as the tools printed them. The program was built with `make pc PCB=build/anims AREA=anims`.

- **Comparison with the original's code**, every level (seed 1) and 16 replays (an_animal69, an_kong37, attract, beetle29, talkc,
  talkk, tkw, top, tov, boss29, boss31, throw32, th_throws, itema, two_team40, sign42: those that enter routines which the levels
  do not, and some more), `tools/ccheck.py anims --fuzz 60`, in two halves:
  levels 0-80: "anims: 59 PASS, 93 FORCED, 84 THIN, 3 WEAK, 0 FAIL, 27 NODATA of 266 routines; 81 runs, 0 broken; 5091409
  comparisons; 3635 of 3635 instructions run"; levels 81-160 and the replays: "anims: 79 PASS, 80 FORCED, 77 THIN, 6 WEAK, 1 FAIL,
  23 NODATA of 266 routines; 96 runs, 0 broken; 7577175 comparisons; 3635 of 3635 instructions run". The one FAIL is
  `enemy_step_42` (c/anims_steps.c, Not in C). Both halves together, the better result of each routine:

  | file | routines | PASS | WEAK | FORCED | THIN | NODATA | FAIL |
  |---|---|---|---|---|---|---|---|
  | c/anims_walk.c | 13 | 13 | 0 | 0 | 0 | 0 | 0 |
  | c/anims_kong.c | 48 | 21 | 3 | 8 | 9 | 7 | 0 |
  | c/anims_carry.c | 13 | 4 | 0 | 8 | 1 | 0 | 0 |
  | c/anims_hurt.c | 13 | 0 | 0 | 5 | 6 | 2 | 0 |
  | c/anims_animals.c | 39 | 0 | 0 | 16 | 16 | 7 | 0 |
  | c/anims_things.c | 34 | 16 | 2 | 4 | 11 | 1 | 0 |
  | c/anims_enemies.c | 41 | 12 | 0 | 5 | 20 | 4 | 0 |
  | c/anims_scenes.c | 32 | 12 | 1 | 6 | 12 | 1 | 0 |
  | c/anims_steps.c (then not published) | 33 | 2 | 0 | 30 | 0 | 0 | 1 |

  These two runs were made before the doors were moved from c/anims_enemies.c into c/anims_steps.c (no line of a routine
  changed). With the program as published, the attract mode and 14 levels: "anims: 59 PASS, 97 FORCED, 78 THIN, 3 WEAK, 0 FAIL,
  29 NODATA of 266 routines; 15 runs, 0 broken; 1072390 comparisons; 3626 of 3635 instructions run".
- **What FORCED, THIN and NODATA mean here.** 86 routines are entered by play and compared there (80 PASS, 6 WEAK: questions and
  the like, which change nothing). The other 180 no play enters: the table above says for each which animations name it. They are compared in
  invented calls only, about 40000 each, on the memory of the running levels.
  - NODATA, 22: all of them questions (`asks_...`) that no play asks. Their invented calls are compared (the carry is a named
    result), but a question changes nothing, and the tool counts only calls that change something. Not a pass by the tool's rule.
  - THIN, 75: more than half of the invented calls were thrown away as impossible. The reason is the same for all: a script's
    routine is entered with X = an object, the C says so (`script_object()`), and about 58 of 100 invented X are no object. For
    `put_carried_beside`, `follow_unless_...` (4), `show_part`, `hide_part`, `lead_kept`, `stop_kept_animation`,
    `run_kept_animation`, `begin_ride_jump`, `landed_riding`, `charge_when_let_go` it is 90 to 99 of 100, because a second word
    must be an object, too (what is carried, +5C), or the ridden animal one of the four. What was left, between 22 and 19000
    calls each, was compared without a difference, and every instruction of each was run.
  - FORCED, 82: the same without that.
  The honest sum: 86 of 266 routines are checked in play; 180 are checked against invented states only, which says that the C
  does what the code does, not that the code is called as this document says.
- **Results that callers read**: `tools/results.py anims` and `--pushed`: "results: 0 of 266 routines with a register or flag that
  callers read and the NATIVE line does not name; not followed: 109 calls and 1067 jumps through pointers". The routines are
  reached through the reader's pointer, so the tool finds callers for 15 only ("no caller known, so nothing checked here: 251"); the others' results were chosen by reading the
  reader (carry for questions, nothing else).
- **Lines and conditions**: `tools/ccov.py show build/anims anims -w` after the two runs: "ccov: 0 of 975 lines never run in a
  comparison; 0 of 176 lines with a condition never went every way".
- **Planted faults**, one in each file, all in one build: `walk_when_wanted` (<= for <), `hurry_near_ground` ($301 for $300),
  `carry_begins` ($8001), `begin_hurt_run` (+5C = 1), `asks_looks_against` (== for !=), `leap_up_right` ($201),
  `turn_when_swinging` ($0D for $0C), `asks_coin` (bit 1 for bit 0). `tools/ccheck.py anims --levels 58,40`: "33 PASS, 105 FORCED,
  66 THIN, 3 WEAK, 9 FAIL, 50 NODATA": each of the eight is among the FAIL (`asks_looks_against` twice, it has two entries;
  `turn_when_swinging` through `turn_swinging_13c`).
- **Whole plays with this C in place** (`tools/playcheck.py --only anims`, NATIVE_POISON=1): all levels, seed 1, and the attract
  mode: "161 of 162 plays identical, 64900 fingerprints, 1641537 calls of C, 0 places where the game itself breaks an ASSUME"; the
  one is "FAIL level 27 seed 1: time limit (NATIVE=0)", the play without any C, again so with 400 seconds (Open). The 16 replays:
  "16 of 16 plays identical, 13385 fingerprints, 269522 calls of C, 0 places where the game itself breaks an ASSUME".
- **The scenarios against the console** (`tools/pclockstep.py`): "an_kong:37 seed 1: OK 13367 logic frames identical",
  "an_animal:69 seed 1: OK 8374 logic frames identical".
- **After the rebuild against the engine, items and kernel published in the night, and with c/anims_steps.c** (same day, later):
  - The scenarios against the console: an_visit 47, 69, 38, 109, 52, 53, 71, 48, 59, 56, 65, 66, 43: each "OK" with 25717 to 26396
    logic frames identical ("5 of 5 runs identical", "6 of 6 runs identical", and 47, 69 before them); an_animal 37, 41, 70, 159,
    56: "5 of 5 runs identical".
  - `tools/ccheck.py anims --fuzz 60` (NATIVE_POISON=1) over these replays: an_visit47, an_visit109: "anims: 56 PASS, 96 FORCED,
    72 THIN, 5 WEAK, 0 FAIL, 37 NODATA of 266 routines; 2 runs, 0 broken; 626561 comparisons; 4323 of 4408 instructions run";
    an_visit 69, 38, 52, 48, 56, 66, an_animal 69, 37: "anims: 91 PASS, 81 FORCED, 65 THIN, 11 WEAK, 0 FAIL, 18 NODATA of 266
    routines; 8 runs, 0 broken; 2407232 comparisons; 4408 of 4408 instructions run"; an_visit 53, 71, 59, 65, 43: "anims: 48 PASS,
    89 FORCED, 83 THIN, 5 WEAK, 0 FAIL, 41 NODATA of 266 routines; 5 runs, 0 broken; 1421413 comparisons; 4401 of 4408
    instructions run".
  - **All runs together** (the two halves above without the old line of `enemy_step_42`, which was the C before its ASSUME;
    `tools/anim_map.py`): "347 plays; 266 routines; entered by play 81, only with the Kong placed 58, by nothing 127; compared: 131
    PASS, 61 FORCED, 46 THIN, 15 NODATA, 13 WEAK". So 139 routines are entered by a play, 144 are compared in real calls.
    The levels were not all run again after the rebuild.
  - c/anims_steps.c: `tools/ccheck.py anims_steps --levels 33,86,90,9,71,80 --fuzz 60 --force 100000`: "anims_steps: 4 PASS, 28
    FORCED, 1 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 33 routines; 6 runs, 0 broken; 553931 comparisons; 148 of 148 instructions run";
    the single difference of `enemy_step_42` (1 of 25139, level 90) did not come again in runs of that routine alone, with or
    without the ASSUME (4744 invented calls without: 0 differences): its cause is shown by the printed values (Not in C), not
    by a second sighting. `tools/ccov.py show build/anims anims_steps -w`: "ccov: 0 of 39 lines never run in a comparison; 0 of 4
    lines with a condition never went every way". Planted fault (`enemy_step_0c` with $0D): "4 PASS, 28 FORCED, 0 THIN, 0 WEAK,
    1 FAIL". `tools/results.py anims`: "results: 0 of 266 routines ...; not followed: 109 calls and 1069 jumps through pointers".
  - `show_part` with +68 = 0 (Bugs): `tools/ccheck.py show_part,hide_part --levels 54,38 --fuzz 60`: "2 PASS, 0 FORCED, 0 THIN, 0
    WEAK, 0 FAIL, 0 NODATA of 2 routines; 2 runs, 0 broken; 1387 comparisons; 15 of 15 instructions run". Everybody's published C
    (`tools/playcheck.py`, no --only), level 54: seed 1 and attract "2 of 2 plays identical, 1300 fingerprints, 246662 calls of C,
    0 places where the game itself breaks an ASSUME"; seeds 3, 4 and attract "3 of 3 plays identical, 1700 fingerprints, 316281
    calls of C, 0 places where the game itself breaks an ASSUME".
  - `tools/playcheck.py --only anims` (NATIVE_POISON=1): levels 33, 38, 47, 54, 69, 86, 90, 109, 71, 52 and attract: "11 of 11
    plays identical, 4900 fingerprints, 149051 calls of C, 0 places where the game itself breaks an ASSUME"; replays an_visit109,
    an_visit38, an_visit69, an_visit47, an_kong37, an_animal69, an_animal37, an_visit66: "8 of 8 plays identical, 16067
    fingerprints, 201277 calls of C, 0 places where the game itself breaks an ASSUME".
- **With `original_from()` and the two doors in C** (35 routines in c/anims_steps.c, 268 in the area; the latest state):
  - `tools/ccheck.py anims_steps --levels 33,86,90,9,71,80 --fuzz 60 --force 100000`: "anims_steps: 6 PASS, 29 FORCED, 0 THIN, 0
    WEAK, 0 FAIL, 0 NODATA of 35 routines; 6 runs, 0 broken; 578887 comparisons; 152 of 152 instructions run"; `script_enemy_step`
    "819 calls, 572 compared, ... 34902 with invented values (14142 impossible), 0 differences", `script_thing_call` "48 calls, 38
    compared, ... 16124 with invented values (9464 impossible), 0 differences".
  - `tools/ccheck.py anims --levels 33,86,90,38 --fuzz 60`: "anims: 64 PASS, 88 FORCED, 79 THIN, 4 WEAK, 0 FAIL, 33 NODATA of 268
    routines; 4 runs, 0 broken; 314296 comparisons; 4387 of 4412 instructions run".
  - Planted faults (the thing call two bytes further; the script's step number with bit 0 turned): "anims_steps: 2 PASS, 30
    FORCED, 0 THIN, 0 WEAK, 3 FAIL" (`script_enemy_step`, `thing_call_2a`, `script_thing_call`).
  - `tools/results.py anims` and `--pushed`: "results: 0 of 268 routines with a register or flag that callers read and the NATIVE
    line does not name; not followed: 109 calls and 1069 jumps through pointers".
  - `tools/playcheck.py --only anims` (NATIVE_POISON=1), all 161 levels, seed 1, in six pieces, each with the attract mode:
    "28 of 28 plays identical, 11700 fingerprints, 288014 calls of C, 0 places where the game itself breaks an ASSUME"; "27 of 28
    plays identical, 11300 fingerprints, 346026 calls of C, 0 places ..." with "FAIL level 27 seed 1: time limit (NATIVE=0)"
    (the play without any C, as before); "28 of 28 ..., 339801 calls of C, 0 places"; "28 of 28 ..., 316107 calls of C, 0
    places"; "28 of 28 ..., 304463 calls of C, 0 places"; "27 of 27 plays identical, 11300 fingerprints, 300391 calls of C, 0
    places where the game itself breaks an ASSUME". Replays an_visit109, an_visit38, an_visit69, an_animal69: "4 of 4 plays
    identical, 8674 fingerprints, 127673 calls of C, 0 places ...". Everybody's C, levels 33, 86, 90, 54, 38 and attract: "6 of 6
    plays identical, 2900 fingerprints, 506666 calls of C, 0 places where the game itself breaks an ASSUME".
- Not reached by anything: the wait $B9B883 is only read.

## Open
- **127 routines that no play enters** (`tools/anim_map.py --list <outputs of ccheck>` prints each with the animations that name
  it, and for those the types and levels of the things that begin near them):
  - 59 are named by animations of the Kongs and the ridden animals ($01-$10D). Most belong to the animals (c/anims_animals.c):
    only the swordfish and animal $234 were ridden. The rest are the Kongs' rare states (lost, hurt, the team's throw, ropes'
    ends). They need the state together with the animation; writing the animation alone gains nothing (an_kong).
  - 25 are named by animations of enemies that an_visit stood beside without the animation coming: it is not the first one of
    its kind but one of a state (hit, turning, a second part). Types and levels: `two_palettes_on/off` $2C4/$2C8/$2CC;
    `go_on_when_5e_clear`, `animation_182_when_5e` $29C; `asks_faces_kong`, `asks_kong_not_far_right` $2F8; `lower_priority`,
    `enemy_step_3e` $484 (levels 59, 111); `turn_to_kong_with_272`, `step_38_and_turn` $430/$490 (53, 55, 69); `turn_with_275`
    $430/$434; `step_35_and_turn`, `turn_with_22c`, `turn_to_kong_with_23a` $428; `animation_faster/slower`, `enemy_step_2c` $41C
    (47, 49, 151); `enemy_step_4c`, `thing_call_2a` $454; `enemy_step_21/20` $3E0/$420; `enemy_step_0c/0a/11` $3BC (38, 50);
    `asks_exit_bit` $28C (80-89, 127). That an animation belongs to the kind with the nearest first animation below it is a guess.
  - 32 are named by animations that no kind of a level's list begins near: bosses ($1D2), the map and the scenes ($32E-$36C),
    things made in play. 11 no script names (reached from code only, or never).
- **Wait $B9BA29** falling into a routine that ends with `rts` (Bugs).
- **Found on the way, not this area's** (told to the lead):
  - Animation $3B written to Kong 1 (an_kong:37 with $3B in the list): the program and the original part at once
    ("first difference at logic frame 6249: low WRAM"; the write is at 6248). Animation $11 written when nothing is carried: the
    program stops 26 frames later (`cop executed at $B9F080`), the original goes on. Both are left out of an_kong.
  - Replay an_kong37 with all C in place stops (`brk executed at $80F105`); `tools/culprit.py world --replay an_kong37` names
    `draw_all_objects`. With this area's C alone the play is identical.
  - Replay an_kong37 with the engine's C: "ASSUME BROKEN in play ... engine_ground.c:318 frame 5105: o >= 0x0200 && o < 0x1F00".
  - `apply_stomp_speed` (c/kong_requests.c, $B89071) has no ASSUME that the ridden animal is one of the four; with an invented
    type the C and the original read different places (level 121, `begin_jump`: "W08A7:6F/B8"). c/anims_kong.c asks
    `mount_known()` before it calls.
  - The program's side of the lockstep did not end for an_animal:136 and an_animal:158; plain play of level 27, seed 1, 4000
    frames, without any C (NATIVE=0) did not end within 400 seconds.
