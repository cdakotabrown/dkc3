# Things: $B58000-$B5FC78, $B2B000-$B2FBFF, $ACB000-$ACB29C
C: c/things*.c. The bosses (all but the one in area scene), Cranky's sideshow, the ride of the two Kongs, everything that moves on the map and in the screens inside places of it, and
the ones who fly at the end of the game. Every type is a state machine: the loop ([objects.md](objects.md)) enters it with Y = the object and X = +$38 * 2, and it ends with `jml [$04F5]`.

What a thing is called here was read from its code and from the level it stands in. Names of pictures are marked "probably" where nobody has looked at them.

## Files

| file | ROM | what |
|---|---|---|
| things_lib.c | $B5A150, $B5F0C0-$B5F357 | random numbers, distances, directions, prizes of a boss |
| things_sideshow.c | $B5804B-$B590FE | the sideshow, levels $4D and $4E |
| things_spider.c | $B59124-$B599D2 | boss of level $1E, the spider in the trees |
| things_snowman.c | $B59AC8-$B5A510 | boss of level $21, the snowman; types $108, $3C0, $3B8, $3E8, $048, $02C |
| things_sea.c | $B5A511-$B5BAA8 | boss of level $22, under water; types $1EC, $054, $058, $408, $40C, $410, $050 |
| things_machine.c | $B5BAA9-$B5D20F | the flying machine, level $20 and once more; types $204, $46C, $470, $494 |
| things_lab.c | $B5D210-$B5F0BF | the boss in the laboratory, level $23 and once more; type $118 |
| things_anim.c | $B5F358-$B5FC78 | the 47 routines that the animations of all these call |
| things_ride.c | $B2B122-$B2BF99 | types $220 the ride, $224 its dust, $228 the floating platform; levels 45, 64, 112, 113, 123 |
| things_map.c | $B2C08E-$B2D52C | types $304 a Kong on the map, $038 what he holds, $03C foam, $30C and $344 the vehicle |
| things_place.c | $B2D52D-$B2E079 | screens inside places: bears with their shelf, the birds' game, plain pictures |
| things_land.c | $B2E07B-$B2E9FF | what is carried, ways out, the clock of the race, rock, leap |
| things_travel.c | $B2EA00-$B2F322 | wheels, the one that carries the Kongs over the water, secrets; in levels the sight that hunts ($358) and lightning ($1D0) |
| things_scene.c | $B2F323-$B2FB1A | what rises from the lake, the player's own sight ($1D8), lamps, the end of the game |
| things_ac.c | $ACB000-$ACB29C | types $0C8, $4B8, $478 |

things.h and things_map.h hold the memory names and the calls to other areas.

## Memory
$1B60-$1C3F is scratch of the level and means something else for each boss: the names stand at the top of each file. All bosses share:

| address | name | meaning |
|---|---|---|
| $1B6B | BossObject | the boss |
| $1B75 | HitsLeft | what is left of him: chooses what he does, and most tables are read with it |
| $1B77, $1B79 | BossPictureX, Y | a boss is a background; this is where it lies |
| $1C33 | BossFlags | $10 he cannot be hurt now, or his helper is out; the others by boss |
| $1B95-$1B9B | BobAt, BobForce, BobLimit, Bob | he bobs (machine, laboratory): each time a quarter less |

## Bosses
**Spider.** HitsLeft; states 1-7 its ways (lists of 6-byte records), 8-11 hit and stunned, 12-14 the end. A barrel lies on the ledge at the right; a new one comes 60 frames after the old one
is gone. The eyes ($3A8) follow the Kong.

**Snowman.** States: 1 chooses a place, 2 jumps up, 3 waits, 4 throws one ball after the other, 5-7 goes below, 9 throws a row of balls, 11 is tired and can be hurt, 12-13 trembles and bursts,
14 gone. The Kong ($3C0) stands on the other side; up and down choose a high or low throw. What is thrown and when stands in scripts from $B5A3D1 on.

**Sea boss.** A mouth that opens (Opening 2-54 pixels). It is hurt when one of its own shots gets into it; the two companions ($408) turn the shots round. After they are gone it bites; it
goes on upside down for the second half.

**Machine.** A script of ten commands (`run_script`, $B5C6B9) moves it: 0 swing to a height, 1 rate of turning, 2 borders, 3 the next script, 4 to a place, 5 jets, 6 the part below... In the
first fight the parts below ($46C) and on top ($470) are jumped on; in the second a barrel is needed, and at the end its rider ($494) comes out.

**Laboratory.** `choose_next()` is the list of the stages, 9 in the first fight and 10 in the second. State 5 calls the routine in WhenReady ($1BC1); BringBarrel ($1BC7) holds the one that brings
the next barrel ($B5EAA7-$B5EB2B, reached only through it). States with a value in the high byte wait for the animation, whose last command exchanges the bytes.

### To beat them
The boss is the object at BossObject ($1B6B), his state its +$38, the hits HitsLeft ($1B75). The fights are scenarios (boss30 to boss36): a rule writes the hit into the game's memory instead of playing it, the program and Mesen2 then run on
identically to the end.

| level | hits at the beginning (set in state) | what counts as a hit | state after a hit | the end |
|---|---|---|---|---|
| 30 ($1E) spider | 4 (0) | the thrown barrel, from below (one that is above it is ignored) | 4, then 15 counts down; the last one goes to 11 | HitsLeft 1 and one hit: 11 thrown up, 12 falls (the prize), 13 bounces, 14 lies |
| 33 ($21) snowman | 6 (0) | the Kong's own ball, while BossFlags does not say that he cannot be hurt | 8, after 100 frames one less, then 6 | HitsLeft 1 and one hit: 12 trembles, 13 bursts, 14 gone; 15 and 16 leave the level |
| 34 ($22) sea boss | 5 (0) | a Kong's contact with result 2 with the open mouth ($B5A994), in the states 6, 16, 17, once both companions are gone; a companion goes when the steering shot meets it ($B5B582) | 4 shakes, 5 closes and counts down | the state after 5 comes from $B5BA9F: 7, 11, 15, 15 for 4 to 1 left, 18 for 0, then 19 |
| 32 ($20) machine | 6 (0) | a jump on the part below or on top | 5 or 7, count down when the part is back | HitsLeft 0: states 15, 16, 17 |
| 35 ($23) machine again | 2 ($22) | a barrel on the top part | 7 | HitsLeft 1: 20, 21, the rider ($494) comes out; after it the laboratory's boss with 9 hits |
| 35 laboratory | 9 | a barrel, also electric current or beam, by stage | 9, $13 or $1C | HitsLeft 0: state $20, then $3E, $46 to $49 |
| 36 ($24) laboratory again | 10 | the same | $2D, $2F or $33 | HitsLeft 0: states $4A, $42, $43, $4B, $4C |

Which level the laboratory's boss stands in: seen running in 36. In 35 the machine (type $204) starts, and its end makes spawn $18E, which is type $118; then HitsLeft is 9 and the machine's own object stays in its last state (31).

**Leaving the level** ($B5F0FB and the states that call it) ends in `jml $808003` and does not come back; in C that is world's leave_by_reason(), the last thing the state does.

## Sideshow
Three games, 46 bytes of numbers each from $B5FC85 on, with addresses of the routines for the numbers, for the score and for the end. Time runs in units of 50 steps. The opponent's chances are lowered for the one
who leads. `random_step` ($B5F2F6) is a copy of next_random() that takes the caller's carry flag as its lowest bit; so the carry is an argument of several C functions here.

## Map
A Kong ($304) has 28 states: 0 stands, 1 chooses a way, 4 walks, 7 paddles, 9 is in the vehicle, 12 follows, 17 leaps in, 18-27 scenes. The second one goes where the first one was:
$7EA258 holds 41 places, 6 bytes each (angle, X, Y). Angles have 1024 steps, 0 up, 256 right.
$B2C7BC holds for each area the places at the water's edge (12 bytes: left, upper, right, lower edge, angle, path). $7E82E8 holds the kind of each 8 x 8 block.

What is carried ($0E0): four places in the row, $0609-$060F; $0605 a bit for each thing; $0607 what was given away. A thing flies from the row to the bear's shelf; its place comes from $B2D861
(2 bytes for each of 14 bears).

The birds' game ($348 bird, $10C button, $1B4 tune): the tune is as long as $B2DFD4 says for the number of birds that were found, a byte 1, 2, 4 or 8 for each step at $7EA8DE. $1C71: bits 0-3 the buttons
pressed now, $20 a mistake, $50 done, $8000 no button shines.

The race's clock ($1C0): $0535 tenths, $0536 seconds, $0537 minutes, decimal digits; it stops at 9:59.

## In levels
The sight ($358) adds its distance to the Kong to its wanted speed, up to a limit, and halves the speed when it is nearer than 8 pixels; it shoots every +$5E frames, and for +$68 frames after that it does not steer. Lightning ($1D0)
strikes where the sight will be in a quarter of the Kong's speed; it ends at the highest thing it touches, at the ground or at the water, and a Kong in the water is hit wherever he swims.

## Types of the map and the screens, and who makes them

Made by a search: the spawn scripts at $FF218C that set the type (commands $FF and $F7), and the C and the lists in $B4 that name the spawn number. A number that is computed is not found ("caller not
found"). A file name is where the number stands; it may mean something else there. Names of routines with "map_" are supposed names.

| type | routine | C | spawn numbers | made by |
|---|---|---|---|---|
| $038 | $B2CAC4 | held_thing, things_map.c | $20A | things_lab.c, things_map.c |
| $03C | $B2CB37 | map_foam, things_map.c | $218 | things_map.c |
| $06C | $B2E556 | map_spark, things_land.c | $284 | menu_screens.c |
| $070 | $B2E9AC | map_block, things_land.c | $298 $29A $29C $29E $2A2 $2A4 | list $B4D03E, list $B4D030 |
| $074 | $B2E992 | map_falls_off, things_land.c | $2A8 $2AA $2AC $2AE $2B2 $2B4 $2B6 $2B8 | things_place.c: the burst $B2DE43 (type $360) makes all eight when `MapFlags` $1000 is set, which the bird that is won does ($B2DCB3, +$60 = $E0) |
| $084 | $B2E784 | map_rock, things_land.c | $2BC | list $B4D030 |
| $088 | $B2E802 | map_throws_kongs, things_land.c | $206 $2BE | list $B4D055, map_areas.c |
| $08C | $B2EAB3 | map_animated, things_travel.c | $2C0 | things_travel.c |
| $094 | $B2EACA | map_carrier, things_travel.c | $2C2 $2C4 $2C6 $2C8 | map_areas.c |
| $098 | $B2ECBA | map_shown_later, things_travel.c | $2D4 | list $B4D070 |
| $09C | $B2ED3D | map_scattered, things_travel.c | $2DA | map_areas.c |
| $0A0 | $B2EE22 | map_opens, things_travel.c | $2EC $2EE $2F0 $2F2 $2F4 $30E | list $B4D07E |
| $0A4 | $B2EE62 | map_shows_for_a_time, things_travel.c | $2FA $2FC | map_areas.c |
| $0A8 | $B2DBF3 | map_swelling, things_place.c | $2FE $300 $308 $30A | list $B4D05D, things_map.c |
| $0AC | $B2DBF3 | map_swelling, things_place.c |  | no spawn number holds it, probably never made |
| $0B0 | $B2DC27 | map_drawn_or_block, things_place.c | $2A6 $2E4 | list $B4D05D |
| $0B4 | $B2F3F2 | map_shown_with_three, things_scene.c | $2EA $310 $312 $314 | things_scene.c: what rises out of the lake ($B2F323, types $114, $35C) makes $2EA when it is up, at once if `MapFlags2` $0100 says it was up before; $310-$314 are the three that $0B4 makes itself |
| $0BC | $B2F64E | map_trembles, things_scene.c | $330 | things_scene.c |
| $0C0 | $B2F9B4 | end_carrier, things_scene.c | $374 $376 $378 $37A $37C | map_areas.c |
| $0C8 | $ACB000 | map_colors_go_round, things_ac.c | $1A8 $1AA | things_lab.c |
| $0CC | $B2FAA6 | map_looks_after_kong, things_scene.c | $37E $380 | caller not found |
| $0E0 | $B2E07B | map_carried, things_land.c | $25C $260 $270 | enemies_item.c, map_screens.c, menu_screens.c, things_land.c, things_place.c |
| $0F8 | $B2D60F | map_walker, things_place.c | $1EE | list $B4F90F, things_lab.c |
| $10C | $B2DE98 | map_button, things_place.c | $276 $278 $27A $27C | list $B4F938 |
| $114 | $B2F323 | map_rises, things_scene.c | $36A | things_scene.c |
| $120 | $B2F7BE | end_hanger, things_scene.c | $336 | world_load.c |
| $198 | $B2E638 | map_exit, things_land.c | $1FE $2E2 | map_areas.c |
| $1A0 | $B2FB18 | map_does_nothing, things_scene.c | $242 | caller not found |
| $1AC | $B2D9FD | map_writing, things_place.c | $254 | caller not found |
| $1B4 | $B2DF91 | map_tune, things_place.c | $27E | things_place.c |
| $1B8 | $B2E41A | map_secret_walk, things_land.c | $282 $2D2 $2D8 $316 | list $B4D070, list $B4D025 |
| $1BC | $B2E493 | map_small_thing, things_land.c | $234 | map_areas.c |
| $1C0 | $B2E5A8 | map_race_clock, things_land.c | $28A | world_load.c |
| $1C4 | $B2EA00 | map_wheels_fly, things_travel.c | $264 $352 | menu_screens.c, map_steps.c |
| $1C8 | $B2EC45 | map_lights, things_travel.c | $2CA $2CC $2CE $2D0 | map_areas.c |
| $1CC | $B2ECEB | map_waits_for_flag, things_travel.c | $2B0 | map_areas.c |
| $1D0 | $B2F0E0 | lightning, things_travel.c | $304 $31E | world_load.c |
| $1D4 | $B2D6FC | map_moving_thing, things_place.c | $30C $324 $326 | things_scene.c |
| $1D8 | $B2F44F | steered_sight, things_scene.c | $31C | world_load.c |
| $1DC | $B2F4F1 | map_light, things_scene.c | $320 | map_areas.c |
| $1E0 | $B2F582 | map_lamps, things_scene.c | $32C | caller not found |
| $220 | $B2B122 | ride, things_ride.c | $58 $7A | levels 64(4) 45(3) 112(1) 113(1) 123(1) |
| $224 | $B2BEE4 | ride_dust, things_ride.c | $38 $3A | caller not found |
| $228 | $B2BF52 | floating_platform, things_ride.c |  | levels 64(16) |
| $304 | $B2C08E | map_kong, things_map.c | $1F8 $1FA | kong_start.c |
| $308 | $B2D5EC | map_picture, things_place.c | $1F6 $20C $20E $21A $21C $21E $222 $232 ... | list $B4F90F, list $B4D065, list $B4D030, map_areas.c, map_walk.c, things_land.c, things_travel.c, menu_screens.c |
| $30C | $B2CC62 | vehicle, things_map.c | $200 $202 $204 $26A | things_lab.c |
| $310 | $B2BF9A | screen_kong, things_place.c | $1F2 $1F4 | kong_start.c, things_lab.c |
| $314 | $B2D5F3 | map_pair_of_pictures, things_place.c | $3E0 | caller not found |
| $318 | $B2D604 | map_moving_picture, things_place.c | $212 $33A $33C $368 $36C $36E $372 $3D0 ... | list $B4F91C, things_scene.c, kong_script.c |
| $31C | $B2D52D | map_jumper, things_place.c | $224 $226 $228 $22A $22C $22E | list $B4F924 |
| $320 | $B2D732 | map_bear, things_place.c | $220 | map_screens.c |
| $324 | $B2D87D | map_second_picture, things_place.c | $1FC | map_screens.c |
| $328 | $B2D8F4 | map_known_picture, things_place.c | $230 | list $B4D025 |
| $32C | $B2D8A6 | map_running_picture, things_place.c | $23E | map_screens.c |
| $334 | $B2D943 | map_wheels, things_place.c | $236 $24A | caller not found |
| $338 | $B2DB5D | map_with_companion, things_place.c | $248 | caller not found |
| $33C | $B2DC1E | map_stands_only, things_place.c | $26C $2D6 $306 $32E $338 $350 $364 $366 | list $B4F91C, list $B4D070, things_map.c, things_scene.c, things_place.c |
| $340 | $B2DBBA | map_drawn_twice, things_place.c | $25E | caller not found |
| $344 | $B2CFB8 | vehicle_second_part, things_map.c | $268 | things_map.c |
| $348 | $B2DC8E | map_bird, things_place.c | $272 $274 | map_screens.c |
| $34C | $B2D90A | map_flies_off, things_place.c | $240 $244 $246 | caller not found |
| $354 | $B2ED93 | map_swinging, things_travel.c | $2DC | list $B4D055 |
| $358 | $B2EE75 | hunting_sight, things_travel.c |  | levels 61(4) 127(1) |
| $35C | $B2F323 | map_rises, things_scene.c | $2E6 $2E8 | things_scene.c |
| $360 | $B2DE43 | map_burst, things_place.c | $2BA | map_screens.c |
| $364 | $B2F691 | end_machine, things_scene.c | $332 $33E $340 | world_load.c, things_scene.c |
| $368 | $B2F88E | end_flier, things_scene.c | $344 $346 $348 | things_scene.c |
| $36C | $B2E753 | map_fixed_tiles, things_land.c | $210 | list $B4D065, map_areas.c |
| $370 | $B2F9FE | end_with_parts, things_scene.c | $342 | map_areas.c |
| $478 | $ACB134 | boss_arm, things_ac.c | $16A $16C | things_machine.c |
| $4B8 | $ACB0A1 | falling_part, things_ac.c | $1CA | things_lab.c |
| $4D8 | $B2D703 | map_booth_keeper, things_place.c | $1F0 | list $B4F917 |

## Bugs of the original (kept)
- $B59B09: after an animation is set for the Kong, X is the snowman: the height is taken from the boss, not from the Kong.
- $B5B033 loads Y instead of X; $B5B374: the second box is compared with the object being run, not with the boss.
- $B5C78E adds the larger number. $B5CE02: hit by a barrel, the word at $12 decides to which side the Kong is thrown.
- $B58E88: the same digit is set to blink twice. $B58450: the doubling next to the middle is never left out for the player's side. $B58053 in level $4E: the variant with two tents takes addresses of routines from
  a place that holds code.
- $B5AB25 tests bit 7 instead of bit 15 of $38. $B5DF8E looks at "object 0" when there is no barrel. $B5E98A: the new palette's users are probably not counted.
- $B5FB29, $B5FBE8, $B5FC0F: `stz $4C,x` hits the wrong Kong, without effect.
- $B2BB62, $B2B6EE: whether somebody sits in the ride is read at X, which is a table index or the new dust. $B2B616: after the spray is removed X is not the ride any more.
- $B2D2C6 jumps into the end of its caller: +$58 is written twice. $B2CB78: the search for a free dot goes on below the list.
- $B2ECBA: the object is removed when it should appear at the beginning, and the rest works on what the removal leaves in Y.
- $B2BF9A (type $310, a Kong in a screen of the map): state 5 has no entry in the table $B2BFB8. It comes up when the player leaves the screen while the Kong leaps: $B48661 sets state 4, the landing ($B9EB3D) counts it up. The bytes behind the table (`ldx ActiveKong`) are taken as the address $B2F9AE, the middle of the `adc` at $B2F9AD; `ora ($00)`, `sta $0012,y`, `rts` run there, so X becomes the address of the Kong's data ORed with a word that $00 points to. Seen in the tour tov, no wrongly read table.
- $B2F51C runs on into the next state, which takes the object from Y; the palette routine $BBC821 has left $FFFE there. Once, the word at $5A is counted down instead of the object's +$5C.
- $B2E702 (type $198, a way out): it gives Y back as the object, but after the button Y is 1 (`ldy #1` for ScreenWait). In that frame $B2E695 and $B2E6AC move the flags of "object 1": the words at $23, $25, $5D, every 8th and 16th frame.
- $B2EF62: two subtractions take the carry flag the caller left: one pixel.
- $B2E3C6, $B2E19E (the row of carried things, $0609-$060F): neither search stops after the fourth place. With four things the first free place is the next word that is 0 behind the row, and its X is taken from the bytes behind the four of $B2E3E1, which are code. Seen in the tour talkb.
- $B2F420 (type $0B4, three more pictures): after the first state the rest takes the object from Y once more, but the three spawns (and the sound) have used Y: it is the place where the last
  spawn script ended, an address in bank $00 (mostly ROM). What stands there decides whether a sound is played in that frame; the writes go nowhere. The C reads and writes it as an address (shown_waits).
  Found by an invented call (2026-12-24, 21:40); no replay makes this type, so no real call has been compared.

## Never used
$B58857, $B58865, $B58873, $B5F159: nothing calls them. Probably left over: $B2BB44, $B2F760-$B2F762, $B2FB1B-$B2FBFF.

## Checked by
`tools/ccheck.py things_<file>` in the levels named above (a boss's level is also his file's), the map's files with the replays areasa-c, placesa-b, bearsa-e. The numbers are in docs/coverage.md
when it is made. FORCED and THIN mean: never met in play, only with invented values.

## Successor's round, 2026-12-24 from 21:20 (results: build/scratch/things/w_all.txt, planted faults p_all.txt, plays pl_final.txt and plr_final.txt)
Scenarios of this area in cfg/scenarios.json, all identical with Mesen2 (`tools/pclockstep.py --scenario <name>`):
- `th_throws` (level 35): the rider is hit only after a whole series of throws; the machine's states 23-26, $B5C09B with 4 real calls.
- `th_lake` (level 18, no button): the fliers' turns to the last one, $B2F962. Level 18 is the view of the lake at the end, the only level whose header asks for step 4 of $BB9B60
  (it makes $336 and $332). With 2500 frames end_flier has no real call, with 9000 or this scenario it has.
- `th_side` (level 77): the player's Kong is steered below its target and throws; Cranky wins all the same (outcome 1 = the opponent has won, 0 = the player, 2 = nobody).
- `th_sidewon`: the same with the opponent's wait ($1B81) held up, so the player wins; the random number is set so that the second of the seven last words of outcome 0 comes,
  with which Cranky runs through the player's tent ($B586C0: 103 real calls). The master's last wait is held up: on the way back to the map the original and the program
  both wait for ever in the sound upload $B28485 (probably the map's state, which a jump into the level by LEVEL does not set). Open.
Only game 0 is played by these; games 1 and 2 ($0549, chosen on the map) have no real call: is_over_1, is_over_2, score_game_1, score_game_2, begin_game_1/2 only with invented values.

Found with invented calls (--fuzz 60) and repaired in the C:
- $B2F420 (above, bugs). $B5C355: the barrel's X and "never away" are written whether the spawn made an object or not (AT_X).
- $B5FB29: the old Kong's X is taken before the new one is made (the same block in an invented state).
- $B5F13A/$B5F11F and $B5A711: the ASSUME moved to where the value is used (level number as index; no hit left).
- $B2DD30 (the bird): the height is limited at Y as the movement program left it; the C assumes that this is the object (plain play over the birds' screens is quiet about it).
- New in C: $B5824C, $B582D2, $B582DD, what a hit on a target counts (score_game_0 with 10 real calls compared; the two others only invented).
- Not done: tools/ccov.py -w for the edits of this round (the measured program was built before the last edits; its line numbers do not fit).
- $B597EC: the place in the spider's list of pictures is assumed to be in the ROM (an invented one below reads main memory, also the stack page, which the C and the original do not share).
- $B2E3C6, $B2E19E (found by enemies in the tour talkb, a real fault): the searches in the row of carried things have no end in the original; see the bugs.

Not counted as C by tools/progress.py although they are (the tool does not follow these jumps; the lines belong into cfg/computed_jumps.txt or cfg/jump_tables.txt, the lead's):
$B2B737-$B2B7A1 and $B2B7F5-$B2B812 (behind `pea $B736; jml [$1864]`), $B2C64C-$B2C68A (behind `pea $C64B; jmp ($001A)`), the snowman's $B59F74-$B59F9A, $B59FAF-$B59FE7,
$B59FFF-$B5A073, $B5A0B8-$B5A10F (tables by HitsLeft with empty entries: $B59CA3, $B59FA1, $B59FF1, $B5A0AA), $B58E40-$B58E57 and $B58354-$B5835D (routines of the games' table:
show_game, time_blinks_begin), $B5EEE2-$B5EF18 (choose_next_2 with 10 hits left, table $B5ED49). The jumps of the list $B58000 are in c/things_entries.c since 2026-12-25, the three `jsr; rtl` at $B5B3BC, $B5CC29, $B5F0F7 (doors $B58039, $B58045, $B58033) beside their routines.
$B58541, $B58544 and $B58685 (corrected 2026-12-25; "no code" was wrong): states 7, 8, 10, 14 / 6 / 5 of the sideshow's opponent (table $B5850F, whose first word is 0, so the tool did not follow it). All three
jump to $B581E3, which only runs the animation. They are C: the `default` of opponent() (c/things_sideshow.c). `tools/ccheck.py opponent --replays th_sidewon --fuzz 60`: PASS, 0 differences, the three ran in the comparison
($B58541 and $B58544 in calls of the game itself, $B58685 there only with invented values); state 5 without its animation, planted, is found.

## Second round, 2026-12-25 from 04:30 (results: build/scratch/things/w_all.txt, f_all.txt, c2_all.txt, c3_all.txt, pushsites.txt)

**The sideshow's music, and why a won game stood still.** Level 77 (kind 5) starts no music of its own: start_level_music ($BBA19F) has no call while it loads. It lives on
the song the booths loaded (`start_music(9)`, c/map_screens.c:679, $B28009 with A = 9) and only asks for its tunes with change_song_part ($B2800F): 1 when the countdown is over
($B58A8E), then by the outcome the word of table $B58B32: `$0902`, `$0903`, `$0900` = tune 2 won, 3 lost, 0 nobody (the low byte is the tune; $B58B13).
LEVEL jumps there from the map, whose song at that moment is `$25` (`$08` = `$0025`, seen with DUMP_AT). That song has one tune and no table of tunes: in the sound memory
`$1312` holds `$1300`, and the words behind it are its first channel's data (APU_DUMP=3250: `$021F`, `$3715`, `$2020`). Tune 1 and 3 then are harmless garbage, tune 2 (`$3715`)
sends the sound program astray, and the next `$FF` is never answered ($B28485). The game's way has `$08` = 9 in all of tkv, thf, talke, talkg, tkz (DUMP_AT 300 frames into each visit).
So a scenario must come through the booths: `th_tent0`, `th_tent1`, `th_tent2` do (TOUR `s2`, twelve taps of B, then th_sidewon's rule):
"OK 5513 logic frames identical" (game 0 won, back on the map at 3978), "OK 5512" (game 1 won, back at 3406), game 2 won at 5801.
Which game: who has played (`$0613` bit 15) gets the game of `$0613` & 3 through table $B48C41: 0 -> game 2, 1 -> game 1, 2 -> game 0; the first visit takes the line chosen (table $B48CB1).
Game 1 is lost by whoever throws and meets nothing, or lets his target go: the rule for it throws only standing below the target, one thing in the air at a time.

**$B597EC, the spider's cycle of pictures.** The ASSUME is now only "not the stack page, not the registers" (C and original do not share the stack page; reads of registers change the machine);
everything else is read through the bus as the original does. In the game the place stays inside the list $B5980F.

**$B2D6F8, state 8 of the walker ($B2D60F).** The C had it as state 0; the original also runs the movement ($B9E000) there. Found by one invented call of 19898 (replay talkd); repaired.

**The 36 notes of `tools/results.py things --pushed`** (build/scratch/things/pushsites.py follows each to the push and to the pull that takes the value back, then looks for a read):
X and Y are pushed inside the sound's queue ($B28125/$B28126, pulled at $B2814A/$B2814B; $B28156/$B28157 for the other entry), inside $BFF056 and $B8E22A, all of which give them
back, and nothing reads them afterwards before writing them. The flags are pushed by `php` at $B5946C, $B5CB80, $B5DCEC, $B5BDC5, $B5AB4B, $B5817C, $B5F199, $B6A651; after the `plp` only
flags that the NATIVE lines name are read (N after $B5BDDF, C after $B5DCF0). V is read by nothing. One "push" ($B5F2B9) is data. So none of the 36 asks for a change.

**Found by the measured runs and repaired (all in the C, the original is the reference):**
- $B5F348/$B5F350 (push_x, push_y) took X for an object. $B6CEFD calls push_y with what `$1B89` holds, and in the sideshow's game 1 that is 4: the original adds to `$0032` and writes
  `$0038` (th_tent1: 105 real calls failed the old ASSUME). Now the plain `dp,x` of the original, through the bus (an invented X may point at the cartridge). A bug of the original, kept.
- $ACB1F2 (sit_on_boss): the place in the list wrapped around 64 KiB for an invented picture and the old ASSUME let it pass; the original then reads bank $AD. Now `ASSUME(which < 11)`: the 11 pictures.
- Tried and taken back: `ASSUME($1B63 == 0 || is_object($1B63))` in ask_kong() (the Kong's answer writes into the vehicle through it, $B89318, $B89687). The game itself breaks it in level 113, seed 3
  ("the C: ASSUME ... is wrong", a real call of $B2B122): `$1B63` holds something else there at times. What, was not looked at.

**New scenarios** (all "identical" in tools/pclockstep.py): `th_tent0`, `th_tent1`, `th_tent2` (above); `th_bird` (screen 4, `$1C71` held at `$50` from video frame 2650: the bird is won,
the burst $B2DE43 makes the eight pieces: map_falls_off 394 real calls, 295 compared); `th_rises` (area 8 with `$05FD` = `$0080`: the light $1DC, then what rises $35C, then type $0B4:
map_shown_with_three 26328 real calls, 1529 compared; map_light 353; then `$05FD` = `$0100`, up before).

**Planted faults** (build/scratch/things/fault.sh, a copy of the file with one fault, --fuzz 60; f_all.txt): found in all nine: ac (map_colors_go_round 711 differences), place (map_bird 1651),
spider (spider_walks 162 and 16 more routines), sideshow (score_game_0 213), anim (call_from_animation 1175), scene (map_rises 5), map (vehicle 1), lab (lab_boss 910 and 71 more), ride (ride_speed_on_ground 38 and 3 more).
Thin: map's (the vehicle's edge at Y `$2F0`, one difference) and scene's (5).

**Lines never run** (`tools/ccov.py show build/things things -w -l`, kept in build/scratch/things/ccov_show.txt; the runs: all levels of the types with invented calls, 22 groups of replays with real calls only;
th_bird and th_rises came later and are not in it): 308 of 8483 lines, 175 of 1806 conditions went one way only. By file (lines; conditions): ac 4; 2 - anim 13; 5 - lab 16; 20 - land 43; 17 - lib 0 - machine 35; 17 -
map 22; 16 - place 6; 10 - ride 40; 20 - scene 13; 7 - sea 49; 11 - sideshow 31; 18 - snowman 17; 12 - spider 11; 9 - travel 8; 11.
The big pieces: land 464-492 and 518-537 (map_throws_kongs: the leap), ride 661-694 (comes_free), sea 865-880 (a shot that goes back), 996-1010 (the steered shot meets a companion), 791-800 (a companion is lost),
machine 398-413 (steps of the script), 722-729 (the rider's throw), sideshow 247-255 (the opponent's visit), map 856-872 (fly_and_land). Nothing was planted for them: open.

**Real calls** (build/scratch/things/real.txt, from the same runs without invented calls): routines never run for real, not even inside a caller:
ac falling_part, boss_gives_way; anim set_boss_flag, look_where_it_goes, something_at_hand, timer_up_2, count_down_to_state_0, blow_bubble, blow_bubble_2, clear_64, count_64; land map_spark (type $06C, made by menu_screens.c:578);
lib ask_kong_23, fall_and_end, divide_fixed; machine machine_only_follows, start_jets, machine_below_1 to 5; map map_kong_18 to 27 (the Kongs' scenes), find_place_below, vehicle_second_part, map_place_of_stern;
ride ride_height_of_wall, floating_platform; scene map_looks_after_kong, map_does_nothing; sea shot_falls, spawn_splash, turn_back_x, steering_shot_falls; sideshow spawn_opponent, cranky_walks_out, cranky_with_prize, cranky_state_10.
(spawn_opponent and set_up_game run while the level is made; the checker did not see them there, probably because it compares only from the level's first frame on.)

**Every routine that is not PASS at `--fuzz 60` on the published build** (build/scratch/things/thin.py: the verdict of w_<file>.txt, and what the runs with real calls only saw: `real n` = n real calls
compared directly, `inside a/b` = never called for itself in a comparison, but a of its b instructions ran inside a caller's, `never` = no replay runs it). THIN and FORCED with `real` are compared for
real and only their invented calls are few; `inside` ones are covered by their callers' comparisons; `never` ones rest on invented calls alone.
- **lib THIN**: set_collides_bit $B5F14A (inside 2/4; invented 1761, impossible 1060), clear_collides_bit $B5F152 (real 4; invented 1813, impossible 915), turn_x $B5F30C (real 2; invented 1762, impossible 1088), turn_y $B5F314 (inside 4/4; invented 1759, impossible 992)
- **lib FORCED**: ask_kong_23 $B5F0E0 (never; invented 1800, impossible 0), spawn_level_prize $B5F11F (real 2; invented 1768, impossible 300), fall_and_end $B5F172 (never; invented 1769, impossible 371), move_hidden_place $B5F183 (real 502; invented 1803, impossible 226), tmp_times $B5F1E4 (inside 9/9; invented 1751, impossible 0), divide_fixed $B5F31C (never; invented 1754, impossible 0), push_x $B5F348 (real 1920; invented 1784, impossible 0), push_y $B5F350 (real 2012; invented 1796, impossible 0)
- **lib WEAK**: sign_extend $B5F1B2 (real 4462; invented 8676, impossible 0)
- **ac THIN**: falling_part $ACB0A1 (never; invented 3880, impossible 2243)
- **ac FORCED**: boss_gives_way $ACB1C2 (never; invented 3876, impossible 70)
- **spider THIN**: spider_begins $B59149 (inside 61/117; invented 763, impossible 639), spider_goes_to_ledge $B591E0 (inside 8/22; invented 770, impossible 651), spider_watches_ledge $B59207 (inside 8/25; invented 763, impossible 645), stop_spider $B594A2 (real 1; invented 758, impossible 639), spider_waits $B5965F (inside 8/15; invented 759, impossible 631)
- **spider FORCED**: spider_spits_at_kong $B5934A (inside 49/145; invented 767, impossible 113), spawn_first_barrel $B594BA (inside 15/15; invented 778, impossible 0), spawn_next_barrel $B594C2 (inside 12/14; invented 784, impossible 0), begin_way $B598A7 (real 1; invented 764, impossible 138), go_to $B598C2 (inside 32/32; invented 794, impossible 72)
- **snowman THIN**: snowman_begins $B59B09 (inside 58/61; invented 1577, impossible 1264), second_kong_comes $B5A1D8 (real 31; invented 1578, impossible 1425), run_out $B5A2AE (inside 13/13; invented 1555, impossible 1305)
- **sea THIN**: sea_begins $B5A550 (inside 74/74; invented 1079, impossible 916), sea_bites_quickly $B5A8CA (inside 7/11; invented 1082, impossible 920), sea_rests $B5A92B (inside 5/20; invented 1064, impossible 894), shot_goes_back $B5B228 (inside 2/93; invented 1070, impossible 908), shot_thrown_away $B5B28D (inside 2/7; invented 1090, impossible 912), shot_falls $B5B29D (never; invented 1078, impossible 987), spawn_splash $B5B3C0 (never; invented 1071, impossible 621), turn_back_x $B5B425 (never; invented 1058, impossible 880), steering_shot_falls $B5B72F (never; invented 1061, impossible 870)
- **sea FORCED**: spawn_companions $B5A952 (inside 11/11; invented 1085, impossible 0)
- **sea WEAK**: eye_spread $B5ACBF (real 684; invented 7428, impossible 0), sea_eye_0 $B5AD0A (real 242; invented 3500, impossible 1388), sea_pupil_0 $B5ADFC (real 446; invented 4906, impossible 1962), by_hits $B5B99A (real 3; invented 1296, impossible 706), by_companions $B5B9A5 (real 89; invented 2484, impossible 820)
- **machine NODATA**: way_to_side $B5C0FA (real 1; invented 3068, impossible 2535)
- **machine THIN**: machine_only_follows $B5BB16 (never; invented 3046, impossible 2542), machine_begins $B5BB1C (inside 37/37; invented 3039, impossible 2526), machine_waits_for_jets $B5BBA1 (inside 213/326; invented 3045, impossible 2853), machine_waits $B5BBCD (inside 213/322; invented 3052, impossible 2660), machine_slows_down $B5BC0B (inside 213/339; invented 3062, impossible 2292), machine_swings_to_end $B5BC17 (inside 213/340; invented 3083, impossible 2017), machine_second_begins $B5BC8E (inside 55/78; invented 3041, impossible 2515), spawn_behind_exit $B5BF49 (inside 8/8; invented 3065, impossible 1853), machine_second_counter $B5BF83 (real 173; invented 3071, impossible 2559), machine_swings_up_then_jets $B5C002 (inside 6/15; invented 3044, impossible 2945), machine_starts_from_above $B5C01A (inside 6/27; invented 3044, impossible 2631), machine_falls_from_above $B5C03F (inside 6/12; invented 3038, impossible 2539), start_jets $B5C661 (never; invented 3062, impossible 2299), machine_below_1 $B5C813 (never; invented 3054, impossible 2635), machine_below_2 $B5C820 (never; invented 3081, impossible 2629), machine_below_3 $B5C84D (never; invented 3060, impossible 2564), machine_below_4 $B5C85B (never; invented 3042, impossible 2610), machine_below_5 $B5C882 (never; invented 3060, impossible 2633), throw_up $B5CC42 (inside 4/13; invented 3030, impossible 2804), machine_top_9 $B5CDBF (real 1; invented 3059, impossible 2582)
- **machine FORCED**: machine_starts $B5BB39 (inside 25/25; invented 3049, impossible 338), machine_jets_run $B5BC2F (inside 213/331; invented 3106, impossible 730), machine_second_starts $B5BD21 (inside 21/21; invented 3053, impossible 312), machine_rider_starts $B5BDC0 (inside 67/109; invented 3095, impossible 508), spawn_exit $B5BF3E (inside 4/4; invented 3035, impossible 97), machine_state_39 $B5C049 (inside 6/7; invented 3068, impossible 422), push_little $B5C0ED (inside 5/5; invented 3024, impossible 0), spawn_other_kind $B5C3A7 (inside 9/11; invented 3063, impossible 19), spawn_parts $B5C60A (inside 33/33; invented 3032, impossible 220), spawn_top $B5C640 (inside 13/13; invented 3080, impossible 144)
- **machine WEAK**: machine_is_gone $B5BC8B (real 435; invented 6717, impossible 195), machine_second_is_gone $B5BF3B (real 952; invented 9512, impossible 0), from_kong $B5C4C2 (inside 5/5; invented 3460, impossible 2660), stage_below $B5CE8E (real 30; invented 3714, impossible 1238), stage $B5CE93 (real 214; invented 3852, impossible 1416)
- **lab FAIL**: lab_state_31 $B5D952 (real 42; invented 3709, impossible 2041)
- **lab NODATA**: lab_gun_columns_belt $B5EA73 (inside 9/9; invented 2718, impossible 2718), lab_columns_start $B5EA8C (inside 3/3; invented 2714, impossible 2714)
- **lab THIN**: lab_state_0e $B5D4B1 (inside 25/49; invented 2743, impossible 2631), lab_state_0f $B5D4D8 (inside 25/34; invented 2758, impossible 2430), lab_state_10 $B5D4F0 (inside 25/34; invented 2767, impossible 2309), lab_state_11 $B5D507 (inside 25/34; invented 2741, impossible 2318), lab_state_19 $B5D5F0 (inside 25/37; invented 2763, impossible 2472), lab_state_1b $B5D62C (inside 25/41; invented 2714, impossible 2483), lab_state_24 $B5D793 (inside 51/53; invented 2740, impossible 2425), lab_state_28 $B5D86D (inside 33/39; invented 2765, impossible 2390), lab_go_to_middle $B5DCCE (inside 11/11; invented 2738, impossible 2213), lab_begin_swooping $B5DCE9 (real 1; invented 2730, impossible 2320), lab_set_course_of_stage $B5DE08 (inside 12/12; invented 2766, impossible 2307), lab_beam_starts $B5EA93 (real 1; invented 2712, impossible 2658), lab_head_for_middle $B5EEBA (real 1; invented 2753, impossible 2248), lab_go_before $B5F020 (real 1; invented 2729, impossible 2340)
- **lab FORCED**: lab_state_02 $B5D316 (inside 26/26; invented 2786, impossible 614), lab_set_barrel_wait $B5E40B (inside 10/10; invented 2718, impossible 581), lab_machines_begin $B5E9C1 (inside 20/20; invented 2729, impossible 0), lab_machines_change_2 $B5E9F5 (inside 10/10; invented 2718, impossible 745), lab_machines_change_3 $B5EA0F (inside 17/17; invented 2710, impossible 1157), lab_machines_change_4 $B5EA3B (inside 14/14; invented 2718, impossible 914), lab_gun_and_columns $B5EA60 (inside 7/7; invented 2708, impossible 0), lab_drop_barrel_at_side $B5EB93 (inside 19/19; invented 2748, impossible 128), lab_drop_barrel_in_middle $B5EBC2 (inside 15/15; invented 2753, impossible 121)
- **lab WEAK**: lab_stage $B5EBDD (real 271; invented 5668, impossible 922), lab_stage_gun $B5F040 (real 131; invented 4113, impossible 1210), lab_stage_belt $B5F0A6 (real 6; invented 3189, impossible 765), lab_stage_beam $B5F0C6 (real 4; invented 2951, impossible 684)
- **sideshow THIN**: opponent_leaves $B586AF (inside 2/7; invented 3186, impossible 2721), cranky_walks_out $B58881 (never; invented 3150, impossible 3105), cranky_state_8 $B588F0 (inside 6/6; invented 3135, impossible 3101), cranky_with_prize $B588FE (never; invented 3172, impossible 3130), cranky_state_7 $B5891C (inside 6/6; invented 3132, impossible 3097), cranky_state_10 $B5892A (never; invented 3143, impossible 3111)
- **sideshow FORCED**: spawn_opponent $B5817C (never; invented 3214, impossible 64), set_up_game $B58CEB (inside 46/46; invented 3198, impossible 1194), begin_game_0 $B58D6D (inside 27/27; invented 3214, impossible 34), begin_game_1 $B58DE4 (inside 4/4; invented 3198, impossible 0), begin_game_2 $B58E0F (inside 4/4; invented 3222, impossible 0), spawn_time $B58E19 (inside 6/6; invented 3241, impossible 0)
- **sideshow WEAK**: sideshow_type_4cc $B582E8 (real 1611; invented 15939, impossible 0), sideshow_type_010 $B582EB (real 1980; invented 18189, impossible 0), sideshow_type_4c8 $B584F6 (real 4752; invented 28128, impossible 0), target_not_worth_it $B58688 (real 708; invented 6715, impossible 808), is_over_0 $B58C76 (real 504; invented 9469, impossible 0), is_over_1 $B58C9D (real 15; invented 3952, impossible 207), is_over_2 $B58CB9 (real 1469; invented 10267, impossible 0), button_ends_it $B590EA (real 623; invented 13310, impossible 0)
- **anim NODATA**: machines_off $B5FC59 (real 2; invented 5245, impossible 2951)
- **anim THIN**: look_where_it_goes $B5F65E (never; invented 5269, impossible 4580), start_at_mouth $B5F7F9 (inside 19/19; invented 5305, impossible 4447), other_kong_throws $B5FB29 (inside 49/52; invented 5284, impossible 4537), sound_after_landing_1 $B5FBC9 (real 3; invented 5340, impossible 4268), sound_after_landing_2 $B5FBDA (real 13; invented 5377, impossible 4223), count_down_to_state_0 $B5FBE0 (never; invented 5241, impossible 4432), blow_bubble $B5FBE8 (never; invented 5348, impossible 4485), blow_bubble_2 $B5FC0F (never; invented 5347, impossible 4373), random_speed $B5FC3A (real 324; invented 5283, impossible 4484), clear_64 $B5FC49 (never; invented 5254, impossible 4442), count_64 $B5FC4D (never; invented 5249, impossible 4345), next_state $B5FC51 (inside 4/4; invented 5232, impossible 4370)
- **anim FORCED**: set_boss_flag $B5F3BD (never; invented 5254, impossible 0), something_at_hand $B5F6FF (never; invented 5325, impossible 884), timer_up_2 $B5FA89 (never; invented 5245, impossible 0), remove_two $B5FC25 (real 10; invented 5356, impossible 435)
- **land THIN**: map_spark $B2E556 (never; invented 2110, impossible 1714)
- **land WEAK**: map_first_free_place $B2E3C6 (real 22; invented 2223, impossible 215)
- **travel THIN**: map_wheels_fly $B2EA00 (real 135; invented 1445, impossible 938), map_animated $B2EAB3 (real 1842; invented 1474, impossible 1198), map_lights $B2EC45 (real 269; invented 1458, impossible 712), map_scattered $B2ED3D (real 73; invented 1455, impossible 1006)
- **scene NODATA**: map_does_nothing $B2FB18 (never; invented 4878, impossible 0)
- **scene THIN**: end_with_parts $B2F9FE (real 330; invented 4897, impossible 3785), map_looks_after_kong $B2FAA6 (never; invented 4945, impossible 3090)
- **place THIN**: map_pair_of_pictures $B2D5F3 (real 554; invented 3784, impossible 2734), map_flies_off $B2D90A (real 438; invented 3733, impossible 2858), map_wheels $B2D943 (real 3407; invented 3712, impossible 2587), map_swelling $B2DBF3 (real 1152; invented 3717, impossible 3070), map_drawn_or_block $B2DC27 (real 1486; invented 3763, impossible 2676), map_drawn_often $B2DC2E (real 927; invented 3729, impossible 3161)
- **place FORCED**: map_clear_writing $B2DAF7 (real 4; invented 3700, impossible 0)
- **place WEAK**: map_stands_only $B2DC1E (real 18740; invented 23571, impossible 0)
- **map NODATA**: map_kong_24 $B2C18F (never; invented 1566, impossible 1425)
- **map THIN**: map_kong_25 $B2C0E6 (never; invented 1623, impossible 1392), map_kong_27 $B2C11F (never; invented 1620, impossible 1340), map_kong_26 $B2C13B (never; invented 1620, impossible 1391), map_kong_23 $B2C166 (never; invented 1640, impossible 1345), map_kong_20 $B2C1A1 (never; invented 1619, impossible 1333), map_kong_22 $B2C1AC (never; invented 1676, impossible 1478), map_kong_18 $B2C1FA (never; invented 1618, impossible 1463), map_kong_19 $B2C224 (never; invented 1602, impossible 1378), map_kong_11 $B2C313 (real 2; invented 1572, impossible 1317), map_kong_2 $B2C32E (real 2; invented 1573, impossible 1359), map_kong_3 $B2C33B (real 2; invented 1599, impossible 1412), map_kong_8 $B2C362 (real 52; invented 1627, impossible 1403), find_place_below $B2CF60 (never; invented 1598, impossible 925), map_place_of_stern $B2D045 (never; invented 1596, impossible 888)
- **map FORCED**: map_remember_place $B2C6D8 (real 1; invented 1656, impossible 180), map_leave_at_edge $B2C6EE (real 61; invented 1669, impossible 809), stop_vehicle $B2CDE5 (inside 10/10; invented 1656, impossible 100), leave_by_air $B2CDFC (real 111; invented 1648, impossible 46), vehicle_second_part $B2CFB8 (never; invented 1610, impossible 638), set_sprite_size $B2E329 (real 13347; invented 1619, impossible 0)
- **map WEAK**: map_stands_at $B2C70E (real 438; invented 3432, impossible 1961), map_look_for_secret $B2C99E (real 3106; invented 3886, impossible 0)
- **ride THIN**: ride_height_of_wall $B2BA4E (never; invented 614, impossible 510)
- **ride FORCED**: floating_platform $B2BF52 (never; invented 619, impossible 202)

Counts: FAIL real: 1, FORCED inside: 31, FORCED never: 10, FORCED real: 11, NODATA inside: 2, NODATA never: 2, NODATA real: 2, THIN inside: 40, THIN never: 34, THIN real: 28, WEAK inside: 1, WEAK real: 26.

## Open
- The laboratory's boss in level 36, hit once more when he has no hits left ($B5E141): nothing tests for that (the first fight does, $B5DEB7). HitsLeft would become -1 and $B5ED38 would jump through a word
  before its table. Whether a barrel can still reach him then has not been tried.
- What $0601 (low byte open, high byte to be opened), $0629, $061D, $061F say bit by bit.
- What the pictures of types $0F8, $324, $32C, $334, $098, $1CC, $0A0 show.
- $B5D952 (the laboratory's state $31), invented calls only: "59 calls, 42 compared ... 3709 with invented values (2041 impossible), 43 differences" (replay boss36, --fuzz 60, build of 2026-12-25).
  All printed ones have `$1B63` = `$01F6` invented and differ in `$0224`/`$0225` (= `$01F6` + `$2E`): original `$FA00`, C `$F8C9`. Probably something takes `$1B63` for an object and reads the stack page
  through it; the lab's own code never names `$1B63` (readers found: $B2B9F7, $B2BA41, $B7C79F, $B7C7D6, $B8838A, $B889B2, $B89318, $B89687, $B8970B, $B8C04A, $B8C06E). Which call of state $31 leads there is not found.
  The 42 real calls are identical. Before the publications of 2026-12-25 this file had 0 FAIL.
- $B2F0E0 (lightning), once: "1 differences" of 2167 invented calls in the whole area's run with --fuzz 8 (level 51, seed 1; `$78` original `$0954`, C 0). It did not come again in the file's own runs; the state was not printed. Open.
- `$1B63` in the levels with a vehicle holds at times something that is neither 0 nor an object (level 113, seed 3). What, was not looked at.
- Lines never run and routines never run for real: the lists in "Second round" above. No scenario yet for: the Kongs' scenes on the map (states 18 to 27), the leap of $B2E802, the vehicle's fly_and_land,
  the sea boss's shots that come back, the rider's script steps, Cranky's other last words (cranky_walks_out, cranky_with_prize, state 10), the part below of the machine (states 1 to 5).
- th_bird with everybody's C: `tools/playcheck.py --replays th_bird` "FAIL ... first difference at logic frame 2480"; `--only things` identical; `tools/culprit.py all --replay th_bird`: "culprit: reset_registers"
  (c/boot.c, sound's), with and without poison. Probably the time its writes take in the original (HDMA or an NMI between them); not examined.

## Repaired on 2026-12-25: reads where nothing answers
`tools/ccheck.py things --levels 36`: 16 FAIL before, "26 PASS, 169 FORCED, 309 THIN, 4 WEAK, 0 FAIL, 220 NODATA of 728 routines; 1 runs, 0 broken; 64350 comparisons" after. In invented calls only:
- the laboratory's records (`lda $000n,y`; a number of hits for which the table has no record): the operand's high byte, 0, is what is read (`rec16()`, `rec8()` in c/things.h);
- `push_x`, `push_y` ($B5F348, $B5F350; `adc $2A,x`, `adc $2E,x`): the operand itself;
- `own()` (`lda [$6A],y`; map_secret_walk): the pointer's bank. With `$6C` = $9D or $9E (invented; the game has $FF) that byte is negative, which means "all places walked", and the original finishes the secret; the C read
  something else and wrote none of `$0966`-`$096B`. Not an early way out. `tools/ccheck.py things --levels 36 --fuzz 60`: "27 PASS, 166 FORCED, 316 THIN, 2 WEAK, 0 FAIL, 217 NODATA of 728 routines; 1 runs,
  0 broken; 106216 comparisons".
