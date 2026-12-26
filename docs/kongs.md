# The Kongs: $B88000-$B8FA1C
C: c/kong.h (memory, constants, states, requests), c/kong.c (shared parts), c/kong_requests.c, c/kong_states.c, c/kong_team.c, c/kong_more_states.c, c/kong_rocket.c, c/kong_buttons.c,
c/kong_grab.c, c/kong_things.c, c/kong_start.c, c/kong_script.c, c/kong_turn.c (the turn and the table of the states), c/kong_entries.c (the jumps for other banks); calls into other areas: c/kong_calls.h.
Everything that the two Kongs do, on foot, in water, on ropes, in barrels, with the partner on the shoulders, with the four animals and in the rocket; what the buttons mean in each case; the animals themselves.
The meanings are read from the code; what was watched in the emulator says so. What the checks see and do not see: docs/acceptance.md.

## How a frame goes
1. The object loop (docs/objects.md) runs the two Kongs like all objects. `$B89F2C` (type $22C) and `$B89F34` (type $230) set AnimKong ($72) to the block of data beside the object ($1480 or $14D2) and jump
   through the table `$B8A191` with the state's number (OBJ_STATE). c/kong_turn.c; both are jumps: the state's own end is the end of the turn.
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
| 00 | $A37E | 0001 | FREE_FLIGHT (left over from development) | kong_states.c |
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
| 4E | $BAB8 | 0000 | FLY_TO_THROWN | kong_team.c |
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

## State of the checks (published 2026-12-25 after 14:00; 581 routines)
Fourth round: the last code of the bank, and the three FAILs of 12:46 (both below). Logs: build/scratch/restb8. All with `--fuzz 60`.
- Levels 35, 58, 40, 84, 37 and the replays toa, animal58, boss33, with everybody's C: "116 PASS, 237 FORCED, 174 THIN, 7 WEAK, 0 FAIL, 47 NODATA of 581 routines; 8 runs, 0 broken; 1645922 comparisons".
- Real comparisons of the new code: state 4E, state 00, both turns, and all 32 steps in k_fly, k_free, k_script (all PASS). Of the 33 jumps in kong_entries.c some are reached by invented calls only: "What the count misses".
- `tools/playcheck.py --only kongs`, NATIVE_POISON=1: levels 0, 9, 27, 29, 32, 35, 37, 39, 42, 45, 58, 64, 76, 84 with seeds 1-3 "43 of 43 plays identical", 24 replays "24 of 24 plays identical", 0 places where an ASSUME breaks.
  The same with everybody's C: "43 of 43" and first "21 of 24" (k_fly29, k_fly32, k_fly58: "The rtl of state 4E"); after the repair "24 of 24 plays identical, 20913
  fingerprints, 3251393 calls of C, 0 places", and k_swap39, k_past73, k_friend, k_charge "4 of 4".
- Open: state_in_vehicle_other has 1 difference in another sample (level 58, k_fly58; `$0042`: 00/BB), with an invented WallBank ($89 for $FD): world's hook_walls() in c/world_load.c does not say where the list of walls can lie. `ASSUME(WallBank == 0x00FD)` there,
  tried in a private build, takes it away (17 of 17 plays keep to it); WallList itself can be any address of that bank ($17xx in level 58).
- Thirteen planted faults (entries, steps, state 4E, turns, state 00, level_hook(), body_box(), the end of the loop): thirteen found.

### Third round's numbers (12:05; 512 routines)
Commands and logs: build/scratch/kongs (fz2.sh with lf.txt -> r8_*.log; layers2-5.sh -> L1-L5; plant6.py -> plant7.txt, plant8.txt; pk_q.txt, pw_all_q.txt; covw5.txt; push_check.log). Details: "Third round" below.
- Each file with `--fuzz 60 --force 15 --samples 200` in its levels and replays: together 211 PASS, 199 FORCED, 56 THIN, 14 WEAK, 30 NODATA, 2 FAIL (stay and level_left with invented values: both explained and
  proven below, neither is this area's C). The 56 THIN and 30 NODATA are listed one by one below.
- Real comparisons of their own (helpers entered by the original's callers, layer by layer; 30 levels and about 100 replays): 428 of 512 routines. The 84 without are listed below with what would reach each.
- `tools/results.py kongs`, also `--pushed`: "0 of 512 routines"; all 89 notes of pushed registers looked at (below).
  The 138 routines with "no caller known" are the button actions (called between `lda ActionHeld` and the next load), the requests (after them `lda DeferredEnd`), the six steps of bobbing (behind them `plb, rtl`
  of bob(), whose own results are named) and the two deferred calls (the engine loads everything anew): none hands a register on.
- `tools/ccov.py show build/kongs kongs -w`: "235 of 4812 lines never run in a comparison; 123 of 902 lines with a condition never went every way".
- A fault planted in each of the 11 files was found (`--fuzz 60`).
- `tools/playcheck.py --only kongs`, NATIVE_POISON=1, 16 levels with seeds 1-3 and 50 replays (the k_ ones among them): "99 of 99 plays identical, 54122 fingerprints, 1057637 calls of C, 0 places where the game itself
  breaks an ASSUME". With everybody's C, levels 27, 35, 39, 42, 76, 84 with seeds 1-2, the 11 k_ replays and toa: "25 of 25 plays identical, 18596 fingerprints, 2700236 calls of C, 2 places where the game itself
  breaks an ASSUME": both are scene's (scene_logic.c:347 and scene_upload.c:682, replay k_vehicle45, frame 2736: `SceneNow < 6 && ...`), told to the lead. toa, which differed at 07:24, is identical.

## Third round (2026-12-25, from 08:10): scenarios of this area, the rest without a real comparison, the open points closed

### Scenarios k_* (cfg/scenarios.json; Lua in build/scratch/kongs/k/, put together by add.py there)
All are RULE scenarios: writes into memory at a logic frame, the pads set from the rule. Each was identical with Mesen2 before it was used (`tools/pclockstep.py --scenario ...`, results below).

| scenario | what it does | reached (states of the active Kong are those of the table above) |
|---|---|---|
| k_bird, k_spider, k_friend, k_trunk | level 37; the crate's `$5C` (the animal's type) is written: $238, $240, $244, or left ($234). The Kong is led onto the crate, rides (buttons in turn, 20 frames each; L and R get it off, it mounts again), then is put beside each thing of the level's list, then is no longer kept alive. k_spider has no round beside the things: there the original itself stands still (no logic frame from video frame 6820 on, in Mesen2 and in the program alike; which thing does it was not looked for) | bird: 2D-2F; spider: 22, 25, 67, 68; the animal that comes along: Companion set, team states; elephant: 23, 24, 26, 27, 29, 2B, 2C, 69. Not: 28, 2A (trunk), 30-32, 5E (the animal beaten) |
| k_swap:n | buttons in turn with Select and Start among them | level 27: 61 (swap on land), 6E/6F (swap in water), pause. Level 39: no swap (probably no partner there) |
| k_skip:n | the level is loaded again with Kong 2 in front and the partner there (writes of `$05B5`, `$195B` = $80, `$05AF`, `$04EC`); Kong 2 is dropped along the level until it stands at the water's surface, rolls there and presses B | level 37: it stands at height $2A1 with the water at $298 and rolls (state 3); state 19 never came |
| k_vehicle:n | beside each thing until type $220 is in sight; dropped on it; buttons in turn | levels 45, 64: 58 (in the vehicle), the crash (request 24) |
| k_past:n | the Kongs are put just right of each thing of the list and walk right | level 73 is over after 360 frames (states 1F, 20: probably a bonus room whose time runs out); type $13C not met |
| k_fly:n | Kong and partner stand; writes: the partner's state 53, 4D, 35 or 59 beside it, the active Kong's state 4E; $5C of the partner in 35: an object or 0; both orders of drawing | levels 29, 32, 58: every end of state 4E: 53 -> 14 (hangs), 35 -> 1C (in the barrel), 59 and 4D -> 1 |
| k_free:n | state 00 is written; the pad's directions with B, X and Y; Start | level 35: moves by 1, 2 and 7 pixels or by speed; Start: state 7, $059B = 0 |
| k_script:n | the walk scripts one after the other, by request $29 and by state 75; places and `$194F` are written where a script waits for something | levels 29, 32: all 14 scripts, all 32 steps |
| k_charge | level 42, as the animal: waits until a thing of type $2F8 stands in `$18A7`-`$18A9` with `$18A1` in -$E0..$DF (what $B8AD5C asks), then charges at it | the animal's states 23, 24, 2B, 2C, 69; the moment never came in 9000 frames |

Tried and taken out again: k_gate (type $148 of levels 53-55: never in sight in the blocks $0954-$1412 although entry 0 of level 53's list is of that kind) and k_away (level 73 from entry 16 on: the level ends first).
The replays k_skip26, k_skip27, k_skip38, k_skip80 in build/lockstep are from earlier texts of the rule and are not used.

### Real comparisons
Two more passes, layer by layer as before (the original's callers enter the routine): L4 over the replays an_animal (10), an_kong37, an_visit (13), en_barrel, en_koin, m_team, m_turns, sc_* (13), two_contest and
level 41; L5 over the k_ replays, boss30, boss32-boss36, beetle29, end_again, end_contest, end_played, end_turns, th_tent2, leave_exit2, leave_room5, leave_roomban, leave_done23 and level 37. 0 FAIL but the two
states of the swap in water (below, repaired). Routines with real comparisons of their own: 428 of 512 (before: 395).
- L4 brought 20: add_lives add_lives_shown bob_pushed climb_object companion companion_layer companion_speed end_bob mount_swordfish place_partner push_request rope_object_place state_handle_up state_ride_carry
  state_ride_throw surface_left swordfish take_from_lives_shown throw_thing_riding where_to_fly.
- L5 brought 13: bird count_swap crash_in_vehicle mount_bird mount_spider pause_button spider state_ride_carry_air state_swap_water_1 state_swap_water_2 swap_button_in_water swap_in_water swim_towards.
- Mesen2, the final texts of the rules: k_bird, k_spider, k_friend, k_trunk, k_charge, k_swap:27, k_swap:39, k_skip:37, k_past:73, k_vehicle:45, k_vehicle:64: "11 of 11 runs identical" (build/scratch/kongs/k/lockfinal.txt).

### A real call that broke an ASSUME: the swap in water
k_swap27 was the first play with a swap in water. On its last frame `$B8C469`/`$B8C476` write ActiveKong, OtherKong and AnimKong without having read them; the checker then puts other values there before the C runs, and
run_animation()'s ASSUME (which reads all three) was wrong: "12 differences" and "16 differences" in 1016 and 1030 compared calls. In plain play the values are there, so no play differed. The two states now use
run_animation_of_swap() (c/kong_calls.h), which asks only what the original has read by then. After it: "0 differences" in 1031 and 1010 compared calls.

### stay ($B89FCB) with an invented OBJ_FRAME: proven, the original reads its own return address
Printed from the C in a private program (level 35 seed 1, the failing call): object $0878, OBJ_FRAME $F9EA, `$7FFFFE` = $FF60, so `$BCE526` reads the box's address at $7F794D: $01F8. The box's eight bytes are then
read at $BC01F8, which is the stack page, and S was $01FA on entry. The original calls `$BCE2D4` from $B89FE8 by `jsl`: it pushes $B8 to $01FA and $9FEB to $01F8-$01F9. So the box's first word is the return address
$9FEB on the original's side; the C makes no such push and found $FFFE there. Kong X = $01C0: original $01C0 + $9FEB = $A1AB, C $01C0 + $FFFE = $01BE: the printed "W1800: A1AB/01BE". The second word ($01FC) is the same on
both sides ($53B5), which is why both box words differ by the same amount. No fault of the C: the invented frame points the box into the stack. Since 15:00 the box is made by engine's C (body_box() in c/kong_calls.h), which says
where a shape can lie; the same call now breaks its ASSUME. state_script_start had the same picture once with OBJ_FRAME $9B5F (the program of 2026-12-24, 18:34); it does not fail with the programs since (kong_script: 0 FAIL) and was not printed: probably the same, not proven.

### level_left ($B88336) with an invented LeaveReason: the cause, for world
`$BBA2E5` is `lda $0786,x` and `$BBA2F3` is `lda $0785,x` with DB = $BB and X = (LeaveReason - 1) * 2. With an invented reason (sample: `$195B` = $95FF, X = $2BFC) the address is $BB3382, where nothing answers: the
original gets the last byte on the bus, the operand's upper byte $07 ("W04E8: 07/83"). c/world_leave.c reads both through `EXIT(exit)` = mem16($BB0785 + x): another order of reads (the sound ports are counted) and
whatever the bus held before. Tried in a private program (the file compiled from a copy, nothing changed in the tree): `snes.open_bus = 0x07; EntranceOutside = mem8(0xBB0786 + x);` and the same for LevelNumber with
$BB0785: kong_requests then has "0 FAIL" (before: level_left, 1 difference). In real play the reasons are small numbers and $80 | n, the address stays in memory, both sides are equal.

### constant() in c/object.h: the proposal, for engine
The original reads a kind's number by `lda [$6A],y`: the three bytes at $6A-$6C, plus Y as a 24-bit sum (it goes on into the next bank, it does not wrap), then two reads. The last byte on the bus before the data is the
pointer's bank byte from $6C. Where nothing answers the low byte is therefore the bank byte, and the high byte is the low byte just read. mem16() does not set the bus, so the C gets what some earlier read left.
Sample: gravity_rising $B8E15A, level 35 seed 1, invented `$6C` = $16 (was $FF): "W14DA:16/42 W14DB:16/42" (original $1616, C $4242; build/scratch/kongs/h8.log). Proposal:
```c
static inline u16 word_after(u8 last, u32 at)      /* a 16-bit read by the CPU after `last` was the byte on the bus */
{
    at &= 0xFFFFFF; snes.open_bus = last;
    u8 lo = mem8(at);                 if ((at & 0x40F000) != 0x004000) snes.open_bus = lo;        /* as rd8() in pc/src/bus.c: not for $4000-$4FFF */
    u8 hi = mem8((at + 1) & 0xFFFFFF); if (((at + 1) & 0x40F000) != 0x004000) snes.open_bus = hi;
    return (u16)(lo | hi << 8);
}
static inline u16 constant(int which) { return word_after(ConstantsBank, ((u32)ConstantsBank << 16 | Constants) + (u16)which); }
```
Tried in a private program for this area's own two readers (number_in_bank_ff() in c/kong.h and constant_of() in c/kong.c, both without their ASSUME): c/kong.c "48 PASS, 11 FORCED, 7 THIN, 4 WEAK, 0 FAIL, 9 NODATA"
(constant_of FORCED, before THIN). The published files keep the ASSUME until c/object.h has it.

### The pushed registers: all 89 notes
`tools/results.py kongs --pushed` names 89 routines with 413 places. 396 lie in C routines of this bank (the C caller pushes nothing), 1 in the state 00 that the game never enters ($B8A388), 16 outside the bank. Check: a
private program in which each of the 89 NATIVE lines names the noted registers too, `--fuzz 40` in levels 35, 84, 27, 76 and three replays: 39 routines leave the same value as the original anyway, 50 do not (stay among them, for its own reason). Of the routines
with a place outside the bank, these differ, and each place was read:
- make_kongs_2 X after $B4B6B2: both ways load X anew (`ldx KongInFront`; `ldx ActiveKong` after $B8805A, whose own `phx`/`plx` is the push).
- active_leaves X after $B5BEF9: the way goes to $B5BB7D, whose first call (MachineTouchKong) begins with `ldx CurObject`.
- run_request Y after $BBB8F9 and $BBB983: `tay` at $BBBA71 or `ldy ActiveKong` at $BBB9F3 come first.
- free_partner, free_partner_too, show_mount_icon X and Y after $BEDCA9: `$B28124` saves and restores them (the push), `$BEDAF7` loads Y, the way ends in `jml [$04F5]`.
- free_flight Y after $B8A388: the state that is never entered; `jmp EndTurn` follows.
The others with a place outside (leave_level, make_kongs_1, height_at_far, lose_life, take_life, request, add_lives, add_lives_shown, other_object_has_flag) leave the original's value: "0 differences".

### ccov and planted faults on the program to be published
- `tools/ccov.py show build/kongs kongs -w` after each file's fuzz and one play of the whole area over 10 levels and 22 replays: "235 of 4812 lines never run in a comparison; 123 of 902 lines with a condition never went
  every way" (before: 370 and 133). The 235: kong_requests.c 103 (the animal beaten or leaving, the hit with the swordfish, the thing of type $2D4), kong_script.c 64 (steps of walk scripts that no play ran),
  kong_states.c 22, kong_team.c 11, kong_buttons.c 10, kong_grab.c 9 (thrown_reaches), kong.c 8, kong_things.c 7, kong_more_states.c 1. The 123 one-way conditions were read: they are the same places (bobbing in
  kong.c 477-524, the level rope's ends, the trunk, the vehicle's second Kong, check_deadly_ground() in the team states, levels $45/$46 and $92 by number, the place markers) and guards that never fail in play
  (make_object() without a free block, `number == REQ_LEFT`).
- One fault in each of the 11 files (build/scratch/kongs/plants.txt, plants2.txt), `--fuzz 60`: found in all 11 (plant7.txt, plant8.txt).

### THIN and NODATA of the final fuzz, one by one
THIN and NODATA both mean: no real call in the file's own levels. "Real comparisons" are those of the layer passes (the original's callers enter the routine). The ASSUME shown is the routine's own; which one each
invented call broke was not counted.

| routine | fuzz | invented, impossible, changed | instructions | why | real comparisons |
|---|---|---|---|---|---|
| set_order_y $B882A9 | THIN | 1546, 816, 556 | 5 of 5 | most invented calls break an ASSUME in what it calls | 8 (pass L1) |
| active_leaves $B88307 | NODATA | 1585, 688, 0 | 9 of 9 | writes no memory (a question or a number in a register): an invented call cannot "change something" | 173 (pass L2) |
| not_the_partner $B8831A | NODATA | 1588, 29, 0 | 17 of 17 | writes no memory (a question or a number in a register): an invented call cannot "change something" | none: see the list below |
| constant_of $B89C2C | THIN | 1526, 1045, 481 | 6 of 6 | most invented calls break an ASSUME (`W8(0x44) == 0xFF && (u32)Tmp42 + offset <= 0xFFFF`) | 2 (pass L2) |
| height_at $B8C926 | THIN | 1575, 1143, 432 | 12 of 12 | most invented calls break an ASSUME in what it calls | 378 (pass L1) |
| height_under $B8C92C | THIN | 1567, 992, 575 | 12 of 12 | most invented calls break an ASSUME in what it calls | 335 (pass L1) |
| no_tag_now $B8E25D | NODATA | 1532, 125, 0 | 10 of 10 | writes no memory (a question or a number in a register): an invented call cannot "change something" | 53 (pass L3) |
| set_roll_goal $B8E2B4 | THIN | 1592, 1249, 343 | 8 of 8 | most invented calls break an ASSUME in what it calls | 1 (pass L3) |
| start_bob $B8E587 | THIN | 1584, 1556, 28 | 14 of 14 | most invented calls break an ASSUME (`cpu.x % 2 == 0 && cpu.x <= 10`) | 2 (pass L2) |
| end_bob $B8E5A6 | THIN | 1553, 821, 429 | 6 of 6 | most invented calls break an ASSUME in what it calls | 20 (pass L4) |
| bob_fall_in $B8E5E1 | NODATA | 1551, 1551, 0 | 26 of 26 | every invented call breaks an ASSUME (`cpu.db == 0xFF`) | 1 (pass L2) |
| bob_sink $B8E618 | NODATA | 1555, 1555, 0 | 21 of 21 | every invented call breaks an ASSUME (`cpu.db == 0xFF`) | 7 (pass L2) |
| bob_rise $B8E642 | NODATA | 1565, 1565, 0 | 23 of 23 | every invented call breaks an ASSUME (`cpu.db == 0xFF`) | 38 (pass L2) |
| bob_down $B8E670 | NODATA | 1539, 1539, 0 | 22 of 22 | every invented call breaks an ASSUME (`cpu.db == 0xFF`) | 121 (pass L2) |
| bob_up $B8E6A2 | NODATA | 1546, 1546, 0 | 25 of 25 | every invented call breaks an ASSUME (`cpu.db == 0xFF`) | 101 (pass L2) |
| bob_pushed $B8E6D9 | NODATA | 1553, 1553, 0 | 19 of 19 | every invented call breaks an ASSUME (`cpu.db == 0xFF`) | 275 (pass L4) |
| trail_step $B8F0AE | THIN | 1536, 1072, 464 | 23 of 23 | most invented calls break an ASSUME in what it calls | 162 (pass L1) |
| suck $B8C663 | NODATA | 1737, 434, 0 | 13 of 13 | writes no memory (a question or a number in a register): an invented call cannot "change something" | none: see the list below |
| rope_speed $B8D544 | NODATA | 1800, 110, 0 | 11 of 11 | writes no memory (a question or a number in a register): an invented call cannot "change something" | 35 (pass L1) |
| upright_rope_left $B8D55C | THIN | 1763, 90, 1673 | 25 of 41 | 16 instructions lie in branches that no call of this run took | 23 (pass L2) |
| upright_rope_right $B8D566 | THIN | 1799, 108, 1691 | 24 of 40 | 16 instructions lie in branches that no call of this run took | 46 (pass L2) |
| turn_carried $B8D75D | THIN | 1751, 1407, 344 | 22 of 22 | most invented calls break an ASSUME in what it calls | 1 (pass L2) |
| ride_y $B8D97C | THIN | 1769, 947, 539 | 14 of 15 | most invented calls break an ASSUME (`mount_known() && MountType != 0`) | 254 (pass L1) |
| pick_up_riding $B8DA83 | THIN | 1746, 293, 131 | 4 of 9 | 5 instructions lie in branches that no call of this run took | 251 (pass L1) |
| take $B8DABF | THIN | 1772, 968, 804 | 32 of 32 | most invented calls break an ASSUME in what it calls | 1 (pass L1) |
| pick_up_in_water $B8DB0F | THIN | 1762, 15, 1747 | 12 of 28 | 16 instructions lie in branches that no call of this run took | 76 (pass L1) |
| find_to_suck $B8DB56 | THIN | 1792, 89, 1703 | 21 of 45 | 24 instructions lie in branches that no call of this run took | 119 (pass L1) |
| start_sucking $B8DBBC | THIN | 1746, 1600, 116 | 74 of 74 | most invented calls break an ASSUME in what it calls | none: see the list below |
| throw_thing_riding $B8DCBB | THIN | 1758, 1171, 449 | 20 of 20 | most invented calls break an ASSUME in what it calls | 15 (pass L4) |
| ride_a $B8DD50 | NODATA | 1769, 1769, 0 | 40 of 42 | every invented call breaks an ASSUME in what it calls | 46 (pass L1) |
| ride_r $B8DD6D | NODATA | 1777, 1759, 0 | 37 of 39 | most invented calls break an ASSUME in what it calls; the possible invented calls changed nothing: probably they end at its first question | 35 (pass L1) |
| ride_air_a $B8DD82 | NODATA | 1803, 1803, 0 | 53 of 55 | every invented call breaks an ASSUME in what it calls | 172 (pass L1) |
| ride_air_r $B8DDA3 | NODATA | 1800, 1800, 0 | 34 of 36 | every invented call breaks an ASSUME in what it calls | 203 (pass L1) |
| dive_speed $B8DEA7 | NODATA | 1800, 99, 0 | 15 of 15 | writes no memory (a question or a number in a register): an invented call cannot "change something" | 379 (pass L1) |
| drop_in_water $B8DF5E | THIN | 1768, 1117, 489 | 20 of 20 | most invented calls break an ASSUME in what it calls | none: see the list below |
| grab_handle $B8C793 | NODATA | 771, 771, 0 | 9 of 9 | every invented call breaks an ASSUME (`cpu.y == this_data()`) | 21 (pass L1) |
| rope_at_hands $B8C959 | THIN | 779, 183, 596 | 48 of 55 | 7 instructions lie in branches that no call of this run took | 188 (pass L1) |
| rope_at $B8CA00 | THIN | 784, 728, 56 | 6 of 6 | most invented calls break an ASSUME in what it calls | 366 (pass L1) |
| upright_at $B8CB00 | THIN | 788, 655, 133 | 12 of 12 | most invented calls break an ASSUME in what it calls | 32 (pass L2) |
| handle_in_reach $B8CB19 | THIN | 764, 250, 514 | 9 of 14 | 5 instructions lie in branches that no call of this run took | 442 (pass L1) |
| thrown_reaches $B8CB37 | NODATA | 785, 785, 0 | 9 of 9 | every invented call breaks an ASSUME (`cpu.y == this_data()`) | none: see the list below |
| mount_request $B8852A | THIN | 3228, 2902, 31 | 66 of 66 | most invented calls break an ASSUME in what it calls | 1 (pass L2) |
| mount_animal $B88557 | THIN | 3266, 3157, 109 | 49 of 49 | most invented calls break an ASSUME in what it calls | 1 (pass L2) |
| mount_beaten $B88660 | NODATA | 3184, 917, 0 | 22 of 22 | the possible invented calls changed nothing: probably they end at its first question | none: see the list below |
| dismount $B88693 | NODATA | 3178, 799, 0 | 54 of 54 | the possible invented calls changed nothing: probably they end at its first question | 1 (pass L2) |
| companion_leaves $B887A3 | NODATA | 3228, 3228, 0 | 14 of 14 | every invented call breaks an ASSUME in what it calls | none: see the list below |
| partner_enters_barrel $B88A23 | THIN | 3239, 2934, 305 | 48 of 48 | most invented calls break an ASSUME in what it calls | none: see the list below |
| smoke_offset $B88B5F | NODATA | 3186, 0, 0 | 10 of 10 | writes no memory (a question or a number in a register): an invented call cannot "change something" | 18 (pass L1) |
| turn_into_animal $B88CBD | THIN | 3249, 3190, 59 | 36 of 36 | most invented calls break an ASSUME (`cpu.a >= 1 && cpu.a <= 4`) | 7 (pass L1) |
| grab_rope_object $B88E80 | THIN | 3249, 2591, 658 | 60 of 60 | most invented calls break an ASSUME in what it calls | 1 (pass L1) |
| die $B892DD | THIN | 3247, 350, 2897 | 281 of 373 | 92 instructions lie in branches that no call of this run took | none: see the list below |
| swim_towards $B89A13 | THIN | 3293, 3041, 252 | 16 of 16 | most invented calls break an ASSUME in what it calls | 62 (pass L5) |
| walk_script $B89BEA | THIN | 3214, 2017, 1197 | 8 of 8 | most invented calls break an ASSUME in what it calls | none: see the list below |
| start_script $B8F39B | THIN | 778, 733, 45 | 17 of 17 | most invented calls break an ASSUME (`number < 15 && number != 4`) | 4 (pass L1) |
| start_place $B89E83 | THIN | 792, 479, 313 | 17 of 17 | most invented calls break an ASSUME in what it calls | 48 (pass L1) |
| turn_left $B89EBE | THIN | 762, 412, 285 | 4 of 4 | most invented calls break an ASSUME in what it calls | 2 (pass L1) |
| leave_falling $B8A011 | NODATA | 1535, 1535, 0 | 7 of 7 | every invented call breaks an ASSUME in what it calls | none: see the list below |
| leave_swimming $B8A027 | NODATA | 1550, 1549, 1 | 5 of 5 | most invented calls break an ASSUME in what it calls | none: see the list below |
| move_along_rope $B8A4C9 | THIN | 1551, 51, 1500 | 40 of 46 | 6 instructions lie in branches that no call of this run took | 188 (pass L1) |
| state_handle_up $B8A72D | THIN | 1551, 1361, 190 | 37 of 40 | most invented calls break an ASSUME in what it calls | 14 (pass L4) |
| climb_object $B8A763 | NODATA | 1538, 1538, 0 | 38 of 49 | every invented call breaks an ASSUME in what it calls; 11 instructions lie in branches that no call of this run took | 14 (pass L4) |
| rope_object_place $B8A7CB | NODATA | 1515, 1515, 0 | 13 of 13 | every invented call breaks an ASSUME in what it calls | 15 (pass L4) |
| state_handle_up_end $B8A805 | THIN | 1559, 1312, 247 | 53 of 53 | most invented calls break an ASSUME in what it calls | none: see the list below |
| at_way_out $B8A9DE | THIN | 1525, 1214, 311 | 21 of 21 | most invented calls break an ASSUME in what it calls | none: see the list below |
| state_ride_walk $B8AC29 | THIN | 1539, 850, 689 | 27 of 27 | most invented calls break an ASSUME in what it calls | 279 (pass L1) |
| state_ride_surface $B8AC56 | THIN | 1599, 815, 784 | 32 of 32 | most invented calls break an ASSUME in what it calls | 44 (pass L2) |
| state_ride_suck $B8ACFA | THIN | 1559, 880, 679 | 28 of 28 | most invented calls break an ASSUME in what it calls | none: see the list below |
| state_ride_cry $B8AD12 | THIN | 1562, 839, 723 | 28 of 28 | most invented calls break an ASSUME in what it calls | 23 (pass L1) |
| state_ride_charge $B8AD28 | THIN | 1574, 955, 619 | 26 of 26 | most invented calls break an ASSUME in what it calls | 91 (pass L1) |
| state_fly $B8AD3A | THIN | 1559, 515, 1044 | 28 of 33 | 5 instructions lie in branches that no call of this run took | 585 (pass L1) |
| charge_at_2f8 $B8AD5C | THIN | 1584, 0, 7 | 14 of 45 | 31 instructions lie in branches that no call of this run took | 538 (pass L1) |
| strike_from_flight $B8ADF5 | THIN | 1554, 1232, 322 | 16 of 16 | most invented calls break an ASSUME in what it calls | 7 (pass L1) |
| state_with_other $B8AF11 | THIN | 1586, 1297, 289 | 14 of 14 | most invented calls break an ASSUME in what it calls | 106 (pass L1) |
| takeover_speed $B8B0A3 | NODATA | 1533, 700, 0 | 27 of 27 | writes no memory (a question or a number in a register): an invented call cannot "change something" | 27 (pass L1) |
| state_still $B8BFB4 | NODATA | 1731, 609, 0 | 1 of 1 | writes no memory (a question or a number in a register): an invented call cannot "change something" | none: see the list below |
| state_wait_start $B8BFDA | THIN | 1785, 521, 1264 | 46 of 55 | 9 instructions lie in branches that no call of this run took | none: see the list below |
| place_a $B8E31E | NODATA | 1159, 1159, 0 | 7 of 7 | every invented call breaks an ASSUME (`group_known()`) | none: see the list below |
| place_b $B8E32D | NODATA | 1141, 1132, 9 | 2 of 2 | most invented calls break an ASSUME (`group_known()`) | 4942 (pass L2) |
| is_mounted $B8E7DF | THIN | 1146, 394, 153 | 31 of 65 | 34 instructions lie in branches that no call of this run took | 885 (pass L2) |
| spat_ball $B8E8E6 | THIN | 1156, 954, 202 | 47 of 49 | most invented calls break an ASSUME in what it calls | 257 (pass L1) |
| spider $B8E961 | THIN | 1171, 568, 594 | 40 of 49 | 9 instructions lie in branches that no call of this run took | 1202 (pass L5) |
| companion $B8EB00 | THIN | 1172, 717, 455 | 62 of 62 | most invented calls break an ASSUME in what it calls | 169 (pass L4) |
| where_to_fly $B8EC24 | THIN | 1190, 1017, 173 | 32 of 32 | most invented calls break an ASSUME in what it calls | 176 (pass L4) |
| animal_crate $B8EE88 | THIN | 1150, 762, 388 | 72 of 72 | most invented calls break an ASSUME in what it calls | 1153 (pass L2) |
| make_thing $B8EF45 | THIN | 1150, 1140, 10 | 8 of 8 | most invented calls break an ASSUME (`cpu.a >= TYPE_ELEPHANT && cpu.a <= TYPE_COMPANION && cpu.a % 4 == 0`) | 1 (pass L2) |
| carries_away $B8F299 | THIN | 1176, 1020, 156 | 13 of 13 | most invented calls break an ASSUME (`cpu.x == 0`) | none: see the list below |

### Without a real comparison: what would reach each
84 routines. What files each request outside this bank is in the table of requests above. "Probably" marks where the way is read from the code and was not seen.
- **A way out of a level that is walked through (request 1D, filed only at $BBCC3C by type $148, levels 53-55; that code never ran in any play):** leave_request, leave_through, leave_falling, leave_swimming,
  leave_swim_or_walk, leave_after_glide, state_leave_fall, state_leave_swim, state_leave_walk, state_leaver_waits, state_fly_to_leaver, glide_other_to_active, at_way_out, at_height_of_way_out, walk_and_turn (the
  last five probably belong here). Needs: the thing of type $148 made (k_gate did not get it into the blocks) and a Kong crossing it.
- **The updraft (request 16, only from charge_at_2f8, `$B8AD5C`):** into_updraft, state_updraft. Needs level 42 as the animal, charging at a thing of type $2F8 while it and the Kong stand in `$18A7`-`$18A9` and
  `$18A1` is within -$E0..$DF; k_charge waited 9000 frames for that. What sets `$18A1`-`$18A9` (bank $B3) is not read.
- **Skipping over water (state 19):** state_skip_water, skip_again, skip_left, skip_right, skip_no_side. Needs Kong 2 with bit $1000 of its animation flags, the water's surface less than $18 above its feet, and B.
  k_skip:37 rolls there with B pressed every 6 frames; which animation sets the bit is not known.
- **The elephant's trunk and ducking:** suck, start_sucking, state_ride_suck, sprayed, drop_in_water, state_ride_duck. k_trunk rode for 2700 frames with every button; states 28 and 2A never came. Needs probably
  water or a thing in the trunk's reach (find_to_suck) when the button is pressed.
- **The animal beaten or gone:** mount_beaten (request 22), state_mount_lost, state_fly_hurt, companion_leaves (request 20). Needs an enemy that hits the ridden animal; k_bird's last part (not kept alive, beside each
  thing) left the level without one.
- **Vehicles (type $220; levels 45, 64, 112, 113, 123):** state_in_vehicle_other (needs the partner there when the Kong gets in), state_vehicle_out, state_vehicle_gone, state_wait_start, state_wait_start_2 (probably
  the start and the end of the ride; the last two also for two players, `TwoPlayerMode` = 1).
- **Team throw:** thrown_reached, thrown_reaches, state_thrown_fetched, state_thrown_holds, partner_fetched, partner_back_request, aim_at_shoulders, not_the_partner, jump_with (request 0E from $B6BF8D). Needs the
  thrown partner to land on a handle or to lie there and be fetched; throw32 throws without that.
- **Ropes, handles, barrels:** grab_level_rope_from_upright, grab_upright_rope_from_level (a level with both kinds of rope crossing), rope_falls (request 0D from $B6EC91), state_handle_up_end, barrel_fires_up
  (request 1C from $BEDEB2), partner_enters_barrel (request 19 from $BED042, needs the partner).
- **Ends of bosses and walk scripts:** after_boss (request 2A from $B6F1B7), walk_script (request 29 from $B5BF02), state_script_cheer, state_script_hidden, state_script_other, state_on_ball. The boss replays
  (boss29-boss36, written hits) were in the passes and did not call them: needs a boss played to its end with the walk that follows, or the levels that begin with a script.
- **Bonus rooms:** bonus_won (request 28 from $BBD821). Needs a bonus room won.
- **Lives and falls:** die (request 25 from $B2F317, $B5DF13, $B5E204), start_fallen_in_water, fall_faster, short_jump_or_down, state_dive_turn, state_0a, state_15, state_6b, state_6c, state_6d, state_still (56:
  one `rts`). For the five numbered states nobody was seen to set them: open.
- **Two players as a team:** take_over_start, take_over_y. Needs pad 2 pressing Start or Y while the other plays (two_team40 presses at random and never at such a moment).
- **The rocket (level 76):** rocket_main, rocket_lands_itself. Not compared in any pass although level 76 was played; why was not looked for: open.
- **Places (types 004, 12C, 130, 134, 264):** place_a, place_marker, blinking_place, show_or_hide_place, own_palette. Where they are made is an open question below.
- **Type $13C (level 73):** carries_away, carried_away (request 17). The level ends 360 frames after its start in k_past73; needs the Kong right of the thing before that.
- **Left over from development:** begin_free_flight, free_flight (state 00). No way in the game.
- height_at_far ($B8C91E): called from $B2F209 (things' bank); no play ran that code.

## What the count misses (2026-12-25)
All code of the bank that was found is C. `tools/progress.py --tree --banks` still has 355 bytes of $B8 as the original's: code that goes on behind a pushed return address, which is C inside the routine it belongs to:
$B8A7E8-$B8A804 (climb_object, behind `jml [$0042]`), $B8C7A7-$B8C873 (grab_handle), $B8CB4B-$B8CBB1 (thrown_reaches), six times `lda ActionHeld` behind the buttons' tables ($B8CC88, $CC99, $CCAA, $CCBB, $CCCC,
$CCDD: read_buttons). Lines for cfg/computed_jumps.txt (the lead's file) would tell the count.

How the last 1436 bytes became C:
- **$B8805A-$B880BF**: 34 jumps for other banks, c/kong_entries.c ($B8809C: kong_start.c). Each does what its routine does.
- **The steps of the walk scripts**, $B8F5B9 and on: the functions of `steps[]` in c/kong_script.c, now also as the original enters them (`jmp ($0002,x)`, X = the step). $B8F9F0 hands the time in A to the box.
- **$B89F2C, $B89F34**: c/kong_turn.c. A = X = 4 * the state, Y = the Kong when the state begins.
- **State 00** ($B8A37E): `jsl $B8E3A3` and so on until Start; then `$059B` loses bit 0200 and the Kong lands. The earlier text here, that it is called with jsr and breaks the stack, was wrong: the bytes at $B8A388 are `22 A3 E3 B8`.
- **State 4E** ($B8BAB8): the active Kong flies to the partner in a straight way of GlideSteps frames (glide()). When it is there, what the partner does decides: 53 (hangs on a handle): it takes over the handle; 35 (in a
  barrel): it is in it, too; 59 (in the vehicle): the partner stays there; else (4D): the partner follows again. In the last two the active Kong stands where the partner stood.

Without a real comparison after 31 more replays (`kong_entries`: "0 FAIL"), and where each is called from, that is, what a play would have to reach:

| entry | callers |
|---|---|
| $B88063, $B88066 (free flight), $B8808D (take_life) | none found |
| $B88078 gravity_falling | $B9B3E2 |
| $B88081 add_lives | $BBB2DB |
| $B8808A lose_life | $B5F9CE |
| $B88096 start_bob, $B88099 bob, $B880AE end_bob | $BED38B-$BEDA82 (items: things that float, probably) |
| $B8809F select_active_kong | $BEDD10, $BEDED2, $BEDF01 |
| $B880A8 leave_at_once | $BECBA8 |
| $B880B1 height_at_far | $B2F209, $B9B263 |
| $B880B7 not_the_partner (an answer only: writes nothing) | $B6A772, $B6C7D2, $B6C807 |

State 54 (state_fly_to_leaver) has none either: leave_after_glide() ($B883E9) begins it when bit 2 of GameFlags2 is set as the partner leaves the level (probably); no play had that.

### The rtl of state 4E: what it does
The objects' loop ($BBB8CE) reaches an object's routine with its address pushed and `rtl`, and the routine ends with `jml [$04F5]`, back into the loop. So nothing of the loop's own lies on the stack while an object runs, and
the two `rtl` ($B8BBCB and $B8BBE3, with 53 and with 35) take the return address of the loop: the frame goes on behind the `jsl` to the loop. For that one frame the objects behind the Kong get no turn, no request is carried out,
no deferred call is made and the trail gets no entry. Watched in Mesen2 by scenario k_fly. The C runs the original's `rtl` (end_all_turns()), because what follows is the rest of the frame.
With everybody's C the loop itself is C (engine's run_objects()), called by scene's frame through original(). An `rtl` inside of it finds no way back that the runtime follows, and the game ran astray (replays k_fly29,
k_fly32, k_fly58; not with the kongs' C alone). So end_all_turns() asks engine's end_objects_loop() (c/engine_run.c): when the loop is C, it stops behind this object, as the `rtl` would make it, and returns to its caller. With only
the kongs' C (4 of 4 plays) or only engine's (k_fly32) the runtime follows the `rtl` itself. Scene's and engine's C together without the kongs' would probably still go astray: there nobody asks (not tried).

## Dead code
$B8A003-$B8A010, $B8A570, $B8D64E, $B8E2C4, $B8A8D2 (does nothing), $B8E1FA (one rts), the script steps $B8F692, $B8F6BD, $B8F74D, $B8F75F, $B8F796, $B8F7E8 (no script has them), everything from $B8FA1D (not looked at).
State 00 with $B8E369 and $B8E3A3: free flight of the Kong with the pad, left over from development; nothing in this bank begins it but the entry $B88063, whose callers were not found.

## Bugs of the original (kept)
1. `$B8BAB8`, state 4E: two of its ways out ($B8BBCB, $B8BBE3) are `rtl` instead of the jump to the object loop: the objects behind the Kong have no turn in that frame ("The rtl of state 4E").
2. (Taken back: state 00 has no fault in its call.)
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

## The three FAILs of 12:46, and what they had in common
The lead's run of `kongs` (levels 35, 58, 40, 84, 37, replays toa, animal58, boss33, `--fuzz 60`) had FAIL in end_turn, end_turn_short and state_absent, all with invented values. All three end in the level's hook ($B8A0A7); level 58 has
the one for its walls ($BB9FAF), which asks for the ground. Printed with NATIVE_STATE=1: `$8C`-`$93` (the map's and the terrain's pointers) = $FFF0 and the like, `$1966` = $B7 instead of $CB (upper byte of the ground routine: bytes
that are no routine, `brk` at $B73337), `$71` = $01 (CurObject in the stack page). The C called the hook by original(), so the original ran without the ASSUMEs that world's and engine's C has for the same routines. Now
level_hook() in c/kong_calls.h calls world's run_level_hook().

**The rule from it:** another area's routine that is C is called as C, not by original(): original() leaves out what its C says about the values. The same was done with the Kong's box (stay, fall_and_move, state_updraft), the landing
(land(), stand()), the crate's test ($1864 can hold two addresses) and the groups ($1780). Three more conditions came from longer fuzz: what the states with something in the hands hold is an object or nothing (state_carry: Carried =
$01E6 in the stack); a Kong whose animation's routine is $B9BD33 has a row of animations in +3C (state_thrown_fetched: $14xx, no animation); the stroke of the swordfish takes its carry from `cmp #$023C`, so it needs the
swordfish (state 63 without one: animation speed $F4 against $F5).

Of the "2 broken" runs both lines were one run, the replay boss33: ccheck's time limit of 100 s for each run (`--timeout`); with `--timeout 1400` it ends.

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
- stay ($B89FCB) and level_left ($B88336) with invented values: both explained in "Third round" (the original reads its own return address as a box; a read where nothing answers in world's leave_through_exit()).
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
- Which thing of level 37 makes the game stand still when the spider is ridden beside it (scenario k_spider's first form, 2026-12-25: no logic frame any more, in Mesen2 and in the program alike).
- Which animation sets bit $1000 of the animation flags that skipping over water asks for (jump(), $B8D65E; k_skip:37 rolls at the water without it).
- Animals' and objects' meaning is read from the code, only few were seen. Names with "probably" are guesses.
- $B8E31E and its kin (types 004, 12C, 130, 134, 264): where they are made.
