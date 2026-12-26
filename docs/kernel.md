# Kernel: $808000-$8090F3, $80CA45-$80CA6F
C: c/kernel.c. Start, frames, modes, pads and pause, random numbers, brightness, copies. $808003-$80808C are only jumps to the routines, for callers in other banks.

## A frame
The game has no main loop outside the NMI.
1. NMI $80CA49: saves registers, switches the picture off for the uploads, counts `$5A`, `jmp ($004A)` (FrameRoutine).
2. The frame routine sets the stack back to $01FF, sets `$4A` to $832B, counts `$00`, and goes to the mode with `jml [$004E]` (ModeRoutine).
   $808344 fades and counts the time in the level; $808362 only counts `$00`; $808370 also counts `$F4`/`$F6`; $8083CC (a play with a time limit: the ending with the cast) also watches `$F4` against $053D and $051D.
3. The mode ends with `jmp $808006`: the DMA for the sprites is made ready, `$4A` = `$4C` again, NMI allowed, `wai` at $80839A. The handler never returns.
While the logic runs, `$4A` = $832B: an NMI then only calls `[$0052]` (normally $808337: brightness) and returns. The picture stays, the logic goes on: that is the game's lag.

| to change | how |
|---|---|
| the mode | `lda #address; ldx #bank; jmp $808003` |
| mode and frame routine | `$4E`/`$50` = mode, A = frame routine, `jmp $80803C`; waits at $8083C0 |

Modes seen: $B284D6 logos and file menu (probably), $B48009 map, $808493 loads level `$C0` and goes on to $B38076, a level's frame: `$56` picks what is uploaded (table $B380AC), `$58` the logic (table $B3A62E).

## Levels
`$C0` = number. 0-160 exist; 161-255 stop in `brk` at $B30000 (tried 2026-12-24). Pictures of them show levels, bosses, shops and bonus rooms.
A new game shows the map first. LEVEL=n (tools/lua/random_input.lua, pc/src/main.c) puts n into `$C0` and $808493 into `$4E` when the map has loaded ($B4B179 is next) and `$0523` (demonstration) is 0;
rooms (kind 2, 80-160) go by way of level 41, because they have no song of their own. Why: docs/TRAPS.md.

## Pads and pause ($8089CA)
$04CA/$04CC held, $04CE/$04D0 new, $04D2/$04D4 released; $04D6-$04DC belong to the one who plays (TwoPlayerMode $04C4). A port without a pad is recognised by the 17th bit.
Pause: $05AF bit $0040, asked for by $05B1 bit $0010. Start ends it. Select leaves a level that has been won. **Hidden sequence** in any other level: hold L and R, then Select, B + Down, X + Up, Select; the level can then be left, too
(read in the code; not tried by playing).

## Random numbers, bag
$808C60: 32 bits in $02-$05, started with $3127/$3127. $808EBE draws numbers 0-15 from a bag ($06AF), each once before any comes again.

## Bugs of the original
- In a game of two, the "other pad" of the second player is read from the word behind his own: he gets what is new on pad 1 (held) and what was released on it (new).
- polar() takes only one of its two results as 0 when the length is negative.

## Development leftovers
`$0523` other than 0 and 1 records a demonstration to $FE8406, which is ROM on the cartridge ($808DFA).

## Checked by
`tools/ccheck.py kernel --levels 41,72,88 --frames 3000`: 16 PASS, 3 FORCED, 0 FAIL, 1 NODATA of 20; `tools/results.py kernel`: 0 of 20; `tools/playcheck.py --only kernel`: 6 of 6 plays identical, 2400 fingerprints.
NODATA: pause_sounds ($808B0B) waits for the sound CPU in invented calls and no run has paused yet. FORCED only (no real call in these runs): pause_menu, polar, play_demo_pad.
Not in C at that time: start ($8080C4-$808343), the switching of modes, the rest of the fade ($808550-$808658), $80865A-$808768, $80882A, $808EE6 (which demonstration comes next). Today: the last section.

## What the 20 routines were compared with (2026-12-24, 16:30; the stricter rules of tools/ccheck.py)
- `START_EVERY=200 tools/ccheck.py kernel --levels 41` (the game is paused again and again): 17 PASS, 1 FORCED, 2 THIN, 0 FAIL, 0 NODATA of 20 routines; 693 of 738 instructions.
- `tools/ccheck.py play_demo_pad --levels attract`: PASS, 1419 calls, 49 of 53 instructions.
- Open: `polar` $808D5A is FORCED (no play called it; all 84 instructions compared with invented values). `copy_to_vram` $8087E0 is THIN: only $8088AD and the calls after it use it, code that was never seen running.

## The next demonstration ($808EE6, c/kernel_demo.c)
The first routine in C that never returns (LEAVE: it ends in $80803C or $808003). `tools/ccheck.py next_demo --levels attract --fuzz 60`: "1 PASS ... 679 comparisons; 136 of 173 instructions run"; 3 real calls compared. Two planted faults
(the wrong ending; WholeMapPart 2 for 1) found. Never seen in play: the part of the map ($FFFE), the end of the round by $808E88, level $12 (MapFlags2 $1000).
The bag of numbers holds 16, or 32 in a bonus level (an object at $BBD085 sets $1F): the C had said 16 at most, found by the ASSUME check in plain play.

## What the 21 routines in C were compared with (2026-12-24, 18:25)
`START_EVERY=150 tools/ccheck.py kernel --levels attract,41,58 --seeds 3 --replays exitpause,talkj --fuzz 8`: "21 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 21 routines; 5 runs, 0 broken; 99981 comparisons; 874 of 911 instructions run".
Eight planted faults (run_fade, polar twice, play_demo_pad, read_pads, pause_menu, draw_from_bag, next_random): all found, that of pause_menu only by the scenario exitpause.
- exitpause: in the pause, with L and R held: Select, B + Down, Up + X, Select leaves the level (the list at $808C33). Against Mesen2: 3152 logic frames identical. A button of a pair that was let go before the second came does not count.
- Limits (ASSUME) that were wrong at first and found by real play: the bag's size (32 in bonus levels), the menu's step (5 while the buttons are still held).
- Not in C yet: the start $8080C4-$808343, $808550-$808658, $80865A-$808768, $80882A, the game's recording of demonstrations $808DFA.

## Y after the pads are read (2026-12-24)
$8089CA leaves Y alone, except when a pad reports bits that no pad has (0) and in a demonstration (Y = DemoPos). The map's cave uses the Y left over in the frame as the number of an animation (found by scene with the tour tov), so read_pads,
forget_missing_pads and play_demo_pad name Y as a result: "3 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 3 routines; 2 runs, 0 broken; 26669 comparisons; 230 of 232 instructions run". Without Y = DemoPos: 858 differences.

## Repeated with the stricter comparison (2026-12-24, 20:30)
native.c since 20:13 fills what the original writes without having read it with junk before the C runs (docs/PORT.md). `START_EVERY=300 tools/ccheck.py kernel --levels attract,53,3,58,100 --replays exitpause,levelw_died --seeds 3 --fuzz 30`:
"20 PASS, 0 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 21 routines; 7 runs, 0 broken; 304881 comparisons; 873 of 911 instructions run". THIN was copy_to_vram (other C calls it directly); alone: "1 PASS ... 345 comparisons; 10 of 10 instructions run".

## The machinery around a frame as C (2026-12-25): written and compared in a private copy, NOT in this tree yet
None of these routines returns, so the forms RTS, RTL, OBJ and LEAVE do not fit. ../dkc1 (docs/frames.md there) has two more, taken over with the same names: **GO** (ends at a `wai`, at the entry of the next GO
routine, and here also behind `jml [$004E]`, the jump into the mode) and **IRQ** (ends behind `jmp ($004A)` or `rti`). Compared: where the game goes on, all registers and flags, S, all memory and the hardware
writes; left out is only the stack that is free again. They need a change of pc/src/native.c, c/game.h, tools/stage.py and tools/results.py, which is the lead's to install. Until then the 195 bytes in bank $80 are the original's.

| piece | what it is | C (c/kernel_frames.c) |
|---|---|---|
| $808003, $808006, $80803C | jumps to $8083C3, $808384, $80839D for other banks | enter_set_mode, enter_end_frame, enter_set_frame_routine, GO |
| $808286-$8082EB | the middle of the start, reached by `pea $8285` and the `rts` of ClearVram | was C before: start_console (c/boot.c). The tool could not follow the pushed address; line `8081BF` in cfg/computed_jumps.txt |
| $80832B-$808336 | an NMI while the logic runs: calls `[$0052]`, takes the registers back, `rti` | nmi_while_logic_runs, IRQ |
| $808344, $808348 | frame with play time; $808344 fades first. $808348 is also entered by itself | frame_timed_with_fade, frame_timed, GO |
| $808362, $808370 | frame; frame that counts `$F4`/`$F6` | frame_plain, frame_of_screen, GO |
| $808384, $808387 | end of a frame with and without the DMA for the sprites; `wai` $80839A | end_frame, end_frame_same_sprites, GO |
| $80839D | another frame routine; `wai` $8083C0 | set_frame_routine, GO |
| $8083C3 | another mode, then $808384 | set_mode, GO |
| $8083CC-$808410 | frame of a play with a time limit | frame_with_time_limit, GO |
| $80CA45-$80CA6D | the NMI | nmi, IRQ |

`$52` can only be $808337, $B394FF or $B4C685 (eight places write it, all constants): an ASSUME of nmi_while_logic_runs.
Short checks in the private copy, `--fuzz 60 --timeout 400 --jobs 1`:
- `tools/ccheck.py kernel_frames --levels 58`: "8 PASS, 0 FORCED, 0 THIN, 3 WEAK, 0 FAIL, 3 NODATA of 14 routines; 1 runs, 0 broken; 67234 comparisons". WEAK are the three jumps: they change no memory, only the place is compared.
- the three without data and $80832B, `--replays attract,placesa,end_cast`: "4 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 4 routines; 3 runs, 0 broken; 37858 comparisons; 62 of 62 instructions run".
- `NATIVE_POISON=1 tools/playcheck.py --levels 58 --seeds 1 --replays m_save,end_cast`: "4 of 4 plays identical, 4160 fingerprints".
- One planted fault in each of the 14: found in all 14. One more, the read of $4211 left out in $80839D, was not found: the game uses no IRQ, so that read changes nothing that can be compared.
$80832B has few real calls (2 to 4 in a run): lag is rare. No long run was made.
