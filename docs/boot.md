# The start of the console and of a game: the kernel's rest
C: c/boot.c. The frame and the modes: docs/kernel.md.

## Reset ($8080C4, start_console)
The vector has no bank, so all of this runs in bank $00 (the same ROM); the first NMI's jump goes to bank $80.
1. Picture off, NMI off, fast ROM, native mode.
2. **Was the game started by something else than the console?** It looks for its own address on the stack (a call), and through $0000-$1FFD for `jmp $80C4`, a
   `jmp ($xxxx)` through a pointer to it, or 32 bytes counting up from $60. If so and the mark of a started game ($06A3, 8 bytes = $808D) is not in memory, another
   mark ($8095) is written to memory and to the battery memory, and the game stops with message $0F (or $10 if the battery memory had it already).
3. Otherwise: the battery memory's first word must keep a number (else message $10); the console must not be a PAL one ($213F bit 4: message $11); memory must not
   hold the mark $8095 (message $10).
4. The messages end in `stp` ($8080C3). They are not in C: the C hands over to the original's code at $808191, which never returns.
5. Normal start: battery memory's first word = 0, all registers reset, VRAM cleared, both banks of memory cleared (`mvn`). `StartFlags` $06AB = 1 if the mark was in
   memory (a reset, not switching on). The mark is written. Random numbers $3127/$3127. init_sound. $80BBA6 (saved games, area menu). The language from the battery
   memory's byte 8 (0-2, else 0).
6. restart ($8082EC, also reached by two jumps that were never seen): picture off, registers, memory cleared but $00-$1F and $06A3-$06D7 ($808C77, which runs with
   the stack at $1F so that the stack page can be cleared), the bag of 16 numbers, TitlePart 0, mode $B284D6 with the frame routine $808370.

## Other routines in C
| address | C | does |
|---|---|---|
| $8081C5 / $808009 | reset_registers | every register of the picture chip, the multiplier and the DMA to its first value |
| $80825E / $80800C | clear_vram | |
| $808337 | show_brightness | what an NMI calls (`NmiCall` $52) while the logic of a frame still runs |
| $808411 / $808042 | new_game | clears $05AF-$06A2, level $25, opens what is open at the start, 4 demonstrations to go |
| $808493 | load_level_mode | the mode that loads level `$C0`; then the level's frame $B38076 with its two programs |
| $808669 / $808057 | spawn_screen_kong | the Kong of a screen of the map's places; table $80C679 |
| $808C77 | clear_most_memory | |
| $808DFA | record_demo_pad | development: would record a demonstration to $FE8406, which is ROM |

## The cast of the ending: what the "play with a time limit" is
Found 2026-12-24 late with the replay end_cast: it calls spawn_screen_kong 40 times, begin_flash 52 times, fade_timed_play 4824 times
(`NATIVE=1 NATIVE_ONLY=...`, the program's own count). So the screens of table $80C679 (54 records of 8 bytes, $80C679-$80C828: +0 the address of
a name, +2 the spawn number and how it gets its place for tiles; the names follow at $80C829) are the members of the cast, each shown for a time, and
the flash with the name ends each one. No bear's hut calls it (replays bearsa, placesa, talka: 0 calls), as the first reading had it.

## The white flash ($808550, begin_flash in c/boot.c; written 2026-12-24 late)
run_fade() falls into it when `$1D89` is set. Effects are switched on again, effect $78 on voice 7 is played, the game stands still (`GameFlags` $40),
object $26E is made, the name of the screen `ScreenNumber` (table $80C679, word +0: a text) goes to $7EFFE0 and `ScreenNumber` is counted on.
All 256 colours start as white at $7E2F80 (target `$1D8D`, distance `$1D8B` = $8025), the seven rows of sprite colours in use are copied to
$7E2EA0-$7E2F7F ($80865A, copy_colour_row), the last two replaced by the row of number $100 (distance `$1D8F` = $8078). `GameFlags2` $4000 asks
send_palette() ($8087F9, send_flash_palette) to set the screen up once ($80882A, setup_flash_screen: the play ends when the fade is over; a second
window that leaves only the lines 48-159 open, except in the levels $0F and $11; twelve pieces of tiles for the objects). While `$1D8B` is set
send_palette() sends all 256 colours from $7E2F80 each frame. The frames after it mix the colours back ($8086C9, run_flash, called by the level's
frame while it stands still): `$1D8B` runs down by 1 and `$1D8F` by 3 a frame, the parts of white are 32 until the counter is below $8020 and then
its low bits; a counter that falls below $8000 becomes 0. Then the new object's routine runs once: the original pushes its address over its own
return address and "returns" into it, with the objects' way out ($04F5) set to fade_timed_play ($808769), whose `rtl` goes back to the caller.
In C that is a call of the routine followed by fade_timed_play() (written 2026-12-25).

## Not in C, and why
- The frame routines $808344, $808362, $808370, $8083CC: they set the stack and go on in the mode's routine. $808384, $80839D, $8083C3: they end in `wai`. $80832B: the
  inner NMI (`rti`). C for all of them is written and waits for a change of the runtime: docs/kernel.md, last section.
- $808286-$8082EB, the middle of the start, was counted as the original's, but is in start_console: the `rts` of ClearVram goes there (`pea $8285`). Shown 2026-12-25: 43 of its 45 instructions ran in the comparison
  (not $8082E1, $8082E6), and a fault planted there ($04 = $3126) is found.
- A play with a time limit (`GameFlags2` bit $2000, `$1D89`/`$1D8B`; seen running in the scenario leave_done23, so my first reading "dead" was wrong):
  the frame routine $8083CC counts `$F4` against `$053D` and fades out, or sets `$1D89` after `EnemiesToBeat` frames; run_fade then goes on at $808550.
  $808550-$808659, $80865A, $8086C9-$808768, $808769-$808798, $8087F9-$808829, $80882A-$808982 belong to it; all are in C now (see "The white flash").
  Open: what sets the bit, and what the player sees.
- $8084C7: A = the two programs of a level's frame, then $8083C3 (`wai`). $808039-$808054, $808084: jumps of the list.
- $8084D9-$8084EB, $8084ED-$808500: not decoded.

## Checked by (2026-12-24)
- `tools/ccheck.py sound --levels attract,58 --seeds 3 --replays exitpause,bearsa,leave_done23 --fuzz 60` (build/scratch/sound/cc2.txt), before the last repairs:
  "34 PASS" lines; FAIL start_console, begin_level_mode, spawn_screen_kong, run_effect_queue, frame_title, frame_scene. Repaired and run again each alone:
  start_console (leaves to $8082EC now) "calls 1 checked 1 fails 0"; begin_level_mode (bytes were swapped) "251 with invented values, 0 differences, 251 forced" (THIN:
  no real call in the runs); run_effect_queue "3907 calls, 934 compared, 12131 with invented values (684 impossible), 0 differences".
  The whole run was not repeated after the repairs.
- Still open: spawn_screen_kong, 8 differences in 1296 invented calls (inside the spawn functions of area engine, with an invented ScreenNumber); no real call met
  (THIN). c/sound_intro.c: frame_title and frame_scene differ in a few invented calls with invented fields of objects ("K:0000/0080", "the C: brk executed at
  $B20009"); cause not found; the file is not published. Real calls of all of them: 0 differences.
- start_console runs once, in bank $00: compared at the reset of every run (5 calls, 5 compared). Its invented calls are all impossible (the ways to the
  messages end in `stp`). The ways to the messages $0F/$10/$11 were never run: 121 of 173 instructions.
- init_sound: 1 real call compared to its end in each run; invented calls reach the limit of 300000 instructions (it sends about 60 KiB).
- Waits on $2140: the original's reads are recorded and given to the C in the same order and number; in invented calls port 0 answers with $06 and then with
  what was written last. upload_to_apu: "calls 67 checked 45 changed 1248 fuzzed 1350 impossible 147 fails 0" (before: 448 of 448 impossible).
- Whole plays, `tools/playcheck.py --only sound --levels 41,58,100 --seeds 3 --replays attract,exitpause,leave_done23,bearsa,boss29,tov`:
  "10 of 10 plays identical, 6007 fingerprints, 77787 calls of C, 0 places where the game itself breaks an ASSUME" (with c/sound_intro.c in place, NATIVE_POISON on).
- Planted faults, each found: sound.c the spare voice 4 -> 3 (play_effect_if_free 12 differences, level 58), the queue's mask 14 -> 6 (run_effect_queue 8
  differences, level 58; neither shows in attract alone); boot.c ModeFlags and a register's value (1 and 7 NFAIL); sound_intro.c a time and a letter's size (1 and 3).
- window_circle ($B29BCA): FORCED only, "1065 with invented values (392 impossible), 0 differences"; no scenario of mine reaches $80B68C.
- Not done: `tools/ccov.py show build/sound sound -w` printed "0 of 0 lines" (no data in this build folder); French; load_song/start_song and
  show_brightness have no known caller (forced calls only); record_demo_pad FORCED.

## Checked by, second round (2026-12-24 23:10 to 2026-12-25 00:45; strict comparison, native.c of 21:10)
Published 00:42: c/sound.c, sound.h, boot.c, boot.h, screens.c, screens.h, sound_intro.c, sound_title.c, sound_window.c (85 routines).
- `tools/playcheck.py --only sound --levels 41,58,100 --seeds 3 --replays attract,m_idle,exitpause,leave_done23,end_cast,leave_room,tov,talke,boss35,bearsa,leave_demo,leave_exit1,random`:
  "17 of 17 plays identical, 12575 fingerprints, 507025 calls of C, 0 places where the game itself breaks an ASSUME" (build/scratch/sound/pc_all.txt).
- With everybody's published C (`tools/playcheck.py --replays boss35,end_cast,attract,m_idle,tov,leave_room,leave_done23`): "6 of 7 plays identical"; end_cast
  differs at logic frame 5210 and breaks three ASSUMEs of others (engine_anim.c:138, world_draw.c:59, :67, frame 5235). With `--only sound` it is identical, so
  the cause is not in this area (build/scratch/sound/pc_everybody.txt). `tools/culprit.py all --replay end_cast`: "culprit: animate | first difference at
  logic frame 5210" (engine's c/engine_anim.c).
- `tools/ccheck.py sound --levels attract,58 --seeds 3 --replays m_idle,exitpause,bearsa,leave_done23,tov,leave_room --fuzz 60` before the last four small
  changes (build/scratch/sound/cc5.txt): "56 PASS, 12 FORCED, 12 THIN, 1 WEAK, 2 FAIL, 2 NODATA of 85 routines; 8 runs, 0 broken; 1061453 comparisons".
  The two FAIL: bonus_intro_frame (7 of 2679 invented calls) and queen_frame (75 of 13580): "the C: brk executed" / "cop executed", an invented state of an
  object behind the table of its routine. The original's code then uses the frame's own return address on the stack, which the C does not have (the class
  the lead noted for the object loop at 21:10). All real calls equal.
- The same on what is published (`--replays m_idle,exitpause,leave_done23,tov,leave_room,leave_exit1`, build/scratch/sound/cc6.txt): "55 PASS, 14 FORCED,
  10 THIN, 1 WEAK, 2 FAIL, 3 NODATA of 85 routines; 8 runs, 0 broken; 1080886 comparisons; 3237 of 3336 instructions run". FAIL: bonus_intro_frame 32 of 12103
  invented calls (635 real calls, 430 compared, equal), queen_frame 29 of 14216 (470 real, 369 compared, equal): "brk executed at $B20007", and once
  "more hardware writes than can be kept at $B62023".
- The ending's routines are not reached by ccheck's own play of end_cast (it goes another way with the whole area compared). Compared directly:
  `NATIVE=check NATIVE_ONLY=begin_flash,copy_colour_row,spawn_screen_kong,fade_timed_play,title_mode,show_brightness NATIVE_FUZZ=2` on the replay:
  begin_flash "calls 52 checked 32 ... fails 0", spawn_screen_kong "calls 40 checked 30 ... fails 0", fade_timed_play "calls 4824 checked 1005 ... fails 0",
  title_mode "calls 5 checked 4 ... fails 0" (with part 4), show_brightness "calls 4 checked 4 ... fails 0"; copy_colour_row 1 of 202 invented (its pointer
  aimed at itself), repaired afterwards and not run again.
- Planted faults, each found: sound.c hold_effect's carry `>=` to `>` (boss35: 124 differences); boot.c begin_flash $8025 to $8024 (end_cast: "fails 112");
  screens.c the wave's mask 15 to 7 (draw_wavy_texts 412, bonus_intro_frame 556 differences; m_idle, leave_exit1, leave_demo); sound_intro.c the empty tile of
  part 4 (title_mode "fails 1" in end_cast); sound_title.c the landing height $C0 to $C1 (fall_and_land 541 differences, attract).
- `tools/results.py sound` and `--pushed`: "0 of 85 routines with a register or flag that callers read and the NATIVE line does not name". It did not see
  hold_effect's carry: the caller that tests it is reached through a table (docs/sound.md).
- `tools/ccov.py show build/sound sound -w -l` after a run over attract, 58, m_idle, exitpause, leave_done23, tov, leave_room: never run in a comparison there:
  the ways to the start's messages (boot.c 122-192), the end of the cast and part 4 (run in end_cast, above), in screens.c the amount in the bonus text
  (163-164), a button in the bonus screen (189-190), the queen's stages 1, 3, 4 and the way to the ending (374-376, 400-403, 601-606), the flash of the wall
  (479-480). A fault in those lines would not be noticed.
- Rare differences in invented calls that were not explained: copy_task_text 1 of 2698 and 3 of 2456 ("W0A33:BB/C2"), frame_title 7 of 33321 in one run and
  0 of 53125 in the next, fall_and_land 1 of 32700 (inside engine's animate() with an invented script address), screen_fade_is_over 1 of 26967 (inside
  begin_flash; an ASSUME on the rows' place was added after it).
- No real call: load_song, start_song, begin_level_mode (no caller in the code), record_demo_pad (DemoMode other than 0 and 1 is never set), window_circle
  (the wall's breaking needs `MapFlags2` $40 with all birds; no scenario), copy_task_text and other helpers that only C calls.

## Checked by, third round (2026-12-25, 03:10 to 04:45)
New in C: run_flash $8086C9, send_flash_palette $8087F9, setup_flash_screen $80882A (c/boot.c), frame_end_text $B293EF, write_end_line $B294D3
(c/sound_intro.c). Scenarios of this area in cfg/scenarios.json, both identical with Mesen2 first (`tools/pclockstep.py --scenario`): s_queen
"OK 10677 logic frames identical", s_endtext "OK 10851 logic frames identical" (as it is now: it also writes the frame routine $808370, without which `ScreenTime` does not count and the text never ends).
- `tools/ccheck.py sound --levels attract,58 --seeds 3 --replays m_idle,exitpause,leave_done23,tov,leave_room,leave_exit1,end_again,end_turns,s_queen,end_cast,s_endtext --fuzz 60`:
  "sound: 68 PASS, 10 FORCED, 6 THIN, 1 WEAK, 3 FAIL, 2 NODATA of 90 routines; 13 runs, 0 broken; 2250988 comparisons; 3653 of 3694 instructions run"
  (build/scratch/sound/cc9.txt). The new ones: run_flash "9648 calls, 1955 compared, 32135 with invented values, 0 differences", send_flash_palette
  "3952 calls, 1424 compared", setup_flash_screen "58 calls, 48 compared", frame_end_text "22746 calls, 3312 compared", write_end_line "602 calls,
  438 compared", window_circle "2735 calls, 907 compared", all 0 differences.
- The three FAIL, all in invented calls only:
  queen_frame, 136 of 32792 ("the C: cop executed at $4BB9C1", "more hardware writes than can be kept at $B62023"). Samples (NATIVE_STATE=1, replay
  tov): one byte of +48 of a cave object, $30 made $2F. +48 is the routine an animation calls after each step ($BC30 is one of the engine's list, c/engine_anim.c);
  one less is the middle of an instruction. The engine's after_step() has the ASSUME for it, but the objects' routines run as the original's code
  under this frame, and the frame cannot ask about the field itself: where an object sets a new animation the original writes +48 before reading it,
  the strict comparison fills such bytes with junk for the C, and the ASSUME then broke on a real call of the check (never in plain play:
  0 objects with another value in s_queen and tov). Open.
  frame_title, 1 of 132734 (replay m_idle): invented fields of three objects (+1E of block $0954, +24 = $4F0C of block $0A9E, +26 = $FFFF of
  block $0F58) and $7F200F; 421 differences, "NOT WRITTEN BY THE C: W008A" (SpriteY of the drawing): probably inside draw_all_objects() of area world. Open.
  fall_and_land, 1 of 46080 (replay end_again): three bytes of the object, inside the engine's animate(). Open, as before.
- Repaired, each seen as a sample first: an invented state past the list of a type's routine (screen_object_is_sane, docs/screens.md); the
  rows of colours of begin_flash read out of the stack when run_fade() goes into the original's $808550 (flash_rows_in_reach(), asked by
  screen_fade_is_over() and fade_timed_play()); copy_task_text reads words (and is not asked to copy into the stack); draw_wavy_texts wants an
  object's block; the letters' list of the title and the ending's text are read inside bank $B2 only.
- THIN, NODATA, FORCED: no real call in these runs. say_how_many_left, say_goodbye, show_cave_text are reached only from C that is compared as
  a whole (tell_story's branch, queen_frame); init_sound, clear_most_memory, make_title_screen: all invented calls impossible, the real ones run once
  at the start, before a comparison can begin (see the second round).
- Real calls compared directly (`NATIVE=check NATIVE_ONLY=<names> NATIVE_FUZZ=2`): end_cast: run_flash "calls 4824 checked 1009 ... fails 0",
  send_flash_palette "calls 1976 checked 712 ... fails 0", setup_flash_screen "calls 29 checked 20 ... fails 0", frame_end_text "calls 5831 checked 1000
  ... fails 0", write_end_line "calls 142 checked 107 ... fails 0". end_turns and end_again do not reach them (0 calls). s_endtext
  (NATIVE_SAMPLES=20000, five seeds): frame_end_text "calls 7548 checked 5679 ... fails 0" and the like; the mode $80805A follows at logic frame 9345. s_queen: queen_mode "calls 3 checked 3", queen_frame "calls 3592
  checked 885", run_wall "calls 2707 checked 834", window_circle "calls 2565 checked 816", tell_story "calls 6 checked 6", say_all_found "calls 5
  checked 5", all "fails 0".
- Planted faults, each found (build/scratch/sound/exe_plant2): run_flash 3 to 2 "fails 585", send_flash_palette size "fails 1185",
  setup_flash_screen $BF40 to $BF41 "fails 485", frame_end_text $A0 to $A8 "fails 13", write_end_line $14 to $15 "fails 687" (all end_cast);
  window_circle +5 to +3 "fails 925" (s_queen); bonus_intro_mode number bytes swapped "fails 1" (leave_exit1).
- `tools/results.py sound` and `--pushed`: "0 of 90 routines ...". The eight "no caller known" read by hand: show_brightness (NMI through $52,
  then `ply plx pla pld rti`), fade_timed_play (through $04F5; its `rtl` goes to $B3A6BD `jml $808006`), tell_story, say_how_many_left,
  say_all_found, say_goodbye (`jsr (table,x)` at $B29B47, then `jsr $B2A10A`, which begins with `lda`), load_song and start_song (no call in the
  listing): nothing is read after any of them.
- `tools/ccov.py show build/sound sound -w -l` after end_cast, s_queen, s_endtext: never run in a comparison: queen_frame's way to the ending (CAVE_ENDING, six lines), `case 1` of the talk's stages, window_circle_far.
- `tools/playcheck.py --only sound --levels 41,58,100 --seeds 3 --replays attract,m_idle,exitpause,leave_done23,end_cast,leave_room,tov,talke,boss35,bearsa,leave_demo,leave_exit1,random,s_queen,s_endtext,end_turns,end_again`:
  "21 of 21 plays identical, 21209 fingerprints, 967548 calls of C, 0 places where the game itself breaks an ASSUME".
  With everybody's C (replays boss35,end_cast,attract,m_idle,tov,s_queen,s_endtext,leave_exit1): "8 of 8 plays identical, 9876 fingerprints,
  2098023 calls of C, 0 places where the game itself breaks an ASSUME"; before the last ASSUMEs, eleven replays (also leave_room, leave_done23,
  end_turns, end_again): "11 of 11 plays identical".
  The end of frame_end_text (record_time, mode $80805A) is one frame; a comparison leaves out every fourth call by chance, and it landed there
  with the fourth and fifth seed (NATIVE_SEED 21, 35): no line of frame_end_text is left that never ran, no condition that went one way only.
  s_endtext alone again after its change: "1 of 1 plays identical" with this area's C and with everybody's.
- Published 04:44: all nine files, 90 routines.

