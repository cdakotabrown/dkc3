# Traps that cost time
## Code that is not this game's: leftovers of DKC2 in the ROM
Symptom: a routine is byte for byte the same as in DKC2 at the same address ($BEB82A, 32 bytes), but it reads DKC2's memory: the object being run from `$64`, its state from +$2E. Here these are `$70` and +$38.
Cause: unused space of this ROM still holds old contents of DKC2's ROM. Whole kilobytes are the same and never ran here: most of $B98000-$B99FFF and $B9C000-$B9DFFF, $BE8C00-$BE93FF, $BE9C00, $BEB800-$BEBFFF, much of
$BEEC00-$BEFBFF (compared in pieces of 12 bytes, 2026-12-24).
Do: do not list such places in cfg/entries.d or cfg/dispatchers.txt. "The same bytes as DKC2" counts only for code that runs here. `$BEB82A` is NOT in cfg/dispatchers.txt for this reason; three of the five calls to it
($BEEA8A, $BEEA98, $BEEB56) are not in DKC2 in this form, none has been seen running: open whether anything reaches them.
## The first logic frame is missing in the original's log
Cause: the first wait after reset runs in bank $00, not $80. Do: hook both addresses (tools/lua/lockstep.lua).

## Every tool stops with a strange error inside Python's own library
Cause: a file in tools/ had the name of a standard module (types.py, for a minute on 2026-12-24); the folder of a script comes first in Python's search. What to do: no names of standard modules in tools/.

## Level runs are "identical", but nothing is played in them
Symptom: `level:<n>` comparisons passed, yet the program loaded for ever: 0 to 64 logic frames of the level (2026-12-24, with the first varied input). Mesen2 hung at the same place, so both were equal.
Cause: LEVEL jumped from the file menu straight into a level. The sound of choosing a game (command 07 69) sends the sound driver astray about 75 frames later; in the game the map's own sound data arrive before that.
With the driver gone, the next upload ($B28489, `cpx $2140`) waits for ever. Found with APU_PORTS=<frame> (program) and the message "stopped by signal 15 at $..." that a time limit now prints.
What to do: LEVEL jumps when the map has loaded ($B4B179 is about to run). `tools/played.py` counts how many frames of a level were really played; run it after each change of input, jump or menu.
Look at the number of compared frames and at the lines "no logic frame in the original from ...", not only at OK.

## Lockstep: the pads of the program differ from the original's after some frame
Symptom (levels 29, 31, 34, 40): all memory is equal one frame before, then other pad values, sprites, random numbers. Cause: the probe, not the program. `lda $4217` as a word also reads $4218, and the program takes the next recorded pad value at
each read of $4218; tools/lua/lockstep.lua listened for that read only in banks $00 and $80, the code at $B69459 runs with DB = $B6. What to do: probes for hardware registers listen in all banks $00-$3F and $80-$BF.
Found by comparing a trace of one frame (make pc PC_DEFS=-DPC_TRACE, TRACE=from,to; tools/lua/trace.lua with FROM, TO).

## A read where nothing answers is not 0
Symptom: a branch of the original is never taken in the PC program, everything else is identical (a bear's sale; $1C4D stays 0). Cause: `bit $4000` where `bit #$4000` was meant, a bug of the original: on the console the last byte on the bus is read,
for an absolute operand the address's upper byte, so $4040; pc/src/bus.c gave 0. What to do: bus_read() and cpureg_read() end with the address's upper byte. Found by scene with a tour that reaches this step of the conversation; levels do not show it.

## Lockstep: "FAIL first difference at logic frame n", then "0 bytes differ"
Cause: Mesen's output had lost two lines (LS and TM of frame n-1; 1 log of 221), and the comparison went on one frame out of step. The byte list comes from a second run of Mesen, which was whole. What to do: tools/pclockstep.py counts the
lines (LOGEND says how many there must be) and makes such a log again. A lost line can only make a FAIL, not an OK.

## A waiting loop with `pgrep -f "text"` never ends
Its own command line holds the text. Wait for a line in the output file instead.

## A build that "works" although a file does not compile
`make -s ... | grep -E "error|warning"` in the background, and the program of before still lies there: native.c was published broken (16:28-16:37) and every build of the others stopped. What to do: look at make's own exit code and at the program's time;
tools/stage.py --publish now compiles what has changed and refuses it otherwise.

## VRAM is shifted by a word, WRAM is the same
Symptom: from some frame on tens of thousands of bytes of VRAM differ between Mesen2 and the program, all WRAM is equal; also with NATIVE=0. Cause: a very long DMA whose source runs over the registers of bank $00, seen only after states that the game
never has (a RULE that makes half an object; wheels' number $302). The program let DMA read $2139. What to do: transfers use dma_bus_read()/dma_bus_write() (pc/src/bus.c). And look first whether the scenario made an impossible state.
Not modelled: Mesen2 drops writes to VRAM outside vblank and forced blank (as the console does), the program makes them. No run so far has shown a difference by it.

## The same seed is another play in ccheck and in playcheck
Seen by kongs: seed 2 stays in the file menu in ccheck (RUN BROKEN), and plays the level in playcheck. The waits for a frame are counted differently (comparisons take console time). So a fault found with "level 27, seed 4" in one tool has to be looked for
with other seeds, or a replay, in the other. Read the "frames of the level were played" line.

## A replay slips although the C is right: accidental reads of the pad
Symptom: a replay with C in place differs from some frame on, ccheck finds nothing, the first different bytes look like pad values. Cause: the original reads products with 16-bit reads of $4217, which take $4218, the pad, along
($B59747, $B5F1F1, $B5F431, $B69459, $B6D482, $B6DCD1, $B6DCE0, $B6ED13, $B9A3AE, $B9A3D4, $B9E52E, $B9E53D). A replay gave out one pad value for each read of $4218; C that does not make such a read got all later values too early.
Found by enemies (button_follows_lift, which was right all the time). Now: the program tells the two kinds apart (bus.c, joy_side: at most 8 clocks after the read of $4217), tools/pads.py makes a copy of the replay without the
accidents and accepts it only if the original's code plays it with the same fingerprints; playcheck, ccheck, culprit use the copy. Proof: the old button_follows_lift, which failed in levelw_died, levelw_room, levelw_room5, gives
"3 of 3 plays identical" with it. C need not read the pad for the replay's sake.

## original() or leave_to() with an address in bank $00
Symptom: "brk executed at $800001" in the C side of a check, or a LEAVE routine that differs in K only. Cause: the reset runs in bank $00 (the vector has no bank), so its calls read as $00xxxx; the translated code exists once, under
$80xxxx, and an rts of it comes back into bank $80. kernel_end() matches pc | $800000, but run_c takes K from the address given to leave_to(). What to do: original() always with the $80 address; leave_to() with the bank the routine was
entered in (cpu.k << 16 | address) when the routine can run in bank $00. (Found by sound, 2026-12-24.)

## The sixth entry of a five-entry table is code
Symptom: the program runs an address that lies in the middle of an instruction ($B2F9AE in `adc $0012,y` at $B2F9AD), "goes on in step", and nothing in the disassembly jumps there.
Cause: a state number one above the table's last. Type $310 (a Kong in a screen of the map, $B2BF9A) has five entries at $B2BFB8. Its movement program counts the state up when he lands ($B9EB3D: 2 -> 3), but
when the player leaves the screen during the leap, the state is 4 by then ($B48661), and 4 becomes 5. The two bytes behind the table are the first ones of `ldx ActiveKong` and are taken as $F9AE.
What to do: the original does it, so the C has a `case 5` that does what those bytes do. Look for the caller with a list of the last addresses before the strange one; the last one was the dispatcher, with X = 2 * the state.
A `default: ASSUME(!"a state of the table")` is right only as long as plain play over the tours is quiet about it. Who counts a state up blindly (movement and animation programs do) does not know what it is.

## A file with 0 FAIL and almost no test (enemies, 2026-12-24)
Symptom: `enemies_carried` in the levels of its types: "0 PASS", 0 FAIL, 261 of 484 lines never run; a planted fault in the buzzer's "state 3 and struck" branch passed at `--fuzz 60`.
Cause: random play never meets those objects, or never in that state.
What to do: read `tools/ccov.py show -l` before believing a file's line, and plant what it lists (`PLANT_FIELDS=2FC@3:3C=20:3E=6E` plants the state, too). With the objects planted 24 lines were left.

## A check dies with "PermissionError ... dkc3_headless" and prints no summary (things, engine, 2026-12-24)
Cause: the program was rebuilt while a ccheck chain was using it. What to do: copy the program into the scratch folder and give the copy to `--exe` for every long run.
A replay that ends inside a hang of the original never ends in ccheck either: the run spins until its time limit.

## Differences only with an invented block below $0100 or on a table (engine, 2026-12-24)
Cause: the block overlaps the routine's own scratch, and the C reads a field after the write that the original read before it. What to do: read once into a local, or ASSUME, with its reason, that the block lies above the direct page.

## A difference with invented values that looks like another area's code (items, 2026-12-25)
Symptom: wrong animation, a scratch byte not written, hardware writes in another order.
Cause, three times: the C read something once that the original reads again or elsewhere: CurObject after a spawn or an away test, a table through a data bank that a callee changed, `lda $0632,x` through the bank's ROM when X is no level.
A fourth time it was the build's stale copy of another area's file. What to do: `make pc` again, then print both sides' values at the first differing write before blaming the callee.

## Three from scene (2026-12-25)
- An ASSUME "every object has its type's routine" passed in 65 of 66 tours and FAILed in whole play: the throwing game's ball (type $04DC) runs $BBD577. Run all replays before trusting an ASSUME.
- A routine is NODATA although it runs: its callers are C. Ask for it alone (NATIVE_ONLY), in rounds.
- "NOT WRITTEN BY THE C" with invented place numbers: `rom8(B4(x))` with x below $8000 is low memory, not ROM. Use `mem8`.

## C that only calls original() FAILs rarely under --fuzz (anims, 2026-12-25)
Cause: the nested code reads the stack through an invented pointer, and original() leaves another return address there than the original's `jsl`. Look at STATE for a pointer field of $01xx.
Also: NATIVE names are global across areas (items.h and kong_calls.h both had free_picture_of and cannot be included together).

## An ASSUME on a mode number or a table index (sound, 2026-12-25)
`ASSUME(TitlePart <= 3)` said "nothing sets 4"; the ending sets it, and the play with the C stood still. Such an ASSUME is only as good as the replays played with the C in place:
run tools/playcheck.py over the endings, and read the "ASSUMED" lines of the program's own output when a play hits its time limit.

## rom16(table + index) when the index can leave the table (world, 2026-12-25)
`lda $EEC9,x` goes on into the next bank, and at $B82000 nothing answers (the bus gives the address's upper byte). Use `mem16`.
A picture number is only an offset: an ASSUME "a real picture" hid three faults. For sets, the original's X at "brings tiles?" is the table index, not the number.

## Four from scene (2026-12-25)
- "S:x/x+2" in a comparison: an uncounted `jsr` above a leave that is not local (make_area_0: the objects run inside `jsr $B4C4C1`, one of them ends the frame). Not an impossible state.
- The palette loader ($BB8E38/$BB8E53) leaves the data bank $8E after a tinted palette (bit 3 or 14 of $0775).
- An ASSUME at a routine's head reads the comparison's junk where the original writes before it reads: put it where the value is used.
- ccheck and playcheck play build/lockstep/pads/<name>.replay; the `_1.replay` with REPLAY_PADS=1 plays other inputs.

## A FAIL once in a million invented samples (world, 2026-12-25)
It is usually the original reading memory that it is writing itself. Symptom: sprites at other places or other counts, only at `--fuzz`, one difference per run. Causes found: a picture whose data lies on the direct-page scratch
that its own head is copied to (copy in the original's units, words); a picture that reaches the stack page (return addresses, which the C does not have: ASSUME with that reason); a loop that tests at its end, with `sep #$10`
inside cutting a 16-bit index. What to do: print the picture's address and the sprite slot of the failing sample (NATIVE_STATE=1, NATIVE_SEED = 1000 + level), then look at which bytes the routine itself writes below $0200.

## Four from sound (2026-12-25)
- An ASSUME protects only where the C is entered: if another area's C calls original() on your routine, your ASSUME does not act. Symptom: rare differences in the caller's invented calls.
- `lda long,x` crosses the bank: `rom8(table + x)` is wrong for a far x; behind the ROM lie memory and registers.
- A RULE's `n` counts from the game's start, not from the level's.
- tools/pclockstep.py writes build/lockstep/<name>_1.replay; ccheck and playcheck read build/lockstep/pads/<name>.replay.

## Three from parity (2026-12-25)
- tools/check_video.py hung to its time limit on RULE scenarios: a string was put into Lua with `'"%s"'` and Mesen2 could not read it. Use `json.dumps`.
- A test taken from a sister project passes or fails for that game's reasons (pad columns read DKC2's addresses; "another edition" was built with this ROM's own version byte). Check every address and tick count against this ROM.
- A pointer into unmapped memory gives the last bus byte in Mesen2, and a DMA from there the opcode after the write to $420B. Symptom: low WRAM differing only in states the game hardly makes.

## A branch after `ldy #imm` (enemies, 2026-12-25)
It tests the flags of the load, not of the `asl` before it ($B6A564: the Koin always uses animation $213).
Several agents append to cfg/scenarios.json: look that an entry has not gained a trailing comma.

## Three from assets (2026-12-25)
- A `-D` macro on a function (`-Ddma_bus_read(ea)=...`) also rewrites its declaration in the header: "unknown type name". Patch a copy of the source instead.
- A probe that prints a text line for each byte read makes 96 000 lines a play and is slower to parse than to play: write binary records.
- A sound block's word count is often two words more than the block holds, and the sample pointer table ($EE078A) has 196 entries, not 256. Lengths taken from the game's own numbers must end where the next known thing begins.

## A LEVEL jump into a room that plays tunes of a song it never loads (things, 2026-12-25)
Level 77 (the sideshow) asks for tunes of song 9, which the booths' screen loads. After a LEVEL jump the map's song is in the sound memory; the tune asked for is garbage and the game waits for ever in $B28485; Mesen2 does the same.
Look at $08 and at the sound memory's $1312 before blaming the program, and enter such rooms through their screen (TOUR `s2`).
Also: an ASSUME that an "object pointer" holds 0 or an object needs a play of every level kind first ($1B63, level 113).

## Three from runtime (2026-12-25)
- build/pc/gen is shared: a trial of tools/recomp.py needs its own output folder (RECOMP_OUT), or every agent builds with it.
- A scenario's POKE by video frame is not a game moment once C is in place (C takes no console time): a "culprit" may be innocent (th_bird, reset_registers). Use RPOKE, which counts pad reads.
- Slow-ROM timing ($420D) shows only when the game has gone astray.

## Two from assets' second round (2026-12-25)
- A table of offsets whose entry is 0 is no entry: read as one, it makes the table itself look like a record (tile set 24 gave a "block" at $C8B600 with an unknown way of packing).
- A packer need not go through the data once: the makers' goes in passes by kind of command; models of one pass from left to right stop at about 80 % of its commands however they are tuned.

## A frame routine never gets its button in ccheck (menu, 2026-12-25)
Symptom: the branch where a button ends a screen is never compared, whatever the seed; a fault planted there passes; helpers reached after a button are FORCED in a file-alone run.
Cause: the pad register is not fed from the replay during a compared call (pc/src/bus.c, joy_read_hook). Until that is repaired: enter the routines alone so the frame stays the original's, and trust playcheck for the frame itself.

## A stale register behind a direct C call (kongs, 2026-12-25)
A C function of another area called directly leaves cpu.a/x/y alone where its NATIVE line sets them after the call. Code that then reads `cpu.x` gets whatever the outer routine was entered with (move_with_current: the Kong's speed went to $8A).
Real play shows it only where that path runs: here water with a current ($0507), which no level in the lists had; 323 single-level plays were identical. Grep every read of `cpu.[axy]` behind a direct call, and check each file in a level of each water kind (table $BBB7BC).

## INTERPRET=1 plays nothing (release, 2026-12-25)
"no frame of logic since video frame 0": the interpreter never calls hook_logic_done; only translated code does. Adding the hook by live address still loses the first logic frame, because after reset the game runs in bank $00
and the hook addresses are $80xxxx: compare by rom_key() or the canonical address. Also: build/disasm.json can be older than cfg/; a fresh `make disasm` gives the present count.

## mem16 is not enough where nothing answers (world, 2026-12-25)
Symptom: one difference at `--fuzz 60` with an invented pointer or index, often a loop that ends at once in the original and runs on in the C.
Cause: the original gets the last byte its instruction put on the bus: the operand's upper byte for `lda abs,x`, the pointer's bank byte for `lda [dp],y`, and that byte twice for a word.
What to do: the C sets `snes.open_bus` to that byte before the read (c/world_leave.c, wall_word() in c/world_load.c, word_after() in c/object.h).

## Mesen2 runs with its defaults and nobody notices (tests, 2026-12-25)
Symptom: on a computer where Mesen2 was never started, tools/mesen.py stops ("no Mesen settings yet"); with a small settings file the battery memory differed from run to run.
Cause: tools/mesen.py wrote "RecentFiles": [] when the key was absent; Mesen2 then drops the whole settings file silently (leaves settings.<date>.bak) and runs with its defaults.
What to do: mesen.py starts from {"Snes": {"Port1": {}, "Port2": {}}} when there are no settings and touches RecentFiles only if it is there. On the board for the sisters.

## The bus byte, instruction by instruction; and three more of the checks (restother, 2026-12-25)
- Where nothing answers, a read returns the instruction's last bus byte: `abs,x` the operand's high byte; `long,x` the operand's bank; `[dp],y` the pointer's bank; `(dp)` the pointer's high byte; `dp,x` the operand.
  C that starts a DMA from such a place must set `snes.next_op` first.
- "All instructions run" does not prove the C was compared: an ASSUME can throw every state away. Plant a state and invert the answer.
- A bare `rtl` as NATIVE must name every register and flag.
- A copied tools/recomp.py newer than its stamp regenerates the shared build/pc/gen: private builds copy the stamp too.

## original() on a routine that is already C; a loop ended by rtl (restb8, 2026-12-25)
- `original()` on a routine that is already readable C drops that C's ASSUMEs: invented values then look like faults of the caller ("brk executed", bytes that are no code). Call the C.
- An object routine that ends the objects' loop with `rtl` (Kong state $4E) works with one area's C and breaks once the loop and its caller are both C ("cpu_fail: stp executed at $128832", replay k_fly32).
  Only a play with everybody's C shows it. Here: end_objects_loop()/last_turn() in c/engine.h.
- One ccheck run that hits its time limit is printed as two "RUN BROKEN" lines; boss33 needs `--timeout 1400`.

## C that the count calls "the original's"; a cause believed too early (kernelrest, 2026-12-25)
- A jump table whose first word is empty, and a `pea` taken by an `rts`, stop tools/ccheck.py's walk: C looks like the original's in tools/progress.py. A line in cfg/computed_jumps.txt, not new C.
- A documented cause of a rare FAIL is planted again before it is believed: the door $BB85C1 gave 0 fails with seed 1 and 266 with seed 2, and the cause was an invented block pointer in the stack page, not the one written down.
- `make pc AREA=<area>` takes c/game.h and pc/src from build/good: a change of the lead's files needs a build without AREA, then `make publish AREA=lead` before the area's.

## A planted fault in the sound chip that nobody sees (lead, 2026-12-25)
`tools/pclockstep.py --apu 1` looks once per video frame, about every 534 samples. A fault that moves a volume step by a few samples (slow rates: 1536 -> 1535, 640 -> 639) falls between two looks and passes;
rate 28 (4 -> 5) is found in attract. Before calling the comparison blind, or a chip right, compare the program's own APU_LOG lines with and without the fault.

## Readable C that no play ever calls (checkers2 and lead, 2026-12-25)
The translated code asks for the C only at places that have a label. Five NATIVE lines ($B9A5E3, $BED4B9, $BED843, $BEDECA, $80805A) had none: begun through an address the game stores, or never seen as a target.
`tools/progress.py` counted them as C, invented calls compared them, and every play ran the original there. Cure: a name in `cfg/labels.d`, `make disasm`. Test: every address of a NATIVE line is in the labels of build/disasm.json.

## A condition that hides the routine from the invented calls (lead, 2026-12-25)
After `ASSUME(Tmp1E >= 0x8000)` the FAIL of $B38609 was gone in level 104, and so was every invented call that did anything ("0 changed something"): that level has no waterfall. A repair by ASSUME counts only with a run in which the routine
really works (here levels 125 and 56: 1 PASS, 71 of 71 instructions).

## Our own test code met the menu's HDMA (lead, 2026-12-31)
Symptom: `tools/check_bus.py`, part dma: 132 bytes of video memory differ, scattered, two frames in; each half of the code alone was identical. Cause (from the cure and the look of the bytes, not traced instruction by
instruction): the file menu's HDMA goes on while our code runs; when the code is long enough to leave the blank, HDMA changes a transfer's length and the picture goes on, and Mesen2 drops writes to video memory outside of the
blank, which the program does not model (docs/TODO.md). Cure: `stz $420C` at the head. Code of our own switches off everything the game left running.

## A copied build folder that is compiled anew (lead, 2026-12-31)
`gen` and `obj` alone are not enough: the objects also hang on the staged headers in `s`. `cp -rp build/pc <folder>` (all of it, with its times): 1.4 s instead of more than two minutes.

## The table of asset places came out differently where a sister's ROM could be read (2027-01-01)
Symptom: `tools/check_start.py` in the main tree: "FAIL: 7 of 9 parts; failed: table, same", while the same files passed in a private tree two folders deeper.
Cause: tools/assets_account.py compares unidentified bytes with ../dkc2's ROM when it is there and cuts them into more stretches; tools/assets_extract.py wrote one place for each stretch, so the list and pc/src/assets_table.h
depended on the folder the tool ran in. Remedy: touching stretches of one file are one place (tools/assets_extract.py). What to do: a generated file that is checked in must come out the same in a checkout elsewhere;
try the generator from a copy that cannot see the sisters. Also: `tools/asset_files.py` without `--check` WRITES pc/src/assets_table.h.
