# The Kongs: $B88000-$B8FA1C
C: c/kong.h (memory, constants, states, requests), c/kong.c (shared parts), c/kong_requests.c, c/kong_states.c, c/kong_team.c, c/kong_more_states.c, c/kong_rocket.c, c/kong_buttons.c,
c/kong_grab.c, c/kong_things.c, c/kong_start.c, c/kong_script.c; calls into other areas: c/kong_calls.h.
Everything that the two Kongs do, on foot, in water, on ropes, in barrels, with the partner on the shoulders, with the four animals and in the rocket; what the buttons mean in each case; the animals themselves.
The meanings are read from the code; what was watched in the emulator says so. Which numbers were compared: docs/coverage.md.

## How a frame goes
1. The object loop (docs/objects.md) runs the two Kongs like all objects. `$B89F2C` (type $22C) and `$B89F34` (type $230) set AnimKong ($72) to the block of data beside the object ($1480 or $14D2) and jump
   through the table `$B8A191` with the state's number (OBJ_STATE). The three stay the original's: they are only jumps.
2. A state is a list of the same few parts: `read_buttons(set)`, look for an edge, speed, movement, animation, box, `end_turn()`. What a button does depends on the set only: 38 sets, 16 tables (`$B8CD67`).
3. Who wants something else from the Kongs (an enemy that hurts, a barrel, a sign, the Kong itself at a rope) files a **request** (`$B882B6`). It is taken when no higher number was filed in this frame, the Kong
   is not busy (flag 0001 of the state; numbers from $2B on are taken all the same) and the level is not being left. After all objects have run `$B882E6` (run_request) jumps to the one that is left. Request $2D, and any frame in which the level is being left
   and the picture is dark, ends in world's leave_by_reason() and does not come back.
4. The partner follows in the **trail**: the active Kong leaves its place, animation and direction in 32 entries at $7E4080/$40C0/$4140/$4100; the partner takes the oldest (`$B8F0E0`). `new_trail()` fills it
   with a straight line instead, for a partner who comes from elsewhere.

Active and partner are **roles**: ActiveKong ($04F9), OtherKong ($04FD). Kong 1 stays in the block $0878, Kong 2 in $08E6. Without partner the other Kong is in state 06.

## Requests: table $B88000
<!-- requests -->
| number | address | name | C |
|---|---|---|---|
| 01 | $972D | TEAM_UP | kong_requests.c |
| 02 | $9812 | CATCH_THROWN | kong_requests.c |
| 03 | $979C | THROWN_FETCHED | kong_requests.c |
| 04 | $985A | PUT_DOWN | kong_requests.c |
| 05 | $9A2C | SWAP | kong_requests.c |
| 06 | $99B3 | SWAP_WATER | kong_requests.c |
| 07 | $8DDD | HOOK | kong_requests.c |
| 08 | $8E80 | HANDLE_UP | kong_requests.c |
| 09 | $8DA1 | ROPE_ACROSS | kong_requests.c |
| 0A | $8E3A | ROPE_UP | kong_requests.c |
| 0B | $8D94 | ROPE_ACROSS_FROM_UP | kong_requests.c |
| 0C | $8E1E | ROPE_UP_FROM_ACROSS | kong_requests.c |
| 0D | $8F10 | ROPE_FALL | kong_requests.c |
| 0E | $8FB7 | JUMP_WITH | kong_requests.c |
| 0F | $8F2F | PUSH | kong_requests.c |
| 10 | $9256 | THROWER_STUNNED | kong_requests.c |
| 11 | $9001 | STOMP | kong_requests.c |
| 12 | $909A | ROLL_HIT | kong_requests.c |
| 13 | $910F | BOUNCE_OFF | kong_requests.c |
| 14 | $90F2 | THROWN_LOST_15 | kong_requests.c |
| 15 | $9107 | THROWN_LOST | kong_requests.c |
| 16 | $995F | UPDRAFT | kong_requests.c |
| 17 | $9995 | CARRIED_AWAY | kong_requests.c |
| 18 | $98ED | GET_IN_VEHICLE | kong_requests.c |
| 19 | $8A23 | OTHER_IN_BARREL | kong_requests.c |
| 1A | $8978 | IN_BARREL | kong_requests.c |
| 1B | $8AD4 | BARREL_FIRES | kong_requests.c |
| 1C | $8B6F | BARREL_FIRES_2 | kong_requests.c |
| 1D | $84C1 | LEAVE | kong_requests.c |
| 1E | $852A | MOUNT | kong_requests.c |
| 1F | $8693 | DISMOUNT | kong_requests.c |
| 20 | $87A3 | COMPANION_LEAVES | kong_requests.c |
| 21 | $87CC | NO_ANIMALS | kong_requests.c |
| 22 | $8660 | MOUNT_BEATEN | kong_requests.c |
| 23 | $9302 | HIT | kong_requests.c |
| 24 | $967C | CRASH_IN_VEHICLE | kong_requests.c |
| 25 | $92DD | DIE | kong_requests.c |
| 26 | $926B | LOST | kong_requests.c |
| 27 | $833C | BONUS_LOST | kong_requests.c |
| 28 | $838A | BONUS_WON | kong_requests.c |
| 29 | $9BEA | WALK_SCRIPT | kong_requests.c |
| 2A | $9BC3 | BOSS_BEATEN | kong_requests.c |
| 2B | $833B | NOTHING | kong_requests.c |
| 2C | $84F8 | FELL | kong_requests.c |
| 2D | $8336 | LEFT | kong_requests.c |
<!-- end -->
Who files them outside this bank: 0D $B6EC91; 0E $B6BF8D; 0F $B6A4B7, $B6BDD3; 10 $BEC7B6; 12 $BEC78E; 13 $B5AA17, $B5C1E8, $B5CC45, $B6B846, $B6CC40, $B6D01D, $B6E150, $B6E3DF, $B6E3F1, $B6E41B, $B6E712,
$B6F997; 14 $B5C1DD, $B6D014, $BEC811; 15 $BEE9B0; 18 $B2B759, $B2B774, $B2B7DC; 19 $BED042; 1A $BED071; 1B $BECAAC, $BECAB6; 1C $BEDEB2; 1D $BBCC3C; 23 $B5F0E3, $BEC725, $BEC748, $BEE1F5; 24 $B2BA20, $B2BA2D;
25 $B2F317, $B5DF13, $B5E204; 26 $B2BA49; 27 $BBD817; 28 $BBD821; 29 $B5BF02; 2A $B6F1B7; 2B $B2F45A; 2C $B2B83E.

## States: table $B8A191
Flags: 0001 busy, 0002 leaves the level or stands stunned (no animal is mounted), 0004 no partner now (barrels, animals), 0008 is led by a script or leaves, 0010 no team, 0020 the partner is right behind and may change
places, 0080 and 0100 thrown, 0040 rides out of the picture with the level won (only 5C and 5D have it; $B884F8 asks for 0044: then no life is lost).
<!-- states -->
| state | address | flags | name | C |
|---|---|---|---|---|
| 00 | $A37E | 0001 | FREE_FLIGHT (left over from development) | not in C |
| 01 | $A39C | 0000 | CHANGED | kong_states.c |
| 02 | $A3AE | 0000 | AIR | kong_states.c |
| 03 | $A3C6 | 0000 | ROLL | kong_states.c |
| 04 | $A3C6 | 0000 | ROLL_FAST | kong_states.c |
| 05 | $A43A | 0000 | 05 | kong_states.c |
| 06 | $A44C | 0000 | ABSENT | kong_states.c |
| 07 | $A44F | 0000 | AIR_2 | kong_states.c |
| 08 | $A452 | 0010 | ROPE_ACROSS | kong_states.c |
| 09 | $A53B | 0010 | ROPE_ACROSS_END | kong_states.c |
| 0A | $A57C | 0010 | 0A | kong_states.c |
| 0B | $A591 | 0010 | ROPE_UP | kong_states.c |
| 0C | $A613 | 0010 | ROPE_UP_END | kong_states.c |
| 0D | $A669 | 0005 | FALLEN | kong_states.c |
| 0E | $A3C6 | 0000 | ROLL_HIT | kong_states.c |
| 0F | $A676 | 0000 | BOUNCE | kong_states.c |
| 10 | $A68E | 0000 | CARRY | kong_states.c |
| 11 | $A6A6 | 0000 | CARRY_AIR | kong_states.c |
| 12 | $A6BB | 0000 | SET_DOWN | kong_states.c |
| 13 | $A6C7 | 0000 | THROW | kong_states.c |
| 14 | $A6EB | 0010 | HOOK | kong_states.c |
| 15 | $A724 | 0010 | 15 | kong_states.c |
| 16 | $A72D | 0010 | HANDLE_UP | kong_states.c |
| 17 | $A805 | 0010 | HANDLE_UP_END | kong_states.c |
| 18 | $A85F | 0010 | SWIM | kong_states.c |
| 19 | $A874 | 0000 | SKIP_WATER | kong_states.c |
| 1A | $A8E0 | 0001 | LEAVE_FALL | kong_states.c |
| 1B | $A903 | 0001 | LEAVE_WALK | kong_states.c |
| 1C | $AA07 | 0000 | IN_BARREL | kong_states.c |
| 1D | $AA2F | 0000 | BARREL_SHOT | kong_states.c |
| 1E | $A955 | 0001 | LEAVE_SWIM | kong_states.c |
| 1F | $AB80 | 0001 | WAIT_FADE | kong_states.c |
| 20 | $AB97 | 0001 | WAIT_BONUS_END | kong_states.c |
| 21 | $ABB3 | 0000 | PUSHED | kong_states.c |
| 22 | $ABCF | 0001 | HANDLE_LIFT | kong_states.c |
| 23 | $AC29 | 0010 | RIDE_WALK | kong_states.c |
| 24 | $AC3E | 0010 | RIDE_AIR | kong_states.c |
| 25 | $AC56 | 0010 | RIDE_SURFACE | kong_states.c |
| 26 | $AC94 | 0010 | RIDE_CARRY | kong_states.c |
| 27 | $ACA9 | 0010 | RIDE_CARRY_AIR | kong_states.c |
| 28 | $ACC1 | 0010 | RIDE_DUCK | kong_states.c |
| 29 | $ACD6 | 0010 | RIDE_THROW | kong_states.c |
| 2A | $ACFA | 0010 | RIDE_SUCK | kong_states.c |
| 2B | $AD12 | 0010 | RIDE_CRY | kong_states.c |
| 2C | $AD28 | 0010 | RIDE_CHARGE | kong_states.c |
| 2D | $AD3A | 0010 | FLY | kong_states.c |
| 2E | $AE19 | 0010 | FLY_STRIKE | kong_states.c |
| 2F | $AE2C | 0010 | FLY_TURN | kong_states.c |
| 30 | $AE4E | 0010 | FLY_PUSHED | kong_states.c |
| 31 | $AE81 | 0010 | FLY_HURT | kong_states.c |
| 32 | $AE94 | 0005 | RIDE_FALLEN | kong_states.c |
| 33 | $AEB5 | 0020 | FOLLOW | kong_states.c |
| 34 | $AEDB | 0000 | FOLLOW_INTO | kong_states.c |
| 35 | $AF11 | 0000 | WITH_OTHER | kong_states.c |
| 36 | $AF27 | 0005 | HURT | kong_states.c |
| 37 | $AF3D | 0000 | HURT_RUN | kong_states.c |
| 38 | $AFBF | 0000 | HURT_FLEE | kong_states.c |
| 39 | $AFD8 | 0000 | TAKEOVER_WAIT | kong_states.c |
| 3A | $AFEF | 0000 | TAKEOVER | kong_states.c |
| 3B | $B0D3 | 0000 | TAG_ARC | kong_states.c |
| 3C | $B115 | 0000 | ROCKET | kong_rocket.c |
| 3D | $B5D5 | 0000 | TEAM_WAIT | kong_team.c |
| 3E | $B5F0 | 0000 | CLIMB_SHOULDERS | kong_team.c |
| 3F | $B614 | 0000 | TEAM_WALK | kong_team.c |
| 40 | $B627 | 0000 | ON_SHOULDERS | kong_team.c |
| 41 | $B62A | 0000 | PUT_DOWN | kong_team.c |
| 42 | $B630 | 0000 | GET_DOWN | kong_team.c |
| 43 | $B67B | 0000 | TEAM_CATCH | kong_team.c |
| 44 | $B694 | 0000 | TEAM_AIR | kong_team.c |
| 45 | $B6AD | 0000 | TEAM_THROW | kong_team.c |
| 46 | $B6C0 | 0000 | 46 | kong_team.c |
| 47 | $B6CC | 0100 | THROWN_AWAY | kong_team.c |
| 48 | $B75D | 0002 | THROWER_WAITS | kong_team.c |
| 49 | $B76F | 0080 | THROWN | kong_team.c |
| 4A | $B8C0 | 0100 | THROWN_LANDED | kong_team.c |
| 4B | $B97C | 0000 | CATCH_UP | kong_team.c |
| 4C | $B9C6 | 0100 | THROWN_FETCHED | kong_team.c |
| 4D | $BAB2 | 0000 | THROWN_STANDS | kong_team.c |
| 4E | $BAB8 | 0000 | FLY_TO_THROWN | not in C |
| 4F | $BBE4 | 0080 | THROWN_HEAVY | kong_team.c |
| 50 | $BD29 | 0100 | THROWN_FELL | kong_team.c |
| 51 | $BDD7 | 0000 | THROWN_ROLLS | kong_team.c |
| 52 | $BEAC | 0000 | ON_ROLLING (stands on the partner that rolls) | kong_team.c |
| 53 | $BF19 | 0000 | THROWN_HOLDS | kong_team.c |
| 54 | $BF20 | 0000 | FLY_TO_LEAVER | kong_team.c |
| 55 | $BF97 | 0000 | LEAVER_WAITS | kong_team.c |
| 56 | $BFB4 | 0000 | STILL | kong_team.c |
| 57 | $BEAC | 0000 | ON_2D4 (on a thing of type $2D4) | kong_team.c |
| 58 | $BFB7 | 0000 | IN_VEHICLE | kong_team.c |
| 59 | $BFD3 | 0000 | IN_VEHICLE_OTHER | kong_team.c |
| 5A | $BFDA | 0000 | WAIT_START | kong_team.c |
| 5B | $C037 | 0000 | WAIT_START_2 | kong_team.c |
| 5C | $C04A | 0041 | VEHICLE_OUT | kong_team.c |
| 5D | $C06E | 0041 | VEHICLE_GONE | kong_team.c |
| 5E | $C07C | 0000 | MOUNT_LOST | kong_team.c |
| 5F | $C09D | 0000 | HANDLE_OTHER | kong_team.c |
| 60 | $C0A4 | 0010 | UPDRAFT | kong_team.c |
| 61 | $C0D4 | 0000 | SWAP_1 | kong_more_states.c |
| 62 | $C181 | 0000 | SWAP_2 | kong_more_states.c |
| 63 | $C265 | 0010 | DIVE | kong_more_states.c |
| 64 | $C28B | 0010 | DIVE_PICK | kong_more_states.c |
| 65 | $C328 | 0010 | DIVE_CARRY | kong_more_states.c |
| 66 | $C334 | 0010 | DIVE_TURN | kong_more_states.c |
| 67 | $C3FA | 0010 | RIDE_67 | kong_more_states.c |
| 68 | $C40C | 0010 | RIDE_68 | kong_more_states.c |
| 69 | $C421 | 0010 | RIDE_BUTTONS_OFF | kong_more_states.c |
| 6A | $C433 | 0000 | DUCK | kong_more_states.c |
| 6B | $C442 | 0010 | 6B | kong_more_states.c |
| 6C | $C451 | 0010 | 6C | kong_more_states.c |
| 6D | $C45D | 0010 | 6D | kong_more_states.c |
| 6E | $C469 | 0000 | SWAP_WATER_1 | kong_more_states.c |
| 6F | $C476 | 0000 | SWAP_WATER_2 | kong_more_states.c |
| 70 | $F2BB | 0009 | SCRIPT_HIDDEN | kong_script.c |
| 71 | $F2C1 | 0009 | SCRIPT_STAND | kong_script.c |
| 72 | $F2CE | 0009 | SCRIPT_FLOAT | kong_script.c |
| 73 | $F2E2 | 0009 | SCRIPT_WALK | kong_script.c |
| 74 | $F2F6 | 0009 | SCRIPT_OTHER | kong_script.c |
| 75 | $F339 | 0009 | SCRIPT_START | kong_script.c |
| 76 | $F2CB | 0009 | SCRIPT_JUMP | kong_script.c |
| 77 | $F348 | 0009 | SCRIPT_CHEER | kong_script.c |
<!-- end -->

## The numbers
`constant(KC_...)`: bank $FF from $1840, four words for each number: Kong 1, Kong 2, the same two under water (LevelFlags 0800 adds 4 to OBJ_CONSTANTS). $B89CBD sets it up.

| | |
|---|---|
| a jump is still taken | B pressed at most 15 frames ago ($B8D65E) |
| a fast roll (state 04) | Y was held for 32 frames or more, let go and pressed again within 20 frames, with a side held ($B8E271) |
| hair spin (Kong 1) | falls, 24 pixels or more above ground, Y pressed in the last 16 frames ($B8D9E9) |
| spider: shots | one every 16 frames, 3 at once ($B8DF90) |
| spider: webs | one every 12 frames, 2 at once, each for 350 frames ($B8DFF5, $B8EAB3) |
| elephant draws things near | after 30 frames of Y without walking ($B8DB56) |
| rope grabbed again | not in the 8 frames after a jump off it ($B8D83E) |
| companion bird given up | 240 frames out of the picture ($B8EB26) |

## Ropes and handles
The map's tiles have a bit for level ropes (0800) and one for upright ones (1000); LevelFeatures says whether the level has them (0002, 0001). `$B8C75A` looks for a rope at the hands, then at up to two objects that
have filed themselves with the Kong in this frame ($28, $2E of its data: object and the routine that gives its box). A box lower than 8 pixels is a hook to hang on (request 07), a higher one a rope to climb (08). Only two routines are
ever filed: $BEC161 (by $BEC122) and $BBDD25 (by $BBDD04). A new handle moves the first one to the second place.

## Objects of this area
| type | routine | what |
|---|---|---|
| 22C, 230 | $B89F2C, $B89F34 | Kong 1, Kong 2 |
| 234, 238, 23C, 240 | $B8E432, $B8E73C, $B8E881, $B8E961 | elephant, bird, swordfish, spider: 0 waits, 1 ridden, 2 just left, 3 poses, 4 walks, 5 floats / swims off |
| 078, 07C | $B8E6FF | sprayed by the elephant (probably) |
| 080 | $B8E8E6 | a ball that is spat (probably): bounces off once |
| 244 | $B8EB00 | the small bird that comes along |
| 248, 24C | $B8E9F4, $B8EA5B | the spider's shot, its web |
| 250, 25C | $B8EE88, $B8EE58 | crate with an animal, the animal on its way to its place (levels $69, $37, $41, $56, $58, $67, $70, $73, $136, $158, $159 have crates) |
| 254 | $B8ECA5 | picture of the animal, when both Kongs are in it |
| 258 | $B8ED4B | sign: this animal must go here |
| 004, 264, 12C, 130, 134 | $B8E2FE, $B8E2E8, $B8E32D, $B8E31E | marks of a place that only shows with $059B & 0180; not in any level's list (open: what they are) |
| 13C | $B8F299 | level $73: who passes is carried away |

## Walk scripts
List $B8F3F5: 15 addresses, number 4 is 0. A step: word of time, address of its routine, 0-2 words. The time is in frames; a step can also last until X is reached ($1941) or the Kong has landed ($1945).
Steps and their arguments: the table `steps[]` in c/kong_script.c.

## State of the checks (published 2026-12-25, 07:57; 512 routines)
Commands and logs: build/scratch/kongs (fz2.sh with ld.txt -> r6_*.log; layers2/3/4.sh -> L1-L3; plant6.py; pk_j.txt, pw_all_j.txt; covw3.txt).
- Each file with `--fuzz 60 --force 15 --samples 200` in its levels and replays: together 204 PASS, 204 FORCED, 58 THIN, 14 WEAK, 30 NODATA, 2 FAIL (stay and level_left, see "Second round").
- Real comparisons of their own (helpers entered by the original's callers, layer by layer, 28 levels and 31 replays): 395 of 512 routines. The 117 without are tested with invented values only (87 FORCED),
  hardly (18 THIN) or not at all (12 NODATA: bob_pushed climb_object companion_leaves leave_falling leave_swimming mount_beaten not_the_partner place_a rope_object_place state_still suck thrown_reaches).
  They need plays that no scenario has: the animals met and ridden (bird, swordfish, spider; the elephant's trunk), the vehicles, the handles that are objects, skipping over water, the updraft, lives won.
- `tools/results.py kongs`, also `--pushed`: "0 of 512 routines"; 89 notes of pushed registers; the 11 places outside this bank were read (a later routine saves the register, nobody uses it), the others not one by one.
  The 138 routines with "no caller known" are the button actions (called between `lda ActionHeld` and the next load), the requests (after them `lda DeferredEnd`), the six steps of bobbing (behind them `plb, rtl`
  of bob(), whose own results are named) and the two deferred calls (the engine loads everything anew): none hands a register on.
- `tools/ccov.py show build/kongs kongs -w`: "370 of 4812 lines never run in a comparison; 133 of 880 lines with a condition never went every way".
- A fault planted in each of the 11 files was found (`--fuzz 60`).
- `tools/playcheck.py --only kongs`, NATIVE_POISON=1, 48 levels-and-seeds, 43 replays, attract: "92 of 92 plays identical ... 0 places where the game itself breaks an ASSUME"; with everybody's C, levels 27, 32, 35, 39,
  40, 42, 76, 84-86, seeds 1-4: "41 of 41 plays identical".

## What is not C, and what only the count misses (2026-12-25)
`tools/progress.py --tree --banks` has 1794 of the 28475 bytes of bank $B8 as the original's. Of these:
- **In C, not counted (1338 bytes):** code that goes on behind a pushed return address, which the count does not follow: $B8A7E8-$B8A804 (climb_object, behind `jml [$0042]`), $B8C7A7-$B8C873 (grab_handle),
  $B8CB4B-$B8CBB1 (thrown_reaches), six times `lda ActionHeld` behind the buttons' tables ($B8CC88, $CC99, $CCAA, $CCBB, $CCCC, $CCDD: read_buttons); and the steps of the walk scripts
  $B8F3C3-$B8FA1C (983 bytes), which are the functions of `steps[]` in c/kong_script.c, reached by `jmp ($0002,x)` from a script's own words. The first group could be told to the count in
  cfg/computed_jumps.txt (the lead's file); the steps have no table at even distances.
- **Not C (456 bytes):**
  - $B8805A-$B880BF, the entries for other banks that no C goes through (90 bytes): each is one `jmp` to a routine that is C.
  - $B89F2C, $B89F34 (36 bytes): the two Kongs' type routines. They set AnimKong, $74 and Constants and jump through the table of states. Not written: state 4E below can end with `rtl`, which takes the
    objects' loop's own return address; a C routine that called it could not say where it comes back.
  - $B8BAB8, state 4E (300 bytes): bug 1 below. $B8A37E, state 00 (30 bytes): never begun by anything found.

## Dead code
$B8A003-$B8A010, $B8A570, $B8D64E, $B8E2C4, $B8A8D2 (does nothing), $B8E1FA (one rts), the script steps $B8F692, $B8F6BD, $B8F74D, $B8F75F, $B8F796, $B8F7E8 (no script has them), everything from $B8FA1D (not looked at).
State 00 with $B8E369 and $B8E3A3: free flight of the Kong with the pad, left over from development; nothing in this bank begins it but the entry $B88063, whose callers were not found.

## Bugs of the original (kept)
1. `$B8BAB8`, state 4E: two of its ways out ($B8BBCB, $B8BBE3) are `rtl` instead of the jump to the object loop. An object's routine is reached with the loop's address pushed for rtl, so it depends on the stack what
   happens (open: not watched). The routine stays the original's.
2. State 00 calls `$B8E3A3` with jsr, which ends with rtl: takes a byte too many from the stack. Stays the original's.
3. `$B8C793`, `$B8CB37`: for the second of two handles the box is asked from the routine of the first.
4. `$B88B6F` clears $6E and $70 instead of +$62 and +$64 of the Kong: the index register holds $0C.
5. `$B8AAF2` reads `$2E,x` after a call that has changed X when the Kong was hit.
6. `$B8B38B`: the rocket's camera shall wait 15 frames; the subtraction is the wrong way round.
7. `$BCE376` (bank of the engine): `bit $1804` asks with whatever is in A. So each state hands over an A that means nothing: `box_as_is()`.
8. `$B8EE6F`: a palette's number is compared and the difference is stored only when it is 0: OBJ_ATTR becomes 0.
9. Carries added by accident: $B8A138, $B8B285, $B8B56C, $B8DF14 (the swordfish's animation runs 1/256 faster without Up), $B8DF1A, $B89D91; and into the map's ground routines: `$B8C94F` subtracts $0100 from X, and the carry of that goes along into `$B7C766`.
10. `$B8BC39`: `ora #0`.

## What the ground needs
`$1965` is the ground routine of the level's layout (table $B7B01B: 21 layouts, 8 routines), `$1963` the same or $C840/$C76D; both are written together by $B7F28D. Rooms ($C8AC, $C8D2) never read the map: in level 35
`$8C`-`$94` hold other things. So the C's assumptions `ground_routine_known()` and `map_loaded()` (c/kong.h) ask for this and no more.

## Traps met while checking
- A sample is no proof. The thrown partner without left or right on the pad gets X target 0 (`beq` jumps to the `sta` with A = 0: $B8B78B, $B8BC07). The C kept the old target; ccheck passed, since its input (counted in
  video frames) never let go of the pad in the air, and tools/playcheck.py (counted in waits) found it in level 32.
- Levels 1-19 have no things in their lists and no Kongs move there (8-19: rooms and the map's pictures; 1-7 are in no table of docs/scene.md). "Played" frames of these say nothing about this area. Levels 0 and 20-160 do.
- Invented calls begin at video frame 1200, the level only at about 1544: until then `$1963` is 0 and every routine that asks for the ground counts as impossible in the original, so its share of calls is used up.
- **Animate without end.** Routines that Animate runs after a step ($B9A833: turns the Kong; $B9A6F0 on: the end of a throw) set a new animation, whose first step
  calls them again. With the partner carried while an animal is ridden ($7E not 0, $186B a Kong) nothing changes in between, and the original recurses until its stack
  is gone. Read: $B8E7DF mounts only with $7E and $186B both 0; $B88978 and $B88A23 (barrels) let go first; the button for the shoulders is in the sets 02 and 19
  only; catching the thrown partner needs a state without flag 0010, and of the riding states only 5E has none, the state of the Kong that was lost ($B8956D, $B895A5), not of the active one. kong_calls.h: animation_ends().
- **Places inside scripts.** An invented +46 (script place) makes Animate read commands from the middle of others. "Follows a byte $85", my first test for +48, let
  $B9C842 through, a data table. Now script_gets_to() walks the object's own script (kong.c) and +48 is asked of engine's list.
- **$7A invented as $01E2**: Companion then lies in the stack, whose leftovers differ between original and C; shows as 8 different bytes at $1848-$184F. This was the
  open difference of state_carry (level 35).
- **$04FB/$04FF invented**: the original then reads the pad from its own scratch words ($42, $44). active_data(), other_data() in kong.h.

## The sign that takes the animal ($258): scenario sign42
cfg/scenarios.json, level 42. A barrel turns the Kongs into the elephant by itself; 60 frames later the rule makes a free object into the sign, with the fields that
the level's own sign gets from its script (its place is made up). tools/pclockstep.py: 3383 logic frames identical, beam identical. In be_kongs_again ($B887CC) the
C had not set X before $BB85EE, which makes the object in X the owner of a picture slot: found by reading, no play had shown it. With the fault put back
tools/ccheck.py --replays sign42 says FAIL on the one real call: $06F0/$06F1, original $08E6 (the active Kong), C $09C2.

### The partner's distance on the trail ($B8F14A): scenario trail28
On level ground the partner waits while it is nearer than $1C pixels to the last place of the trail. The rule (level 32, partner fetched, the active Kong stands) writes the partner's next step $1A, $1B, $1C, $1D pixels beside that place, on both sides.
Seen in Mesen2: at $1A and $1B `TrailTail` stays (waits), at $1C and $1D it goes on, on either side.
- `tools/pclockstep.py --scenario trail28`: "3369 logic frames identical (112 of all memory) | beam identical".
- `tools/ccheck.py step_on_trail --replays trail28 --force 0 --samples 5000 --fuzz 1`: PASS, 1332 comparisons, 62 of 62 instructions.
- Planted in step_on_trail(): limit $1D: 51 differences, limit $1B: 670; playcheck with the same replay fails for both. In level 35 (seed 1, with --fuzz 60, too) $1D had not been found.

### The team throw: scenario throw32
Level 32: the partner is fetched, taken on the shoulders (A) and thrown (Y), 8 directions in turn, some of them out of a jump; then the active Kong waits, walks there, jumps, presses A, Y or Select. After 9 throws the two change places (Select), so both are the thrower.
Seen in Mesen2: Kong 1 throws: other Kong 50, 51 (rolls), 4A (lies), 4B (comes back); with Up 48 and 4F. Kong 2 throws: 47, with Up 49; when it comes down the active one flies to it (4E, 4D); caught in the air: 43.
- `tools/pclockstep.py --scenario throw32`: "11369 logic frames identical (378 of all memory) | beam identical".

### What the stricter checker changed here (2026-12-24, 20:13)
Forgotten writes in real calls: none was found. What failed were conditions of this area against invented values that stood at the head of a function: animation_known() looked at the animation's number, the routine after a step and the place in the script although the original only
writes them on that way (40 of 175 routines). It now looks at the place alone, and only when the time is over in this frame. The routine is checked by engine where it is called; for that the Kongs call engine's C directly instead of through original().
Two calls still go through the registers because what they leave there is handed on: kong_box() (A, X for the callers of $B89FAE-$B89FCB) and spawn() (Y, $B89EFB); in pick_up() the three of the search.
The common checker finds the fault planted in kong_script (`OBJ_XPUSH(k) = 0` forgotten) with `--fuzz 60 --force 30` (16 differences in state_script_walk), not with real calls alone: in play the field is 0 there already, and the original
reads it before it writes it, so the checker may not fill it with junk. That is the limit of the junk: **real calls alone prove nothing for a write that repeats what is there, when the routine has read the field before.** For such a write only invented values count. The own checker of this area is not needed any more.

### Second round, after the engine's routines were called directly (2026-12-24, 23:20 on)
- **A real fault of the published C of 20:47, found by `--fuzz 60` and then shown in play.** move_with_current ($B8A0F7) puts the Kong's own speed back after the move through X, which the original has from
  MoveWithGround. Since the Kongs call engine's move_with_ground() directly, nothing sets cpu.x on the way: it still held what the state routine was entered with (state * 4), and the speed went to
  $2A + state * 4 in the direct page ($8A for swimming). Only where `Current` ($0507) is not 0: water of kind 4 (table $BBB7BC; levels 39, 40, 84-86), and none of these was in the lists before.
  With the published program: `tools/ccheck.py state_swim --levels 39,40,84,85,86`: "7167 differences"; `tools/playcheck.py --only kongs` level 84 seed 1: "first difference at logic frame 1330".
  Repaired (CurObject, and the NATIVE line sets X): 0 differences, "16 of 16 plays identical" (seeds 1-3).
  **What to learn:** a C function of another area that is called directly leaves cpu.x/y/a alone where its NATIVE line sets them after the call. Each read of cpu.a/x/y behind such a call has to be looked at
  (`grep -n "cpu\.[axy]" c/kong*.c`); the others here are set by the Kongs' own code first.
- Invented values that the game cannot have, now excluded where they are used (c/kong_calls.h): ActiveKong, OtherKong or a Kong's AnimKong that are no Kong's block: the routines of the animation scripts write through
  them ($B9B0D3), below $0200 into the original's own return addresses (state_team_throw: 1 to 2 differences in 25000 invented calls, always with OtherKong = $01E6; state_script_float: "the C: no end within a second"
  with AnimKong = $01F1, probably the same). put_beside_kong() with an invented ground routine ($1964): into_updraft, 24 differences once.
- c/kong_calls.h calls the sound through c/sound.h (queue_effect, play_effect_if_free, hold_effect, change_song_part, play_song). No caller here reads a register behind these calls: all 21 places are statements
  followed by the Kongs' own loads; the sound's NATIVE lines name no results.
- set_roll_goal() read cpu.x, which nothing sets when roll_hit() is called from C (the NATIVE line of roll_hit had loaded it by hand): it takes the object being run now. Found when run_request() called roll_hit()
  with X = $22, the index of the request.
- The Kongs' numbers: constant() and constant_of() say that the pointer stays in bank $FF (c/kong.h, number_in_bank_ff). From 2026-12-25 the checker invents the bank byte $6C and pointers that leave the bank; the
  original then reads where nothing answers, and c/object.h's mem16 gives something else there (49 of 56 printed differences of one run). apply_stomp_speed(): MountType is 0 or one of the four animals (found by anims).
- The Kong's box (body_box): Companion and Mount are 0 or an object (state_team_wait with Companion = $01E0, state_dive with Mount = $01E2: 8 bytes of the box at $1848, the stack's leftovers).
- **Open, probably the stack again:** stay ($B89FCB, level 35 seed 1) and state_script_start with an invented OBJ_FRAME that has bit 15 ($F910, $9B5F): `$BCE526` then takes the box's address from a table in
  bank $7F, and both words of the box differ by the same amount ($9FED) between original and C, so one word of the box's data was not the same on the two sides. All of that code is the original's on both
  sides; the stack page is the only memory that may differ. Not proven: the address was not printed.
- **Not the Kongs':** level_left ($B88336 = `cpu.s -= 3; leave_by_reason()`) differs in invented calls inside world's leave_by_reason() (LeaveReason $FFFF/$FFFE with other invented bytes: "$04E8: 07/83",
  "the C reads the sound ports more often"). All real calls are equal.
- `$B882E6` (run_request) and `$B88336` are C now (kong_requests.c): the table of the 44 request functions in the order of $B88000; the 45th and the dark picture while leaving end in world's leave_by_reason().

## Watched in Mesen2
Buttons pressed by a rule, every change of the two Kongs' states printed (build/scratch/kongs/exp.py with e1-e3.lua; levels 37, 32, 27; frames are logic frames).
| what was done | what happened |
|---|---|
| Down, standing (level 37) | state 6A, animation 7; Down let go: state 1. So 6A is ducking (it was called "lets go of the rope" here until then) |
| Right; Right and Y | speed +2A rises to $223; then state 3, animation 5 (roll), speed $31A, back to 1 |
| B | animation 8, two frames later state 2, animation 9, Y speed +2E = $F800 (up is negative); landing: state 1, animation $0B |
| partner appears (level 32) | other Kong 06 (absent), 3B, 33 (follows) |
| A with the partner in 33 | 3D and 3E at once, $186B = the other Kong; then 40 (sits) and 3F (carries); B: 44 with Y speed $FA00, a lower jump |
| Select with the partner in 33 | $04F9 changes to the other Kong; states 61 and 62 (83 frames), $186B = the old one for the first 36; then 1 and 33 |
| jump (level 37) | gravity word (+8 of the data), written by the game: $5A from the press of B on, $70 one frame after B is let go (B held for 4 frames) or when the rise ends (B held on) |
| what the gravity word does to the height of a jump | open: in level 37 all jumps end at y 482, a short press too, with the Y speed at once 1 (probably a ceiling); in level 32 the jump went over into state 21 on the way |
| in water (level 27) | state 18, animation $28; gravity word $0A, 0 after B |

## Open questions
- Animals' and objects' meaning is read from the code, only few were seen. Names with "probably" are guesses.
- $B8E31E and its kin (types 004, 12C, 130, 134, 264): where they are made.
