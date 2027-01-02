# TODO
Rewritten 2026-12-25, 22:10; the list of 2026-12-24 (work put aside) is done but for what stands here. Strike a point out when its check has passed, with the date and the command's last line.
Finished means (the user, 2026-12-25): the owed runs are made and pass; the front end has all seven Enhanced features, the wide view included, and the comforts; the first start takes the data from the
player's ROM and later starts need none; packages for Linux and Windows; the user has played it.

## State (2026-12-25, 23:40: work put aside by the user's wish; nothing is running)
Every instruction is readable C ("published: 3303 routines, 99277 of 99277 instructions in C, 235346 of 235346 bytes (100.0 %)"). The merged sound chip is in.
The closing run (all levels, seeds 3 and 4: "323 of 323 plays identical"; all replays: "253 of 254 plays identical", the one, par_anim3b37, writes a state the game probably cannot make) was made BEFORE two changes: the sound chip,
and the names of five routines whose C no play had called until then ($B9A5E3, $BED4B9, $BED843, $BEDECA, $80805A; docs/TRAPS.md). All five are now compared in real calls: over 253 replays "4 PASS, 0 FORCED, 1 THIN, 0 WEAK, 0 FAIL",
and the thin one (kong_gets_into_gauge_barrel) passes in level 76.

## Running since 2026-12-31, 17:36 (the user: go on, with agents; five at once)
runs (the owed runs), checkers (the merge), front (front end, Enhanced features), wide (the wide view), start (first start from the ROM, packages). Each works in a private tree build/<part>/tree and hands over a diff;
notes in build/handoff/<part>.md, common brief build/scratch/lead/brief_1231.md, addresses build/ROSTER.txt. The lead: merging, planted faults of its own; tools/check_bus.py from ../dkc1 is in and passes (docs/runtime.md).

## State on 2027-01-01, 23:45 (the user: commit, push, stop the agents; nothing runs)
Installed in the main tree and checked by the lead:
- front (fast forward while held, retry, rumble, two volumes, no sprite limit, less button delay, comforts; docs/frontend.md). The lead's runs on the merged program: `tools/pclockstep.py` seed 2, levels 84, 7, end_cast, boss29:
  "4 of 4 runs identical"; `--apu 1` boss33, level 113: "2 of 2 runs identical"; `tools/check_bus.py`: "check_bus: 4 of 4 parts pass". OPEN: check_window's frame_time and frame_pacing FAILED in every try of front's
  at a load of 30 to 55 (frame_pacing ok on 12-31): run both on a quiet machine. The whole of check_window.py was run by front in parts only, never in one go, and not by the lead.
- start (first start from the player's ROM, packaging/; docs/assets.md, docs/release.md). The lead's runs: `tools/check_start.py`: "check_start: PASS: 9 of 9 parts"; `tools/check_assets_load.py`: "check_assets_load: OK";
  `tools/pclockstep.py --apu 1` seed 3, level 41, attract, level 125: "3 of 3 runs identical"; two faults planted by the lead in pc/src/assets_write.c: both found. Repair by the lead: tools/assets_extract.py makes touching
  stretches of a file one place, so that pc/src/assets_table.h no longer depends on whether ../dkc2's ROM can be read (docs/TRAPS.md). The final packages are NOT built on this state.
NOT installed; stopped in the middle, notes in build/handoff/<part>.md ("Round of 2027-01-01"), trees in build/<part>/:
- wide: no install.diff yet; it was running check_wide.py over all levels and had just seen `early` report something in levels 26 to 28 (not looked at).
- runs: build/runs/install.diff (repairs of c/: menu's two ASSUMEs, sound's invented calls, find_map_size) is NOT installed. On its build x11: closing run levels "328 of 328 plays identical", replays 257 of 260 (the three known);
  `make test`: "38 checks: 37 PASS, 1 FAIL" (window, by the lead's merge under it; its repeat was not finished); planted faults: of 43, 23 found in real calls, 10 only in invented calls, 10 by neither (its docs/acceptance.md,
  in its tree). Cut off: the TODO's scene/map/kernel/objects lists, sound with other seeds, `make test-long`.
- checkers: no install.diff, no MERGED line; its queue (areas old against new, the sisters' versions) was cut off.
Decision open (the user): front recommends to leave "no sprite limit" out of this game's menu (it changed no picture in anything played); it is in.

## Pick up here, in this order
1. The closing run again on the present state (first point of the next section).
2. The checkers' merge: go on from the candidate (section "With the sister projects").
3. The program for players: the Enhanced features and the first start, taken over from ../dkc2. The biggest piece; needs no result of 1 or 2.
4. Packages, then the full amount of checks on exactly that state, then a person plays it.

## Runs that are owed
- [ ] Closing run: `NATIVE_POISON=1 tools/playcheck.py --levels all --seeds 3-4` and the same with `--replays <all but par_anim3b37>`. On the project's computer the chain build/scratch/lead/after_labels.sh does it with the checks below;
      it was stopped in part c (the five routines over all levels), parts d to f (repaired checks, replays, levels) did not run.
- [ ] `make test JOBS=2`: "35 checks: 30 PASS, 5 FAIL, 0 SKIP" (22:32). assets-wav and assets-map repaired and passing; engine ($B9A5F7) and scene ($B38609) repaired and compared by themselves, not yet with their whole areas; par_anim3b37 is the known one.
- [ ] `make test-long JOBS=2`: never finished (stopped at lockstep-07 on older C).
- [ ] Planted faults: 43 of 120 not run: `build/scratch/accept/owed.sh <area>`, then `... extra`. Ten of the 76 that count were found by neither check (docs/acceptance.md). Only the kernel is accepted.
- [ ] Scene and map after the frames' repair: `tools/ccheck.py scene --levels 104 --replays areasa --timeout 1500 --jobs 1`, again with `--fuzz 60`;
      `tools/ccheck.py scene_frames --levels 26,30,31,34,35,36,37,43,47,56,71,75,77,96,125 --fuzz 60 --timeout 600 --jobs 1`;
      `tools/ccheck.py map_frames,map_areas --replays areasa,placesa,talka,th_tent0,bearsa,tov --fuzz 60 --timeout 900`.
- [ ] Kernel: `tools/ccheck.py kernel_frames --levels 58,40,84,125 --seeds 1-3 --replays attract,placesa,end_cast,leave_done23,m_save,exitpause --fuzz 60 --timeout 600 --jobs 1`;
      `tools/ccheck.py kernel --levels 58,40,84,125 --replays m_save,end_cast,toa,th_bird --fuzz 60 --timeout 600 --jobs 1`; `tools/pclockstep.py --scenario level:58,level:41,attract,end_cast --seeds 1`.
- [ ] The objects' loop: `tools/ccheck.py enter_run_objects,run_objects --levels 58,41,84,7,113 --seeds 1-3 --replays placesa,k_fly58,areasa,boss29 --fuzz 60 --timeout 900 --jobs 1`.
- [ ] Sound with other seeds than 1, and in all levels (`tools/pclockstep.py --apu 1`).

## Checks: known gaps
- [ ] A result dropped from a NATIVE line is seen by neither ccheck nor playcheck: `tools/results.py <area> --pushed` after every change of such a line. (The candidate of the merge finds the one planted.)
- [ ] A new fault hides in a routine that already fails in invented calls (one number for real and invented differences).
- [ ] No real call: Kong state $54, 13 of the Kongs' jumps for other banks (docs/kongs.md).
- [ ] menu's run_objects and sound's run_screen_objects still run the objects' loop as original(); scene's repair (call the C, true return address) not tried there.
- [ ] `tools/assets_check.py map` needs the ROM of ../dkc2: a checkout elsewhere reports it as SKIP.

## With the sister projects (the board)
- [ ] The checkers' merge (this project judges). The candidate (build/handoff/checkers/candidate/) is on the present C and compiles for all three games; its author was stopped before a report. On disk: of 12 planted faults run with both,
      the tree's checker found 4 and the candidate 9; none was found by the tree's alone; three by neither (o2, o3, sound4) (build/scratch/checkers/f1.txt, res3.jsonl; not checked by the lead). Missing: the whole areas old against new,
      playcheck with the candidate, the sisters' versions on the same faults, README for the sisters (the one there is of 15:56), their runs, then installing.
- [ ] `make test`: take the merged runner of ../dkc1 (its MERGED line of 21:43).
- [ ] pc/src as one set of files, the saved state's format, packages: ../dkc2 judges.

## The program for players
- [ ] The seven Enhanced features with the wide view, and the comforts, from ../dkc2.
- [x] First start that takes the data from the player's ROM (2027-01-01, `tools/check_start.py`: "check_start: PASS: 9 of 9 parts", the lead's run).
- [ ] Packages again on the final state; which kind may be passed on is the user's decision (docs/release.md).
- [ ] A person plays it: display, sound by ear, controller, Windows. A fresh build first: the one handed out is older than the sound chip and the last C.

## The user decides
- How the program plays; whether an agent is started for the players' features; which packages may be passed on.

## Documents
- [ ] README, "Building": the packages that are needed, as walked in a fresh checkout.
- [ ] Tracked files that point to files which are not public or do not exist (docs/coverage.md).
- Writes to video memory outside of the blank are not modelled.
