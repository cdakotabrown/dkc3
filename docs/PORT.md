# Parts, owners, interfaces
Goal: the original as a PC program, and as readable C that explains it. The program is the original's code translated by tools/recomp.py on a runtime (pc/src). Routine after routine is replaced by readable C (c/)
that must do exactly the same; pc/src/native.c compares the two while the game is played.

## Rules
- CLAUDE.md, "Hard rules". Parity mode (`--parity`) is the translated code alone, exact to the clock: nothing anybody adds may have an effect there.
- **Our own work.** Other people's disassemblies, decompilations and ports of the Donkey Kong Country games exist. Do not search for them, open them, copy from them or take names, addresses or tables from them.
  No web search about the inside of this game. If something from there turns up by accident, do not use it, and say so in the report.
- Names are ours, from what the code does. What is only supposed is marked "probably".
- No bytes, text, pictures or tables of the game in a tracked file: C reads tables from the ROM at run time (`rom8/16/24`), by address. A handful of single constants in code is what code is.
- No names, addresses or paths of persons or of this computer.
- Nobody but the lead commits, runs git commands that write, `make disasm`, `make clean`, or edits CLAUDE.md, Makefile, docs/PORT.md, docs/DECISIONS.md, cfg/owners.txt, tools/ of others.
- Each file has one owner (cfg/owners.txt; docs/<area>.md, cfg/labels.d/<area>.txt, cfg/ram.d/<area>.txt, cfg/entries.d/<area>.txt belong to the area). Faults in others' files go into your report: file, line,
  address, fix, evidence. Traps that cost time: a paragraph for docs/TRAPS.md in your report.

## The machine
About 10 GB of memory and 24 cores, shared with the swarms of two other projects. At most 2 processes at once per agent (`-j2`, `--jobs 2`), all with `nice`; look at `uptime` and `free -m` first: above a load of 45, or with under
2500 MB available, only one. Commands of about a minute, each with `timeout`. Longer work: independent pieces. Mesen only through tools/mesen.py. No windows on the user's screen: SDL_VIDEODRIVER=offscreen, SDL_AUDIODRIVER=dummy.
Scratch: build/scratch/<area>/. Own build: `make -s -j2 pc PCB=build/<area> AREA=<area>`: your files from the tree, all others as last published (build/good). The first build compiles the translated code
(1-2 minutes, use `timeout 600`, in the background); after that a build takes seconds.
When your files compile and pass: `make publish AREA=<area>`. Do that often: others see your functions only then, and only what is published counts.

## Readable C (c/)
c/game.h explains the frame, c/kernel.c is the model for style. In short:
- One C function per routine, with a real name, arguments and results; the original's address and what it does above it. Loops, conditions, structures: no transliterated gotos or register variables. No state in C
  variables: everything lives in W8/W16 memory. Quirks and bugs of the original are kept and explained.
- Below it `NATIVE(0xADDRESS, name, RTS|RTL|OBJ, results)`. `OBJ`: an object's routine that ends with `jml [$04F5]`. Results: registers and flags that a caller uses (look at the callers): A X Y C Z N V AL.
  Name all that are used and none that are not. DB, D, S and the widths are always compared: set cpu.db where the original leaves another one.
- Other areas' routines: use their published C function if there is one (c/<area>.h); otherwise `original(0xADDRESS, RTL)` with cpu.a/x/y/db/m/xf set as the original has them, wrapped in a static function with a real
  name. Never a second copy.
- Hardware writes in the original's order, with reg8/reg16. Routines that never return and end in `jml $808003`, `$80803C` or `$808006` are C with LEAVE (last entry of "ASSUME in plain play"). Routines with a `wai` inside, or
  that throw away their caller's return address, cannot be a NATIVE: leave them, list them, port what they call.
- Scratch memory ($1A-$48, probably) must end up the same, too, since later code may read it. If that would spoil the C and nobody reads it, still write it, in one line at the end with a comment.
- Only the stack below the entry's stack pointer is not compared.
- `ASSUME(x)`: what the game always keeps to, with the reason beside it. Invented values that break it are no test; a real call that breaks it is a FAIL. Never to hide a difference.

Checks: `timeout 100 python3 tools/ccheck.py <area> --exe build/<area>/dkc3_headless --jobs 2 [-v] [--levels all] [--seeds 1-3]` (read its --help) compares each routine with the original while the game is played, with real and with
changed values. Wanted: PASS and all instructions run. FORCED is second best, WEAK needs a look, NODATA is not done. `tools/playcheck.py --only <area> --exe ...` plays whole levels with the C in place.
ccheck of an area covers all its files (cfg/owners.txt); its line `files:` names them with the number of routines: look that none is missing.
Show once per file that the check can fail: spoil a constant and see it.
Before an area is reported: `tools/ccov.py` (lines of the C that no comparison ran: list them), `tools/results.py <area>` must report 0 (registers and flags that callers use and the NATIVE line does not name),
`tools/playcheck.py` with NATIVE_POISON=1, and look at the number of compared frames and that the level was reached. A FAIL with invented values: NATIVE_STATE=1 prints the state; if the game can get into it the C is wrong.
`tools/played.py --exe build/<area>/dkc3_headless --levels ...` counts the frames of a level that were really played: a comparison in a level that only loads is worth nothing (docs/TRAPS.md, last entry). A run that ends at its
time limit prints where it was. LEVEL reaches rooms (80-160) by way of level 41.
Stop your own processes by number, never with pkill -f. The lead accepts an area after planting faults of his own.
Code shared with DKC2: ../dkc2/build/handoff/same_dkc3.txt (there, here, length, area, name). Same instructions, other variables: set every address, constant and table from the listing here, then check it as new C.
Unused space holds old DKC2 code that never runs: docs/TRAPS.md.
Reading: `python3 tools/show.py BANK FROM TO` (BANK = number of src/bank<..>.s: 00 for $80, 32 for $B2, 33, 34, 35, 36, 37, 38, 39, 3B, 3C, 3E for $BE); a `?` = seen by nobody yet, only inferred.
`python3 tools/lin.py ADDR N [m8 x8]` disassembles anything. `python3 tools/objtypes.py B6` (or a range, or --level N) lists which levels hold which object type: take those levels for --levels.
tools/lua/watch.lua watches memory in Mesen (single addresses; on a range its callback never fired for the engine's agent), tools/shots.py makes pictures.
Code that a comparison reaches but that is not decoded, or a table of addresses the disassembler missed: cfg/entries.d/<area>.txt (`<address> m8|m16 x8|x16`), and say so in the report.

## What came from ../dkc2
Tools, runtime and the method (its docs/PORT.md, docs/objects.md, docs/player.md, c/ are models and may be read, never changed). The two games share code: about a fifth of the instructions. Take a name or C from there
only after comparing the routine here with the one there instruction by instruction; addresses and fields are elsewhere. Sound driver: the same bytes.

## Known (lead, 2026-12-24)
- Frame: NMI $80CA49 -> `jmp ($004A)` -> `jml [$004E]` = what the present mode does. `lda #lo; ldx #bank; jmp $808003` sets the next mode, `jmp $80803C` the same with A = the frame routine for $4A. Over at $808397 / $8083BD.
- Modes: $B284D6 file menu and logos (probably), $B48009 map, $808493 loads the level $C0 (entrance $05B7), then $B38076 is its frame: `$56` picks the upload program (table $B380AC), `$58` the logic (table $B3A62E).
- Objects: 28 blocks of $6E bytes, $0878-$147F. `$70` = the one being run; +0 type (0 = free), +2..+4 address of its routine (24 bits), +6 constants (to $6A), +$38 state (X = state * 2 at entry). The loop is $BBB8CE; a
  routine ends with `jml [$04F5]`. $BBB90A: the loop while something stops the others. $BB8084: the types, 312 entries of 4 bytes: address - 1, bank, flags. docs/objects.md, c/object.h.
- `$5A` counts NMIs. `$00` frames. `$0523` 1 = demonstration.
- To get into a level: scenario `level:<n>` (tools/pclockstep.py, ccheck.py) or LEVEL=n for the program and tools/mesen.py --set LEVEL=n.

## Parts
Cut on 2026-12-24 from the engine's report. Bytes = decoded then; more will follow. A border lies at the next start of a routine. Who owns a range names its object types, too.

| area | what | range | bytes |
|---|---|---|---|
| kernel (lead) | start, frame, modes, pads, random numbers | $808000-$8090F3, $80CA45-$80CA6F | 3931 |
| engine | loop, types, spawning, leaving, animation, movement, contact with hit boxes; c/object.h | $BB8EFD-$BB97AD, $BBA647-$BBADD8, $BBB880-$BBBAAD, $B9A000-$B9A640, $B9E000-$B9F907, $BCE2CB-$BCF9E6, $BEC000-$BEC872 | 15000 |
| kongs | both Kongs: states, buttons by state, animals (probably), 22 types | $B88000-$B8FA1D | 22300 |
| enemies | 125 types; shared ends $B6805A... | $B68000-$B6FFFF | 28400 |
| things | about 100 types: things of the levels, bosses (probably) | $B58000-$B5FC49, then $B2B000-$B2FBFF, $ACB000-$ACB29D | 39700 |
| world | loads a level, decompressor, pictures and palettes, draws the objects, ground, camera | $BB8000-$BB8EFC, $BB97AE-$BBA646, $BBADD9-$BBB87F, $BBBAAE-$BBBE26, $B78000-$B7A8F7, $B7B000-$B7F43C | 28700 |
| scene | a level's frame: upload programs (table $B380AC), logic programs (table $B3A62E); then the map | $B38000-$B3FBFF, then $B48000-$B4CFFF | 34900 |
| menu | file menu, saved games, language (probably) | $8090F4-$80C20E | 10066 |
| sound (successor since 20:40) | sound calls, loader of the sound CPU; the console's start and fades (c/boot*.c); the screens in $B29578-$B2A126 (c/screens*.c, docs/screens.md) | $B28000-$B2A126; $808003-$808769 as far as c/kernel*.c does not have it | 4847 + 1100 |
| items (successor since 20:50) | items: 49 types, routines that animations and scripts call | $BBC800-$BBDFFF, $BEC873-$BEE9FF, $BFF000-$BFF09D | 17600 with anims |
| anims (new, 20:50) | routines that the Kongs' animation scripts call (c/anims*.c, docs/anims.md); what engine and kongs do not have of bank $B9 | $B9A641-$B9BFFF | |
| parity | no code: scenarios for saving, French, endings, level to level; pictures; the window program without a window | docs/parity.md, tools/check_video.py, tools/check_window.py | |

## Interfaces of the runtime
pc/src/snes.h: `frontend_vblank()` (a frame is complete: show it, wait, read pads), `frontend_joypad()` (set snes.joy[]), `video_picture()` (pc/src/video.h) (the picture), `apu_take_samples()`, `checkpoint_hook` (the safe moment for states and
rewind), `sw[]` in profile.h (parity or enhanced). A state is taken only at the checkpoint.
The picture: video defines size and layout in pc/src/video.h (hi-res lines are 512 wide); frontend and parity read it from there.

## Two more checks (2026-12-24)
- `python3 tools/ccov.py show build/<area> <area> -w` lists conditions that went only one way in all comparisons. PASS says nothing about the other way: a planted fault there stayed unnoticed (was_struck, $1862).
- `python3 tools/culprit.py <area> --level 58 --exe build/<area>/dkc3_headless` finds the routine when `tools/playcheck.py` FAILs.
- Areas are also played **together**: `make -s pc PCB=build/lead AREA=lead`, `tools/playcheck.py --exe build/lead/dkc3_headless`. A fault there goes to the owner of the routine, first of all else.
- Names of memory that several areas use belong into c/ram.h (lead); send them.
- `python3 tools/results.py <area> --pushed` as well: a register that the caller only pushes is a note there, not a FAIL, and was the cause of a crash (queue_tiles_for_sprites, Y). Where the original keeps the register, name it in the NATIVE line.
- Scenarios of the map: areasa-c, placesa-b, bearsa-e in cfg/scenarios.json (`tools/pclockstep.py --scenario areasa`; afterwards `tools/ccheck.py <area> --replays areasa`). HANG there means that both sides stood still: no pass.
- **ccheck learns limits on computed numbers** (2026-12-24, 15:08; "at most 3 pixels above the ground"): it changes one input, sees which comparison moves with it, and later sets that input so that the comparison comes out just below, at and above its limit. `sbc` followed by a branch counts as a comparison, too. It needs rounds: for the last run of a file use `--fuzz 60`, one file at a time (`tools/ccheck.py engine_ground --fuzz 60`). For routines called very often (the kernel's) that reaches the time limit: use the default there.
  Measured with two planted faults in move_with_ground, levels 40, 58: `--fuzz 8` old checker 0 of 2 found, new 1 of 2; `--fuzz 60` the second fault: old 8 differences, new 46. A third (UndersideY, 0x10 -> 0x11) is not found with `--fuzz 200` either: PASS is still no proof for a path that ccov -w lists.
- **"no caller known" in tools/results.py is not a pass.** The tool does not follow tables behind a `jsl` (example: $B6F54C with its table at $B6F553, called from $B9BB8A, which goes on using X). Read the callers of each routine in that list by hand; attract failed at frame 8105 because of one of them (step_53_speed_80).
- Order: ccheck, results (also `--pushed`), playcheck, and only then `make publish`.
- **THIN** (new in tools/ccheck.py, 2026-12-24): never met in play, and more than half of the invented calls impossible or more than a tenth of the instructions never run. Not a pass. A real mistake (step_0_turn_to_kong, wrong object) showed 1 difference in 417 invented calls, and 5920 in the level that uses the routine.
  So each file is checked **in the levels of its object types** (`tools/objtypes.py B6`), not only in the usual ones; types that random play does not reach are planted.
- A name stands for one thing in all of cfg/labels.d and cfg/ram.d together: `make disasm` refuses a name that is given twice. Routines carry a verb, variables none (renamed 2026-12-24: PushX, PushY, Request, RopeLeft, RopeRight, Companion, MountIcon, KongInFront are variables; the names of their routines: cfg/labels.d).
- "N of M instructions" in ccheck and the shares in tools/progress.py follow tables of states (`jmp (table,x)`) since 2026-12-24, 16:33. Before, an object's routine counted only up to that jump: old numbers for objects are too good in ccheck and too low in progress. THIN looks at the new count.

## Scenarios with RULE: what random play never reaches
cfg/scenarios.json: `"boss29": {"LEVEL": 29, "RIGHT": 1, "FRAMES": 9500, "RULE": "<Lua>"}`. The Lua runs after each logic frame of a level (tools/lua/rule.lua says what it has: n, b(), w(), pokeb(), pokew(), pad(), say(), state).
It runs in Mesen; tools/pclockstep.py then gives the program the same pads and the same writes and compares all memory; the replay in build/lockstep serves tools/ccheck.py --replays.
- `say()` each state that is reached: a run that is identical but never got there proves nothing. The result shows it as "reached", also when the level is left.
- Keep the Kongs alive: $1496 and $14E8 (frames that nothing can hurt them) = $80 every 40 frames. This is no part of the boss's logic.
- Write what a hit writes, not the state after next: boss29 sets what the beetle's hit sets, boss31 the eye's +3C.
- The write is not possible in the game at that moment perhaps; both sides make the same one.
- **Rebuild after 17:15 on 2026-12-24**: invented ("forced") calls start only when a level runs with its ground set ($1963), or at video frame 2600 without a level, and are spread over the run. Before, routines used their attempts up on an empty machine: old NODATA, FORCED and THIN counts are not comparable, and hidden FAILs come out (map_walk: 20 NODATA -> 6, 0 FAIL -> 2). Found by kongs.

## Scenario tku: replaced on 2026-12-24, and why
The first tku wrote $05D1 = $0102 and $0302. With it the program and Mesen2 parted at logic frame 8040 (VRAM), the original's logic stopped for good at logic frame 8272, the program's at 8061 (`cop` at $B4F13E).
**Why the two parted there (found at 17:55):** a DMA of 64 KiB (length 0) from bank $00 ran over the registers. On the console a transfer does not reach $21xx, $420B, $420C, $43xx over the A bus; the program read them, and reading $2139
counts the VRAM address on, so everything behind lay one word too far. Repaired in pc/src/bus.c (dma_bus_read, dma_bus_write). Differing bytes of VRAM at logic frame 8039: 49291 before, 2574 after. What is left comes from
addresses where nothing answers, mostly $xx04 and up in odd pages of $2300-$3FFF: probably Mesen2 answers there with the PPU's own last byte, which the console probably does not do. Not repaired, open. The scenario still FAILs, therefore, and was replaced because the game probably cannot make these values: the counters' table at $BBD4B9 (16-byte records: address, amount, maximum) has $05D1 with +1 and at most 5,
and the only other write found is $80936A, from the saved game. (Found by searching for the address; a write through another pointer would escape that. A damaged saved game was not looked at.) The new tku stays within 0-5.

## ASSUME in plain play (from 17:27 on 2026-12-24)
An ASSUME says what the game never does. ccheck throws invented states away that break one, so a wrong ASSUME hides exactly the case that the C has wrong (level 113: a surface that slopes down, "never happens").
Plain play (NATIVE=1) now prints each one that the game itself breaks, once for each place: `ASSUMED file:line frame n: condition`; tools/playcheck.py lists them as "ASSUME BROKEN in play" and fails, also when the play is identical.
What to do: find out what the game has there and write the C for it. Do not widen the condition until it is quiet.
- **Rebuild after 18:07 on 2026-12-24**: three of four invented calls of an object's routine (OBJ) get what the object loop hands over: a type's routine an object of that type in $70 and Y, its state * 2 in A and X; a Kong's state routine a Kong with its data, state * 4 (fit_object() in pc/src/native.c, rules found by kongs). enemies in level 54: 94 NODATA -> 49, 4 FAIL -> 6. No private native.c is needed for this any more.
- **Rebuild after 18:15 on 2026-12-24, and repeat runs with a high --fuzz**: an invented call could drive the sound CPU by a DMA; the game then waited for ever (at $B28262) and the rest of the run was never played, without a message. Found by things. Repaired in bbus_write(); ccheck now says "RUN BROKEN ... the play hangs". things_ride, level 113 seed 3, --fuzz 60 --samples 4000 --force 0: 10338 comparisons before, 35139 after; NODATA 13 -> 4, FAIL 0 -> 2. Older numbers from such runs may come from a cut play: PASS stays true for what was compared, NODATA, THIN and "0 FAIL" do not count.
- **LEAVE (from 18:35 on 2026-12-24)**: `NATIVE(0x..., name, LEAVE, results)` for routines that never return: the last act is leave_to(0x808003) (A = the mode's routine, X = its bank), leave_to(0x80803C) (A = the frame routine) or leave_to(0x808006) (the plain end of a frame). With it the frames of the modes can be written in C, too: $B38076, the 37 logic programs, the frames of the map.
  Tried with the coral reef's $B3B253 (build/scratch/kernel_try.c): 1177 whole frames compared, 1 differs ("the C reads the sound ports more often than the original at $B2825D", level 100 seed 3; open); playcheck identical.
- **Whole tours with the C in place (from 18:50 on 2026-12-24)**: `tools/playcheck.py --replays toj,levelw_died` or `--replays all` plays the scenarios of build/lockstep with everybody's C against the original's code, with all memory but the stack page. `tools/culprit.py <area|all> --replay tov` finds the routine. **Single levels are not enough**: load_level set the lives to 5 at each load, and 323 plays of 161 levels were identical with it, because each began with 5 lives. Plays that go from one level into another showed it (levelw_again81, levelw_exit2). A file is published only after playcheck over tours or replays that use it.
  Look at the exit code: a play that ends early is no "time limit" (tov: brk at $B97470).
- All 99 replays with everybody's C of 18:50: "84 of 99 plays identical, 69006 fingerprints, 20749021 calls of C, 2 places where the game itself breaks an ASSUME" (build/scratch/playtours.txt). Not identical: boss30, levelw_died, levelw_done,
  levelw_exit1, levelw_room, levelw_room5, thf, tkv, tkz, tok, tov; time limit of 400 s: talke, talkg, tky (a hang or slowness: not known yet); tkuold does not count (the replaced scenario; the original's code itself ends there).
  **That list is worth little**: replays slipped by accidental reads of the pad (docs/TRAPS.md, last entry); repaired at 19:03, repeated: build/scratch/playtours2.txt. Build again (`make pc`) before using --replays, an older program is refused.
- **Code the disassembly had as data (19:30)**: the tours run 1543 instructions the code/data log had not seen (`MISSED=1` makes the program list them). Tried with 43 entries in a private copy, build/scratch/dis: 98415 instructions (233288 bytes), ROM matches; read it there (build/scratch/dis/src/bank*.s).
  In the tree since 19:38 with more entries of the areas: 98533 instructions (233603 bytes). Still not decoded: $B2F9AE, the middle of an instruction (tov jumps there; open).
- **Leaving from the middle (19:56)**: an object can end the level inside of the objects' loop; the frame that called the loop is never returned to. original() saw no return and played on into the next frame ("the C reads the sound ports more often than the original at $B2825D",
  level 100 seed 3; cause found by scene and by sound). Now native.c jumps back to the outermost C routine that runs, the original's run ends at the kernel for every routine, and both must leave to the same place. A routine that returns on some ways and leaves on others is RTS/RTL and
  calls leave_to() last on those ways. The frame of that difference again: logic_coral "1 PASS ... 691 comparisons", 0 differences. In invented calls port 0 of the sound CPU answers with what was written to it.
- Tours, second run (C of 19:05): "96 of 110 plays identical, 75513 fingerprints, 20984896 calls of C" (build/scratch/playtours2.txt). Nine leave_*/levelw_* and tok: an extra read of $4218 in enemies.h, taken out; tov, talke, talkg, tky: scene's four results; tkuold does not count. All of them
  repeated singly since: identical. A complete run with one build: build/scratch/playtours3.txt.
- **Stricter comparison (20:13 on 2026-12-24)**: until now a C that forgets a write passed wherever the right value stood there already (shown by world: ground_room_1 without its two clearing writes, 872 real comparisons, 0 differences). Now native.c notes what the original writes
  without having read it before (its outcome cannot depend on what was there), and fills those bytes with junk before the C runs, in real and invented calls alike. The same fault now: "864 calls compared, 864 differences"; the right C: 0. The message says "NOT WRITTEN BY THE C: Wxxxx".
  Left out: the stack page, and for an object's routine its way back at $04F5. `NATIVE_CLEAN=1` switches it off to look for a cause; no result counts with it. **All PASS from before 20:13 have to be repeated.** An ASSUME at the head of a function that looks at such a byte fails now, rightly:
  the original does not look at it on that way; put the ASSUME where the value is used. WEAK now means that the routine writes nothing at all.
- Computed jumps (`jmp ($9E)`, an address pushed and taken by rts): cfg/computed_jumps.txt (made by world); ccheck and progress follow them. "N of N instructions" of the unpacker, the ground's shapes, bananas, camera zones were too good before.
- **c/sound.h and c/boot.h are published (20:35)**: load_song, play_song, queue_effect(voice << 8 | effect), play_effect(request) (reads and writes through cpu.db: set it to the caller's bank), play_effect_if_free, hold_effect, send_to_apu, set_sound_volume and others; reset_registers, clear_vram, new_game, spawn_screen_kong.
  Use them in place of original(0xB28...) when you touch a file anyway.
- **The outermost routine's own return, seen from inside of a call (21:10)**: original code that C calls may take the stack down to that C routine's caller and go on there (mostly with invented values: an object whose routine is no code). The original's side stopped there, the C's did not. native.c treats it as the C's return now
  (outer_back, outer_s). RunObjects $BBB8A5: 3331 differences in 97012 invented calls before (engine's run), 8 in 17666 after (levels 58, 149, --fuzz 20); all real calls equal. The 8 are open ("original() does not return", "brk executed").
