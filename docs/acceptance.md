# Acceptance: faults planted in the readable C, 2026-12-25
**Not finished.** 77 of 120 planned faults were run; then the user's rule "no long play runs" stopped the work (15:46). No area is accepted by this document. What is missing is listed under "Owed"; nothing there counts as found or passed.

An independent test of the checks: in a private copy, one fault at a time was put into the C of an area, and the two checks that an area agent runs were run on it. The routines came from a random draw over the area's files
and from lists of loops, tables, ASSUMEs and pairs of calls, without looking at which lines the area says it tested. Nothing in c/ was changed or repaired.

How each plant was run (script: build/scratch/accept/run.py, not in git):
- `tools/ccheck.py <the routines nearest to the line, at most six> --fuzz 60` over up to 4 levels and replays that enter them (from a count of calls over attract, 248 replays and 161 levels, seed 1); if nothing failed,
  the plant's whole file over up to 10 more. "Real calls": it also fails with `--fuzz 0 --force 0`. Otherwise only invented values show it, and the count says how lucky the find was.
- `NATIVE_POISON=1 tools/playcheck.py --only <area>` over the same runs, in most cases up to 10 more when it saw nothing and ccheck had no real call.
- "Found" means: more differences than the same program without the fault has in the same runs. Where the program without the fault fails, too, its number is given.
- State A: the published C of 12:47 (sha1 of c/ begins a47be99b1c, 120 files): 73 plants. State B: the published C of 15:27 (529c4464af, 130 files): things8, world8, scene8, menu8.

## Result
| area | plants | found by ccheck in real calls | only in invented calls | found by playcheck | playcheck alone | NOT FOUND by either |
|---|---|---|---|---|---|---|
| engine | 8 | 5 | 2 | 4 | 0 | 1 |
| kongs | 8 | 1 | 5 | 2 | 0 | 2 |
| enemies | 7 | 3 | 3 | 2 | 0 | 1 |
| things | 8 | 3 | 3 | 3 | 0 | 2 |
| world | 8 | 3 | 4 | 1 | 0 | 1 |
| scene | 8 | 6 | 0 | 6 | 1 | 1 |
| menu | 8 | 6 | 1 | 5 | 0 | 1 |
| sound | 7 | 6 | 0 | 4 | 0 | 1 |
| items | 7 | 5 | 1 | 5 | 1 | 0 |
| anims | 7 | 5 | 2 | 4 | 0 | 0 |
| all | 76 | 43 | 21 | 36 | 2 | 10 |

## Not found by ccheck
- **engine4**, engine_anim.c:447 `animate_keep_state`: `animate_keep_state, RTL, A | X | Y | C)` → `animate_keep_state, RTL, X | Y | C)`
  - A no longer named as a result. ccheck compares only what is named (by construction). Real play did enter the C with random values in A afterwards (NATIVE_POISON) and stayed identical, and `tools/results.py engine --pushed` says nothing: probably no caller reads A, so probably no fault at all. Needed: nothing, or a caller that reads A.
  - ccheck: `animate_keep_state: 1 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 1 routines; 3 runs, 0 broken; 35561 comparisons; 7 of 7 instructions run`
  - ccheck, whole file, more runs: `engine_anim: 10 PASS, 14 FORCED, 3 THIN, 0 WEAK, 1 FAIL, 1 NODATA of 29 routines; 6 runs, 0 broken; 214012 comparisons; 3335 of 3353 instructions run`
  - playcheck: `3 of 3 plays identical, 578 fingerprints, 47191 calls of C, 0 places where the game itself breaks an ASSUME`, more runs: `7 of 7 plays identical, 1541 fingerprints, 142325 calls of C, 0 places where the game itself breaks an ASSUME`

- **kongs3**, kong_team.c:475 `state_fly_to_leaver`: `LevelNumber < 0x25) after_b` → `LevelNumber <= 0x25) after_`
  - the state never made: state $54 (the partner flies to the one who leaves) was entered by none of 410 runs, so only invented calls remain, and among 511 + 2115 of them none showed a difference with the level number exactly $25, the only value where `<` and `<=` differ. All instructions ran (43 of 43): coverage does not show it. Needed: a scenario in which both Kongs leave level $25 (37) while GameFlags2 has the bit that starts state $54 (no play had that, docs/kongs.md), or a longer fuzz (owed).
  - ccheck: `state_fly_to_leaver: 0 PASS, 1 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 1 routines; 3 runs, 0 broken; 511 comparisons; 41 of 43 instructions run`
  - ccheck, whole file, more runs: `kong_team: 16 PASS, 16 FORCED, 12 THIN, 1 WEAK, 0 FAIL, 4 NODATA of 49 routines; 6 runs, 0 broken; 115739 comparisons; 1459 of 1493 instructions run`
  - playcheck: `4 of 4 plays identical, 2551 fingerprints, 40644 calls of C, 0 places where the game itself breaks an ASSUME`

- **kongs7**, kong_grab.c:210 `hands_full`: `hands_full, RTS, X | C)` → `hands_full, RTS, X)`
  - the carry no longer named. ccheck compares only what is named; playcheck: the caller that reads it is C as well (probably the only one that does) and takes the value from the C function, so the result named on the NATIVE line is not used in this play. `tools/results.py kongs` does see it: "FAIL c/kong_grab.c hands_full $B8C911: read: C (after $B8C764)".
  - ccheck: `hands_full: 0 PASS, 0 FORCED, 0 THIN, 1 WEAK, 0 FAIL, 0 NODATA of 1 routines; 3 runs, 0 broken; 18139 comparisons; 8 of 8 instructions run`
  - ccheck, whole file, more runs: `kong_grab: 5 PASS, 4 FORCED, 2 THIN, 1 WEAK, 0 FAIL, 2 NODATA of 14 routines; 6 runs, 0 broken; 51410 comparisons; 497 of 499 instructions run`
  - playcheck: `4 of 4 plays identical, 1962 fingerprints, 38725 calls of C, 0 places where the game itself breaks an ASSUME`, more runs: `6 of 6 plays identical, 2648 fingerprints, 48311 calls of C, 0 places where the game itself breaks an ASSUME`

- **enemies5**, enemies_shared.c:134 `on_screen`: `on_screen, RTL, X | Y | C)` → `on_screen, RTL, X | C)`
  - Y no longer named. ccheck compares only what is named; the plays stayed identical. `tools/results.py enemies` alone says nothing, with `--pushed` a note: "on_screen $B6F186: pushed: Y (after $B692D8 and 1 more)". Whether anybody uses the Y that is pushed was not looked at.
  - ccheck: `on_screen: 0 PASS, 0 FORCED, 0 THIN, 1 WEAK, 0 FAIL, 0 NODATA of 1 routines; 3 runs, 0 broken; 10821 comparisons; 14 of 14 instructions run`
  - ccheck, whole file, more runs: `enemies_shared: 6 PASS, 22 FORCED, 13 THIN, 2 WEAK, 0 FAIL, 4 NODATA of 47 routines; 1 runs, 0 broken; 40634 comparisons; 431 of 440 instructions run`
  - playcheck: `3 of 3 plays identical, 2194 fingerprints, 49221 calls of C, 0 places where the game itself breaks an ASSUME`, more runs: `1 of 1 plays identical, 900 fingerprints, 15840 calls of C, 0 places where the game itself breaks an ASSUME`

- **things7**, things_ride.c:434 `ride_height_of_wall`: `ride_height_of_wall, RTS, A | X)` → `ride_height_of_wall, RTS, X)`
  - A no longer named, the routine's only answer. ccheck compares only what is named; playcheck: the caller that reads it is C as well (probably the only one that does) and takes the value from the C function, so the result named on the NATIVE line is not used in this play. `tools/results.py things` sees it: "FAIL c/things_ride.c ride_height_of_wall $B2BA4E: read: A low (after $B2B9FC), A high byte (after $B2B9FC)".
  - ccheck: `ride_height_of_wall: 1 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 1 routines; 3 runs, 0 broken; 1785 comparisons; 45 of 45 instructions run`
  - ccheck, whole file, more runs: `things_ride: 0 PASS, 11 FORCED, 12 THIN, 0 WEAK, 1 FAIL, 2 NODATA of 26 routines; 6 runs, 0 broken; 51804 comparisons; 1145 of 1593 instructions run`
  - playcheck: `4 of 4 plays identical, 3526 fingerprints, 63917 calls of C, 0 places where the game itself breaks an ASSUME`

- **things8**, things_lab.c:978 `lab_choose_next`: order of `end_smoking(); set_animation(0x2B6);` turned round
  - probably no fault: the first call writes the smoke's state and the palette, the second the animation of the same object, and neither reads what the other writes (read in the C, not proven). All but one of the routine's 233 instructions ran, 18 real calls compared. Needed: a longer fuzz to make sure (owed).
  - ccheck: `lab_choose_next,lab_boss: 2 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 2 routines; 3 runs, 0 broken; 55067 comparisons; 498 of 500 instructions run`
  - ccheck, whole file, more runs: `things_lab: 14 PASS, 22 FORCED, 71 THIN, 0 WEAK, 1 FAIL, 23 NODATA of 131 routines; 3 runs, 0 broken; 129059 comparisons; 5524 of 5915 instructions run`
  - playcheck: `4 of 4 plays identical, 5969 fingerprints, 259928 calls of C, 0 places where the game itself breaks an ASSUME`, more runs: `3 of 3 plays identical, 2065 fingerprints, 88561 calls of C, 0 places where the game itself breaks an ASSUME`

- **world6**, world_camera.c:668 `shake_sideways`: `shake_sideways, RTL, X | Y)` → `shake_sideways, RTL, X)`
  - Y no longer named. ccheck compares only what is named; one replay (sc_opens) enters the routine, 4 calls, and stayed identical with random values in Y. `tools/results.py world --pushed` gives a note only: "shake_sideways $B7E46C: pushed: Y (after $B4CB7B)".
  - ccheck: `shake_sideways: 1 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 1 routines; 1 runs, 0 broken; 548 comparisons; 7 of 7 instructions run`
  - ccheck, whole file, more runs: `world_camera: 4 PASS, 1 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 5 routines; 6 runs, 0 broken; 103549 comparisons; 378 of 378 instructions run`
  - playcheck: `1 of 1 plays identical, 493 fingerprints, 23911 calls of C, 0 places where the game itself breaks an ASSUME`

- **scene7**, map_walk.c:473 `find_new_place`: `xB4B970, find_new_place, RTS, X)` → `xB4B970, find_new_place, RTS, 0)`
  - X no longer named. ccheck compares only what is named; playcheck: the caller that reads it is C as well (probably the only one that does) and takes the value from the C function, so the result named on the NATIVE line is not used in this play. `tools/results.py scene` sees it: "FAIL c/map_walk.c find_new_place $B4B970: read: X (after $B4BA7A)".
  - ccheck: `find_new_place: 1 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 1 routines; 3 runs, 0 broken; 16086 comparisons; 35 of 35 instructions run`
  - ccheck, whole file, more runs: `map_walk: 27 PASS, 6 FORCED, 7 THIN, 2 WEAK, 1 FAIL, 1 NODATA of 44 routines; 6 runs, 0 broken; 236253 comparisons; 947 of 947 instructions run`
  - playcheck: `3 of 3 plays identical, 1044 fingerprints, 11682 calls of C, 0 places where the game itself breaks an ASSUME`, more runs: `5 of 5 plays identical, 3119 fingerprints, 34768 calls of C, 0 places where the game itself breaks an ASSUME`

- **scene8**, map_areas.c:231 `make_area_0` (found by playcheck only): `ASSUME(WholeMapPart < 4);` → `ASSUME(WholeMapPart < 1);`
  - **not decided for ccheck**: make_area_0 FAILs without the fault as well (28 differences, 32 with it; in the wider runs 37 and 37), so its verdict is the same with and without the fault, and the real call that breaks the ASSUME did not stand out. No run with real calls alone was made (owed). playcheck names it at once: "ASSUME BROKEN in play ... replay too: map_areas.c:231 frame 7643: WholeMapPart < 1".
  - ccheck: `make_area_0: 0 PASS, 0 FORCED, 0 THIN, 0 WEAK, 1 FAIL, 0 NODATA of 1 routines; 3 runs, 0 broken; 6104 comparisons; 123 of 123 instructions run`
  - ccheck, whole file, more runs: `map_areas: 15 PASS, 32 FORCED, 11 THIN, 0 WEAK, 2 FAIL, 4 NODATA of 64 routines; 6 runs, 0 broken; 647077 comparisons; 1898 of 1940 instructions run`
  - playcheck: `3 of 3 plays identical, 3347 fingerprints, 34888 calls of C, 1 places where the game itself breaks an ASSUME`

- **menu8**, menu_text.c:63 `put_text_row`: `put_text_row, RTS, X | Y)` → `put_text_row, RTS, X)`
  - Y no longer named. ccheck compares only what is named; the plays (3 replays enter it) stayed identical. `tools/results.py menu --pushed` gives a note only: "put_text_row $80A417: pushed: Y (after $80A1A6)".
  - ccheck: `put_text_row: 1 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 1 routines; 3 runs, 0 broken; 6373 comparisons; 18 of 18 instructions run`
  - ccheck, whole file, more runs: `menu_text: 16 PASS, 11 FORCED, 2 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 29 routines; 6 runs, 0 broken; 202173 comparisons; 579 of 579 instructions run`
  - playcheck: `3 of 3 plays identical, 1215 fingerprints, 51053 calls of C, 0 places where the game itself breaks an ASSUME`

- **sound4**, screens.c:588 `queen_frame`: `if (new_text && BreakTime < 2) send_text(` → `if (new_text && BreakTime <= 2) send_text`
  - the state never made: the two versions differ only when the clock of the breaking wall ($15E8) is exactly 2 in a frame that also has a new text. In the C the value 1 is set together with a text, and the wall's lamps count from $100 on, so the game probably never has 2 there. The invented calls would need both at once. The routine FAILs without the fault, too (30 differences, the known ones of queen_frame), so its line looks the same with and without the fault. Needed: a call with $15E8 = 2 and the bit for a new text set together.
  - ccheck: `queen_frame: 0 PASS, 0 FORCED, 0 THIN, 0 WEAK, 1 FAIL, 0 NODATA of 1 routines; 3 runs, 0 broken; 38951 comparisons; 50 of 63 instructions run`
  - ccheck, whole file, more runs: `screens: 3 PASS, 3 FORCED, 6 THIN, 0 WEAK, 2 FAIL, 0 NODATA of 14 routines; 2 runs, 0 broken; 32701 comparisons; 724 of 775 instructions run`
  - playcheck: `3 of 3 plays identical, 2890 fingerprints, 74077 calls of C, 0 places where the game itself breaks an ASSUME`, more runs: `2 of 2 plays identical, 2658 fingerprints, 54303 calls of C, 0 places where the game itself breaks an ASSUME`

- **items1**, items_collect.c:44 `approach_screen_point` (found by playcheck only): `ch_screen_point, RTL, X | Y | N | Z)` → `ch_screen_point, RTL, X | Y | Z)`
  - N no longer named. ccheck compares only what is named. playcheck found it in one play only (attract, logic frame 8360), not in the seven others; `tools/results.py items` sees it at once: "FAIL c/items_collect.c approach_screen_point $BBD68C: read: N (after $B8ECB3 and 3 more)".
  - ccheck: `approach_screen_point: 1 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 1 routines; 3 runs, 0 broken; 11626 comparisons; 18 of 18 instructions run`
  - ccheck, whole file, more runs: `items_collect: 10 PASS, 1 FORCED, 7 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 18 routines; 6 runs, 0 broken; 172050 comparisons; 852 of 881 instructions run`
  - playcheck: `3 of 3 plays identical, 1643 fingerprints, 9053 calls of C, 0 places where the game itself breaks an ASSUME`, more runs: `4 of 5 plays identical, 3259 fingerprints, 29634 calls of C, 0 places where the game itself breaks an ASSUME`

## What the checks do not see
**By construction (for the board: the sisters use the same checkers):**
1. A result left out of the NATIVE line. ccheck compares only the results that are named, so it can never see this (8 plants, 0 found). NATIVE_POISON spoils registers only when the original's code calls the C; when the callers are C, too, nothing
   is spoiled, and the more code is C the blinder this gets (1 of 8 found). `tools/results.py <area> --pushed` reported 7 of the 8 (4 as FAIL, 3 only as a note), so it must be run on each change of a NATIVE line; it is the only check for this.
2. A real difference in a routine that already FAILs with invented values. ccheck gives one verdict and one number for real and invented calls together (native.c, complain() knows which it is, the count does not), so a new fault in
   queen_frame, make_area_0 or flyer looks like the known FAIL. Wanted: two numbers. Until then: `--fuzz 0 --force 0` beside each run that has known FAILs.
3. playcheck compares memory each 10th frame. What only reaches the sound CPU (sound1, menu7) and the order of writes to the hardware (scene4) is not in its fingerprint. ccheck found all three.
4. A forgotten write passes playcheck when the right value stands there already (world2, world3, world7, items6: all found by ccheck because it puts junk there). An area that relies on plays alone would miss these.

**By missing states:** a limit that only one value of one variable tells apart (kongs3, sound4), in states no play has.

**Found by luck:** world4, world5, things1 and enemies4 were found by 1 difference each, among 28931 to 37872, 509 and 17399 invented calls that changed something. Another seed may miss them; repeating them is owed.

**Seen on the way, without any fault planted** (invented calls only; not looked into): `flyer` $B697CC 1 difference (levels 46, 115, 114; state A), `make_area_0` $B4BD4F 28 (replays too, tom, tov; state B), `show_direction` $BECF8F 49 and `cannon` $BEC8E0 37
(state A), `shop_first_ware` $B49167 30 (state A), `logic_waterfall_boss` 91, `logic_reef_boss` 1, `lab_run_machines_2` 44, `lab_choose_next` 1, `snowman_boss` 1, `cabin_frame` 9, `find_new_place` 1, `file_menu` 61, `name_entry` $80AB38 2 (state A). `queen_frame` 30 is known (build/ROSTER.txt, 01:10 and later).

`enemies6` is no fault: the frame's number times 24 plus $1A0 is always a multiple of 8, so the masks $1FE and $1FC give the same. It is left out of all counts.

## All plants
### engine
| plant | kind | where, routine | fault | entered in n of 410 runs | ccheck --fuzz 60 | playcheck | state |
|---|---|---|---|---|---|---|---|
| engine1 | const | engine_programs_b.c:78 slope_push_of_level | `StartLevel == 0x0042 ?` → `StartLevel == 0x0043 ?` | 252 | only invented: 13 differences in 34942 comparisons | no | A |
| engine2 | forgotten | engine_spawn.c:450 remove_other_object | left out: `CurObject = running;` | 19 | **real calls** | yes | A |
| engine3 | const | engine.c:212 give_palette_back | `(OBJ_VISIBLE(object) & 0x800F) == 0x8002)` → `(OBJ_VISIBLE(object) & 0x8007) == 0x8002)` | 398 | **real calls** | yes | A |
| engine4 | NATIVE-drop | engine_anim.c:447 animate_keep_state | `animate_keep_state, RTL, A \| X \| Y \| C)` → `animate_keep_state, RTL, X \| Y \| C)` | 224 | **no** | no | A |
| engine5 | ASSUME | engine_level.c:181 spawn_from_level | `square < 2 * 192` → `square < 2 * 48` | 285 | **real calls** (whole file, more runs) | yes (ASSUME) | A |
| engine6 | const | engine_contact.c:206 shooter_carries | `(u16)(s8)W8(o + 0x59) - 3;` → `(u16)(s8)W8(o + 0x59) - 2;` | 5 | **real calls** | yes | A |
| engine7 | index | engine_boxes.c:389 found_is_kongs_second_box | `ngs_box(FOUND_BOX, KONG_BOX + 8); }` → `ngs_box(FOUND_BOX, KONG_BOX + 4); }` | 0 | only invented: 27 differences in 952 comparisons | no | A |
| engine8 | loop | engine_run.c:190 workshop_frame | `for (int i = 0; i < 4; i++) HeldOn` → `for (int i = 0; i < 3; i++) HeldOn` | 51 | **real calls** (whole file, more runs) | no | A |

### kongs
| plant | kind | where, routine | fault | entered in n of 410 runs | ccheck --fuzz 60 | playcheck | state |
|---|---|---|---|---|---|---|---|
| kongs1 | const | kong_rocket.c:198 rocket_lands_itself | `OBJ_YSPEED(k) += 0x10 + 1;` → `OBJ_YSPEED(k) += 0x10;` | 0 | only invented: 6 differences in 9869 comparisons | no | A |
| kongs2 | const | kong.c:168 approach_goal | `(LevelFlags & 0x0020) rate += 8;` → `(LevelFlags & 0x0020) rate += 6;` | 251 | only invented: 142 differences in 24140 comparisons | yes | A |
| kongs3 | flip | kong_team.c:475 state_fly_to_leaver | `LevelNumber < 0x25) after_b` → `LevelNumber <= 0x25) after_` | 0 | **no** | no | A |
| kongs4 | loop | kong_requests.c:260 exchange_with_mount | `field <= 0x16; field` → `field < 0x16; field +` | 3 | **real calls** | yes | A |
| kongs5 | forgotten | kong_requests.c:196 leave_through | left out: `stop(k);` | 0 | only invented: 344 differences in 93585 comparisons (whole file, more runs) | no | A |
| kongs6 | swap | kong_start.c:91 start_kongs | order of `mount_animation(0); mount_animal();` turned round | 13 | only invented: 258 differences in 32000 comparisons (whole file, more runs) | no | A |
| kongs7 | NATIVE-drop | kong_grab.c:210 hands_full | `hands_full, RTS, X \| C)` → `hands_full, RTS, X)` | 235 | **no** | no | A |
| kongs8 | swap | kong_states.c:175 state_roll | order of `read_buttons(0x04); face_goal();` turned round | 193 | only invented: 42 differences in 19571 comparisons | no | A |

### enemies
| plant | kind | where, routine | fault | entered in n of 410 runs | ccheck --fuzz 60 | playcheck | state |
|---|---|---|---|---|---|---|---|
| enemies1 | const | enemies_walkers.c:552 roller | `(u16)(CameraX + 0x140) >= OBJ_X(o)` → `(u16)(CameraX + 0x141) >= OBJ_X(o)` | 8 | **real calls** | no | A |
| enemies2 | loop | enemies_boss.c:135 barrel_boss | `imX = 0; AimX < BOSS_PARTS * 2; AimX += 2) {` → `imX = 0; AimX < BOSS_PARTS * 2 - 2; AimX +=` | 7 | **real calls** | yes | A |
| enemies3 | swap | enemies_carried.c:358 burst_begins | order of `play_sound(0x64F); play_sound(0x750);` turned round | 8 | **real calls** | yes | A |
| enemies4 | forgotten | enemies_koin.c:55 koin_place | left out: `OBJ_5E(o) = NewObject; OBJ_5C` | 16 | only invented: 1 difference in 19057 comparisons | no | A |
| enemies5 | NATIVE-drop | enemies_shared.c:134 on_screen | `on_screen, RTL, X \| Y \| C)` → `on_screen, RTL, X \| C)` | 4 | **no** | no | A |
| enemies6 | index | enemies_hopper.c:39 flyer | `rameCount * 24 + 0x1A0) & 0x1FE` → `rameCount * 24 + 0x1A0) & 0x1FC` | 4 | (no fault: equal for all values) | - | A |
| enemies7 | flip | enemies_movers.c:298 wide_turns_down | `if (goes_away_from(o, y) && !minus(OBJ_` → `if (goes_away_from(o, y) \|\| !minus(OBJ_` | 7 | only invented: 38 differences in 21695 comparisons | no | A |
| enemies8 | index | enemies_fighters.c:390 cargo | `rom16(LOADS + 4 + row)` → `rom16(LOADS + 2 + row)` | 20 | only invented: 1526 differences in 26513 comparisons | no | A |

### things
| plant | kind | where, routine | fault | entered in n of 410 runs | ccheck --fuzz 60 | playcheck | state |
|---|---|---|---|---|---|---|---|
| things1 | const | things_sea.c:484 sea_waits_below | `BJ_Y(held(ActiveKong)) >= 0x3A5)` → `BJ_Y(held(ActiveKong)) >= 0x3A6)` | 1 | only invented: 1 difference in 97879 comparisons (whole file, more runs) | no | A |
| things2 | ASSUME | things_snowman.c:287 snowman_throws_row | `1 \|\| HitsLeft == 3` → `1` | 1 | **real calls** | yes (ASSUME) | A |
| things3 | forgotten | things_ac.c:21 queue_turning_colors | left out: `W16(at + 2) = W16(0x04F3);` | 3 | **real calls** | yes | A |
| things4 | loop | things_map.c:830 find_place_below | `for (Tmp1A = 1; Tmp1A < 0x15; Tmp1A++)` → `for (Tmp1A = 1; Tmp1A < 0x14; Tmp1A++)` | 0 | only invented: 3025 differences in 47985 comparisons | no | A |
| things5 | const | things_spider.c:91 kong_on_ledge | `_inside(ActiveKong, 0x1CE, 0x1F0,` → `_inside(ActiveKong, 0x1CE, 0x1EF,` | 3 | **real calls** | yes | A |
| things6 | flip | things_lab.c:623 lab_run_gun | `while (GunTo >= b5w(r))` → `while (GunTo > b5w(r))` | 2 | only invented: 6 differences in 42669 comparisons | no | A |
| things7 | NATIVE-drop | things_ride.c:434 ride_height_of_wall | `ride_height_of_wall, RTS, A \| X)` → `ride_height_of_wall, RTS, X)` | 3 | **no** | no | A |
| things8 | swap | things_lab.c:978 lab_choose_next | order of `end_smoking(); set_animation(0x2B6);` turned round | 3 | **no** | no | B |

### world
| plant | kind | where, routine | fault | entered in n of 410 runs | ccheck --fuzz 60 | playcheck | state |
|---|---|---|---|---|---|---|---|
| world1 | flip | world_bananas.c:235 find_first_group | `< GROUP_Y(g) && GROUP_Y(up) >= top) FirstGr` → `< GROUP_Y(g) && GROUP_Y(up) > top) FirstGro` | 281 | only invented: 30 differences in 55585 comparisons | no | A |
| world2 | forgotten | world_load.c:139 load_particle_tiles | left out: `W16(0x18AB) = 0; take_slot` | 5 | **real calls** | no | A |
| world3 | loop | world_things.c:118 sort_things | `for (int i = 0; i < 192; i++) SQUARE` → `for (int i = 0; i < 191; i++) SQUARE` | 20 | **real calls** | no | A |
| world4 | const | world_ground.c:324 ground_at_point | `(u16)(map_y + 0x10) < bottom;` → `(u16)(map_y + 0x11) < bottom;` | 277 | only invented: 1 difference in 69552 comparisons | no | A |
| world5 | forgotten | world_ground.c:338 ground_at_point | left out: `g.c = 1; if` | 277 | only invented: 1 difference in 110596 comparisons | no | A |
| world6 | NATIVE-drop | world_camera.c:668 shake_sideways | `shake_sideways, RTL, X \| Y)` → `shake_sideways, RTL, X)` | 1 | **no** | no | A |
| world7 | forgotten | world_leave.c:132 leave_by_reason | left out: `FoundLetters = 0` | 9 | **real calls** | no | A |
| world8 | loop | world_status.c:167 draw_store | `for (int i = 0; i < 3; i++) SPRITE` → `for (int i = 0; i < 2; i++) SPRITE` | 350 | only invented: 134 differences in 51363 comparisons | yes | B |

### scene
| plant | kind | where, routine | fault | entered in n of 410 runs | ccheck --fuzz 60 | playcheck | state |
|---|---|---|---|---|---|---|---|
| scene1 | const | scene_boss.c:116 draw_reef_boss | `W16(0xA2DC + set) = 0x36 - height + S` → `W16(0xA2DC + set) = 0x37 - height + S` | 3 | **real calls** | yes | A |
| scene2 | loop | scene_water.c:276 logic_waterfall_boss | `for (u16 i = 0; i < 0x01C0; i += 2) W1` → `for (u16 i = 0; i < 0x01BE; i += 2) W1` | 2 | **real calls** | yes | A |
| scene3 | flip | map_areas.c:153 make_marks | `if (W16(0x3A) & 1) make_mark(r` → `if (W16(0x3A) & 3) make_mark(r` | 92 | **real calls** | yes | A |
| scene4 | swap | map_modes.c:56 load_map | order of `load_tiles(rom16(B4(AreaRecord))); load_registers(rom16(B4(AreaRecord + 2)));` turned round | 401 | **real calls** | no | A |
| scene5 | forgotten | map_screens.c:203 draw_new_boat | left out: `BoatFlags \|= 0x0100; play_sound` | 6 | **real calls** | yes | A |
| scene6 | const | map_steps.c:144 shop_first_ware | `answer(bought ? 0x18 : 0x34);` → `answer(bought ? 0x18 : 0x35);` | 10 | **real calls** | yes | A |
| scene7 | NATIVE-drop | map_walk.c:473 find_new_place | `xB4B970, find_new_place, RTS, X)` → `xB4B970, find_new_place, RTS, 0)` | 16 | **no** | no | A |
| scene8 | ASSUME | map_areas.c:231 make_area_0 | `ASSUME(WholeMapPart < 4);` → `ASSUME(WholeMapPart < 1);` | 156 | **no** | yes (ASSUME) | B |

### menu
| plant | kind | where, routine | fault | entered in n of 410 runs | ccheck --fuzz 60 | playcheck | state |
|---|---|---|---|---|---|---|---|
| menu1 | loop | menu_misc.c:229 clear_text_rows | `for (int i = 0; i < 0x20; i++) { W16` → `for (int i = 0; i < 0x1F; i++) { W16` | 98 | **real calls** | yes | A |
| menu2 | const | menu_file.c:387 panel_words | `TextAttr = 0x2400;` → `TextAttr = 0x2000;` | 393 | **real calls** | yes | A |
| menu3 | swap | menu_save.c:170 swap_players | order of `store_player(); PlayersTurn ^= 1;` turned round | 8 | **real calls** | yes | A |
| menu4 | flip | menu_screens.c:292 calm_lines | `v == 0xFFFF ? 0 : v` → `v == 0xFFFE ? 0 : v` | 11 | **real calls** | yes | A |
| menu5 | const | menu_misc.c:127 line_next_tile | `LineTile(o) += 0x10;` → `LineTile(o) += 0x20;` | 22 | **real calls** | yes | A |
| menu6 | flip | menu_file_obj.c:425 name_buttons | `if (letter >= NameLimit) l` → `if (letter > NameLimit) le` | 397 | only invented: 11 differences (2 without the fault) in 24766 comparisons | no | A |
| menu7 | index | menu_screens.c:668 cast_is_over | `80B35B + ((count & 0x0030) >> 3)` → `80B35B + ((count & 0x0030) >> 4)` | 4 | **real calls** | no | A |
| menu8 | NATIVE-drop | menu_text.c:63 put_text_row | `put_text_row, RTS, X \| Y)` → `put_text_row, RTS, X)` | 3 | **no** | no | B |

### sound
| plant | kind | where, routine | fault | entered in n of 410 runs | ccheck --fuzz 60 | playcheck | state |
|---|---|---|---|---|---|---|---|
| sound1 | swap | sound.c:254 load_song | order of `upload_song_data(); upload_song_effects();` turned round | 0 | **real calls** | no | A |
| sound2 | loop | boot.c:485 setup_flash_screen | `for (int i = 0; i < 12; i++) {` → `for (int i = 0; i < 11; i++) {` | 4 | **real calls** | yes | A |
| sound3 | loop | sound_intro.c:454 pick_demos | `for (int i = 3; i >= 0; i--) {` → `for (int i = 3; i > 0; i--) {` | 410 | **real calls** | yes | A |
| sound4 | flip | screens.c:588 queen_frame | `if (new_text && BreakTime < 2) send_text(` → `if (new_text && BreakTime <= 2) send_text` | 5 | **no** | no | A |
| sound5 | const | sound_title.c:147 first_rider | `ride_or_fly(1, 0x0900, 12);` → `ride_or_fly(1, 0x0901, 12);` | 410 | **real calls** | yes | A |
| sound6 | flip | sound_window.c:47 window_circle | `if (error < 0) error += 2` → `if (error <= 0) error +=` | 15 | **real calls** | yes | A |
| sound7 | NATIVE-value | sound.c:55 send_to_apu_far | `{ send_to_apu(cpu.a); cpu.c = 1; }` → `{ send_to_apu(cpu.a); cpu.c = 0; }` | 110 | **real calls** | no | A |

### items
| plant | kind | where, routine | fault | entered in n of 410 runs | ccheck --fuzz 60 | playcheck | state |
|---|---|---|---|---|---|---|---|
| items1 | NATIVE-drop | items_collect.c:44 approach_screen_point | `ch_screen_point, RTL, X \| Y \| N \| Z)` → `ch_screen_point, RTL, X \| Y \| Z)` | 34 | **no** | yes | A |
| items2 | forgotten | items_fall.c:372 kong_platform | left out: `W16(x + 0x68) = 0x000F;` | 25 | **real calls** | yes | A |
| items3 | flip | items_gauge.c:90 gauge_barrel | `if (OtherObject != OtherKong)` → `if (OtherObject == OtherKong)` | 1 | **real calls** | yes | A |
| items4 | NATIVE-value | items_goal.c:199 mix_palettes_of_map | `0xFFFF : 0xFFFE` → `0xFFFE : 0xFFFF` | 2 | **real calls** | no | A |
| items5 | const | items_cannon.c:63 show_direction | `((W16(o + 0x49) + 8) >> 3) & 0x0` → `((W16(o + 0x49) + 7) >> 3) & 0x0` | 62 | only invented: 367 differences (49 without the fault) in 34196 comparisons | yes | A |
| items6 | forgotten | items_makers.c:113 maker_of_four | left out: `THINGS(o, 3) = 0;` | 29 | **real calls** | no | A |
| items7 | ASSUME | items_sound.c:11 play_level_sound | `LEVEL_SOUND_COUNT` → `40` | 111 | **real calls** | yes (ASSUME) | A |

### anims
| plant | kind | where, routine | fault | entered in n of 410 runs | ccheck --fuzz 60 | playcheck | state |
|---|---|---|---|---|---|---|---|
| anims1 | const | anims_kong.c:24 asks_not_slow | `XSPEED(run_object())) >= 0x00C0;` → `XSPEED(run_object())) >= 0x00C1;` | 177 | **real calls** | yes | A |
| anims2 | flip | anims_animals.c:73 drink_on | `80) == 0x0480) && SprayPower < 7) return;` → `80) == 0x0480) && SprayPower <= 7) return;` | 0 | only invented: 16 differences in 397 comparisons | no | A |
| anims3 | forgotten | anims_scenes.c:60 tell_owner | left out: `OBJ_5C(OBJ_4C(o)) = o;` | 2 | **real calls** | yes | A |
| anims4 | index | anims_steps.c:35 enemy_step_2c | `p_2c, RTS, 0) { enemy_step(0x2C); }` → `p_2c, RTS, 0) { enemy_step(0x2D); }` | 8 | **real calls** | yes | A |
| anims5 | const | anims_hurt.c:76 tint_off | `OtherTint &= ~0x0003;` → `OtherTint &= ~0x0002;` | 2 | only invented: 149 differences in 502 comparisons | no | A |
| anims6 | const | anims_things.c:70 follow_unless_6 | `ollow_unless(script_object(), 6, 0x3FE4` → `ollow_unless(script_object(), 4, 0x3FE4` | 6 | **real calls** | yes | A |
| anims7 | index | anims_enemies.c:189 animate_by_angle | `om16(0xB9BD8B + (OBJ_60(o) >> 6 & 0xFFFE))` → `om16(0xB9BD8B + (OBJ_60(o) >> 7 & 0xFFFE))` | 182 | **real calls** | no | A |

## Owed (when the user allows long runs again)
Each line makes the area's missing plants on the C published at that moment and writes this document anew; about 1 to 2 minutes for each plant with two processes, longer with one (ACCEPT_JOBS=1 is the default).
- engine: `build/scratch/accept/owed.sh engine` (4 plants, 8 already made; missing: engine9 swap in engine.c, engine10 NATIVE-value in engine_away.c, engine11 flip in engine_programs_d.c, engine12 const in engine_ground.c)
- kongs: `build/scratch/accept/owed.sh kongs` (4 plants, 8 already made; missing: kongs9 ASSUME in kong_things.c, kongs10 index in kong_script.c, kongs11 const in kong_more_states.c, kongs12 flip in kong_buttons.c)
- enemies: `build/scratch/accept/owed.sh enemies` (4 plants, 7 already made; missing: enemies9 ASSUME in enemies_swarm.c, enemies10 forgotten in enemies_parts.c, enemies11 NATIVE-value in enemies_steps.c, enemies12 const in enemies_steps.c)
- things: `build/scratch/accept/owed.sh things` (4 plants, 8 already made; missing: things9 const in things_lib.c, things10 index in things_travel.c, things11 flip in things_sideshow.c, things12 swap in things_machine.c)
- world: `build/scratch/accept/owed.sh world` (4 plants, 8 already made; missing: world9 index in world_unpack.c, world10 swap in world_load.c, world11 flip in world_camera.c, world12 ASSUME in world_bananas.c)
- scene: `build/scratch/accept/owed.sh scene` (5 plants, 8 already made; missing: scene9 loop in scene_hdma.c, scene10 index in scene_logic.c, scene11 swap in scene_frames.c, scene12 forgotten in map_frames.c, scene13 const in scene_upload.c)
- menu: `build/scratch/accept/owed.sh menu` (4 plants, 8 already made; missing: menu9 forgotten in menu_file.c, menu10 ASSUME in menu_screens.c, menu11 swap in menu_file.c, menu12 forgotten in menu_text.c)
- sound: `build/scratch/accept/owed.sh sound` (4 plants, 7 already made; missing: sound8 forgotten in boot.c, sound9 flip in screens.c, sound10 ASSUME in sound.c, sound11 index in screens.c)
- items: `build/scratch/accept/owed.sh items` (5 plants, 7 already made; missing: items8 swap in items_collect.c, items9 flip in items_bonus.c, items10 index in items_collect.c, items11 loop in items_goal.c, items12 swap in items_barrels.c)
- anims: `build/scratch/accept/owed.sh anims` (5 plants, 7 already made; missing: anims8 swap in anims_carry.c, anims9 NATIVE-drop in anims_walk.c, anims10 ASSUME in anims_animals.c, anims11 loop in anims_animals.c, anims12 forgotten in anims_animals.c)
- extra: `build/scratch/accept/owed.sh extra` (kongs3 and things8 with a longer fuzz, scene8 with real calls alone and none left out, the four finds by 1 difference again)
- `NATIVE_EVERY=1` was used in none of these runs.
