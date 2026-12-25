# TODO: work put aside, to be picked up later
Written 2026-12-24, 21:00, when the user had half of the running tasks stopped (too many at once). Strike a point out when its check has passed, with the date and the command's last line.
Rules for whoever goes on: build/scratch/brief_new.md (common brief), docs/PORT.md, docs/TRAPS.md. **At most five agents at once** until the user says otherwise.

State at 21:04 (things published all its files): published 78.7 % of the code's bytes, written 91.0 % (`tools/progress.py --tree --banks`). The ROM is rebuilt byte for byte.
Since 20:13 the comparison is stricter (docs/PORT.md, last entries): a PASS from before does not count.

## Still running at 21:11: engine only (its last round). enemies, things and scene were stopped by the user, menu ended.

## Closest to being done: pick these up first
### menu (nothing published; 152 routines, about 5 % of the code)
- Last complete run: "menu: 51 PASS, 69 FORCED, 14 THIN, 0 WEAK, 13 FAIL, 3 NODATA of 150 routines; 18 runs, 0 broken; 1847455 comparisons". All 13 with invented values only. Repairs are written and built, NOT run.
- Next: `tools/ccheck.py menu --exe build/menu/dkc3_headless --replays <m_*>,boss31,leave_done23,leave_done23two --levels 41 --seeds 1 --fuzz 60 --jobs 1 --timeout 1500 -v`; then results.py, ccov.py, planted faults (two for leave_to), playcheck, publish.
- No real call yet: best times, music test, code entry, the cast's end $80B33D, the winner's screen, two players. docs/menu.md, "Checked by", is empty.
### enemies (five files not published: boss, deep, parts, text, waterboss; about 4 % of the code)
- The swarm file is out. The other files in c/ are newer than the published ones (among them the ASSUME at enemies.h:23, is_object(a), which play breaks in areasa and level 111). Its gate (build/scratch/enemies/gate.sh) was cut off: run the checks again, then publish one by one.
### scene
- Published: a level's frame and its 37 logic programs. c/map_*.c in the tree were being corrected (three files differ); the strict comparison of map_* over the tours was running.
- The map's frames (c/map_frames.c, if it is there) were never run. Open: watch_surface, leave_lake_view (level 18, 9000 frames), logic_room and logic_unused_03 without real calls, invented calls with the strict comparison.
### things
- All published. Not done: invented calls (--fuzz 40) with the strict comparison; things_sea, _land, _machine, _snowman, _travel in the tree are newer than the published ones and unchecked; never reached for real: $B2F962, $B5C09B, $B586C0; $B58F52 only 2 real calls.

Whether the unpublished files of kongs, sound, items and anims compile as they lie in c/ was not found out (the build ran into its time limit of 200 s). `make publish` refuses what does not compile.

## Stopped, in the order in which to pick up
### 1. items: the largest piece not written ($BEC873-$BEE9FF, about 8800 bytes)
- Not in C: types $2B4, $280, the carried things $BED326-$BEDAC8, about 14 more (docs/items.md, "Not in C yet"); $030 and $164 were written once, differed, taken out.
- c/items_collect.c is not published: room_prize $BBD2CB differs in 3 of 6525 invented calls (boss33), 90 real calls identical. Repeat after engine has published engine_anim.c.
- The pole $BBC897 was never touched in play; scenarios itemb, itemc, itemvb-vf never run.
- Files: build/handoff/items_lead.md, items.md. The successor had only just begun.
### 2. anims: $B9A641-$B9BFFF, routines the Kongs' animation scripts call (up to 4955 bytes left in bank $B9)
- Only c/anims.h was begun (not read by the lead). Files: build/handoff/items_lead.md, docs/engine.md.
### 3. sound: title, screens, the rest of the start
- c/sound_intro.c (logos, title) not published: frame_title, frame_scene differ in invented calls only, cause open.
- $B29578-$B2A126 (screens of map and conversations): c/screens.c was begun, never checked. $B28F5C-$B2935B, $B2935C, the play with a time limit $808550-$808982: not in C.
- c/sound_window.c in the tree uses c/screens.h and is newer than the published one: check both together.
- The area's whole check has not been repeated after the last repairs; no real call for window_circle, record_demo_pad, load_song, start_song, show_brightness, begin_level_mode. Files: build/handoff/sound.md.
### 4. kongs: published (20:47), second round of checks
- c/kong_calls.h was cut off in the middle of a change: sounds called through c/sound.h instead of by address. For each place, does a caller read a register that the old call left? Otherwise take the published file back.
- 278 of 510 routines had no real comparison of their own (helpers called by C): the pass by layers was running. Fuzz runs by file with the strict comparison are still to do.
- 15 routines failed only by engine_anim.c:118: repeat after engine's next publication.
### 5. world: published; closing pass with the strict comparison
- Done: unpacker (2951 of 2951 instructions), leave_by_reason (165 of 165). It was at the loader. Then the rest of the area, then the lead's own planted faults.
- 41 FORCED, 12 NODATA of 115 in the lead's short run: real calls for them.
### 6. parity: program against Mesen2 (docs/parity.md has every result)
- Done, all identical: ways out of levels, file menu and saving (15 scenarios), French (12 runs), the ending with the cast (end_cast, end_turns, end_again: "3 of 3 runs identical").
- Open: two players. two_contest does not reach its end (step 41, the scenario's fault, not a difference); the team scenarios' and the ending with buttons' results are not written down.
- Open: all these replays with everybody's C in place (playcheck); pictures (tools/check_video.py); the window program without a display (tools/check_window.py).

## The lead's own
- **Level 27, seed 1, stands still.** `LEVEL=27 SEED=1 RIGHT=1 FRAMES=4200 build/lead/dkc3_headless --enhanced <rom>`: from logic frame 3272 on it waits in the sound upload $B28485 (mode $808493, loading a level). The original's translated code does it too, with exact timing as well, so the C is not the
  cause. Mesen's own play of level 27, seed 1, has other buttons and goes on: "3642 logic frames identical", so nothing is proven about the original yet. Next: which level and song is loaded (`DUMP_AT=3271`, `APU_PORTS=3280`), then the same buttons in Mesen. Do not call it the game's fault before that.
- kongs' and scene's areas to be accepted with the lead's own planted faults (so far only the kernel is).
- All levels and all tours again with everybody's newest published C (last: 323 of 323 and 136 of 137, C of 20:00).
- Names: `make disasm` stops at doubled names; two were repaired at 20:50.
- Handoff for ../dkc1 and ../dkc2: build/handoff/for_dkc1_and_dkc2.md is ready; the user has to pass it on.

## Later phases (nothing begun)
- The game's compression and the asset files.
- The echo buffer of the sound (the repair is being made in ../dkc2). Writes to video memory outside of the blank are not modelled.
- A person has to try the program with window and sound.
- A short list of Enhanced features for the user to choose from, only when the port plays like the original.
- Packages; publishing and commits only when the user says so.
