# Parity: does the PC program do what the original does?
Area `parity`: no code of the game. Tools: tools/pclockstep.py (compares; the lead's), tools/lua/lockstep.lua (the original's side in Mesen2), tools/lua/steps.lua (plays a scenario with buttons),
tools/lua/rule.lua and writes.lua (scenarios that write into memory), cfg/scenarios.json (the scenarios), tools/check_video.py (pictures), tools/check_window.py (the program with a window, without a display).

    python3 tools/pclockstep.py --scenario m_save,m_load,level:27 --jobs 2 --exe build/<area>/dkc3_headless

## What is compared
Mesen2 runs the ROM. The pads that the game read are written down and given to the program, read for read. A *logic frame* ends at the instruction before a `wai` (build/logic_done.json). At each:

| what | how often |
|---|---|
| $7E0000-$7E1FFF, with the stack | every logic frame |
| $7E2000-$7FFFFF, VRAM, CGRAM, OAM, all 2 KiB of battery memory | every 30th logic frame |
| line, clock and video frame at which the logic was done ("beam") | every logic frame |

**Nothing is left out** of these in any run below. "OK n logic frames identical (m of all memory)": m = how often the second row was compared.
The program is the translated code without the readable C (`--parity`). The reference is Mesen2, not a console.

A scenario with STEPS must reach its last step, and each `want` in it must be true, otherwise it FAILs. `say` marks what was reached; the result prints it.
Scenarios that begin with `SRAM_FROM` start from power-on with the battery memory that another scenario left: that is the "switch off, switch on" of saving.

## Played or written?
| scenarios | how |
|---|---|
| `m_*` (file menu, saving) | **played**: only buttons, from power-on. `m_damaged`, `m_unmarked`: the battery memory handed over at power-on has one byte changed (`spoil` in the scenario before), nothing is written while the game runs |
| `leave_*` (area world) | a level is entered by LEVEL (a write: `$C0` and the mode, when the map is about to run) and played with random pads; 400 logic frames later **written**: `$195B`, `$05AF`, `$04EC` and what the case needs |
| `fr_*` | the lead's and scene's tours and levels with `$06D6 = 1` **written** at the start of every frame; French chosen with buttons is `m_options`, `m_french`, `m_frload` |
| `end_*` | as `leave_done23...`: level 35 ($23) **written** as done; from there no button |
| `two_*`, `end_played`, `end_contest` | the game is made with buttons (panel, names; the second name with pad 2); the level by LEVEL (a write); ways out by `leave` (writes), except two_contest's first one, which is played |

## The steps (tools/lua/steps.lua)
From ../dkc2, adapted: the map's tour and `win` are gone (that game's addresses); `leave` writes what this game's ways out write (docs/world.md); new: conditions and `show` on the battery memory (`s66=52`),
`remember A` / `changed A` (wait until a word is another one), `spoil A` (the battery memory handed on to the next scenario has bit 6 of that byte turned over; this run itself is not touched).

## The file menu, as the scenarios found it
Title $B28E05 -> Start -> $808045 -> $809586 (the menu's frame). `$1C37` cursor (0-2 files, 3 copy, 4 erase, 5 stereo/mono, 6 language), `$1C3B` task (7 erase: which, $A copy: from, $D copy: to), `$1C35` flags
($4000 input locked, $1000 the players' panel, $0080 name). Names from area menu; seen to hold in the runs.
- Start on an empty file: panel (1 player / team / contest), Start, name, Start twice: the game begins, mode $B48009. **The file is written at once** (mark $52 at +4), and again before the cave's choice appears
  (its sum differs then). The Kongs walk into the cave (screen 0) by themselves. Coming back: three texts, then LEAVE / SAVE; SAVE writes the same bytes again (`$1C35` bit $0800 while the picture of the file shows).
  So that the choice SAVE itself writes is seen only by that bit: nothing in the file had changed in between.
- Start on a used file: straight to the map ($B4B179).
- Stereo and language are changed with Up or Down on them, not with B. `$B06009`, `$B06008`; `$06D6` follows at once.
- Copy onto a used file is refused (task stays $D); erase of an empty file is refused and locks the input for a while (task stays 7).
- **An erased file and a damaged file have only their sum word (+0) set to 0**; the mark stays. The menu does that to a file whose sums are wrong as soon as it shows it (`m_damaged`: byte $70 changed -> `$B06062` = 0 at the menu).
- With byte $0A of the mark ("iRAR", from area menu) changed, the mark is whole again at the menu and file 1 is still there.
- Left alone, the menu gives up after $0E10 frames (`m_idle`: left at logic frame 4762).

## Results
As printed by `tools/pclockstep.py`, seed 1, the translated program without the readable C. The program was the lead's build (build/lead/dkc3_headless) of 18:59 for `leave_*`, `m_*` except m_erase and m_damaged,
and of 19:41 (after the disassembly with 98533 instructions) for the rest; my own folder build/parity never finished compiling on the loaded machine. Long lines are cut here ("...").

### 1. Leaving a level (area world's scenarios; the other 11 were run by world: all OK)
    leave_over     seed 1: OK   3341 logic frames identical (111 of all memory) | beam identical | reached: 1696: mode B38076 after 808493; 2096: left on purpose; 2097: mode B48000 after B38076
    leave_tomap    seed 1: OK   2935 logic frames identical (97 of all memory) | beam identical | reached: 1696: mode B38076 after 808493; 2096: left on purpose; 2097: mode B48009 after B38076
    leave_room     seed 1: OK   3221 logic frames identical (107 of all memory) | beam identical | reached: 1697: mode B38076 after 808493; 2097: left on purpose; 2098: mode 808493 after B38076; 2099: mode B38076 after 808493
    leave_roomban  seed 1: OK   3026 logic frames identical (100 of all memory) | beam identical | reached: 1697: mode B38076 after 808493; 2097: left on purpose; 2098: mode 808493 after B38076; 2099: mode B38076 after 808493; 2689: mode B48009 after B38076 | no logic frame in the original from video frame 3934 to the end at 4000, and none in the program (loading, or it hangs)
    leave_room5    seed 1: OK   3005 logic frames identical (100 of all memory) | beam identical | reached: 1697: mode B38076 after 808493; 2097: left on purpose; 2098: mode B48009 after B38076
    leave_room6    seed 1: OK   3172 logic frames identical (105 of all memory) | beam identical | reached: 1696: mode B38076 after 808493; 2096: left on purpose; 2097: mode 808493 after B38076; 2098: mode B38076 after 808493; 2889: mode B48009 after B38076
    leave_demo     seed 1: OK   3300 logic frames identical (110 of all memory) | beam identical | reached: 1696: mode B38076 after 808493; 2096: left on purpose; 2098: mode 80803F after B38076

### 2. Saving, the file menu (played)
    (first try) m_save seed 1: FAIL the scenario did not get to its end: STEPFAIL 1460 step 33: want s66!=52 | reached: 1192 say menu; 1245 say players; 1265 say name; 1460 say new game
    m_options      seed 1: OK   1698 logic frames identical (56 of all memory) | beam identical | reached: 1192 say menu; 1306 say mono; 1355 say stereo; 1425 say french; 1494 say english
    m_save         seed 1: OK   3411 logic frames identical (113 of all memory) | beam identical | reached: 1192 say menu; 1245 say players; 1265 say name; 1460 say new game; 1798 say cave; 3045 say file written; 3051 say save chosen; 3411 say map
    m_french       seed 1: OK   3671 logic frames identical (122 of all memory) | beam identical | reached: 1192 say menu; 1327 say french; 1504 say players; 1524 say name; 1720 say new game; 2058 say cave; 3305 say file written; 3311 say save chosen; 3671 say map
    m_load         seed 1: OK   2044 logic frames identical (68 of all memory) | beam identical | reached: 1192 say menu; 1257 say loaded; 1412 say cave; 1984 say map
    m_copy         seed 1: OK   1819 logic frames identical (60 of all memory) | beam identical | reached: 1192 say menu; 1379 say copied to 2; 1650 say copy onto a used file
    m_totals       seed 1: OK   1514 logic frames identical (50 of all memory) | beam identical | reached: 1192 say menu; 1223 say totals; 1454 say menu again
    m_frload       seed 1: OK   2086 logic frames identical (69 of all memory) | beam identical | reached: 1192 say menu; 1299 say loaded; 1454 say cave; 2026 say map
    m_spoiled      seed 1: OK   3411 logic frames identical (113 of all memory) | beam identical | reached: 1192 say menu; 1245 say players; 1265 say name; 1460 say new game; 1798 say cave; 3045 say file written; 3051 say save chosen; 3411 say map
    m_nomark       seed 1: OK   3411 logic frames identical (113 of all memory) | beam identical | reached: 1192 say menu; 1245 say players; 1265 say name; 1460 say new game; 1798 say cave; 3045 say file written; 3051 say save chosen; 3411 say map
    m_load2        seed 1: OK   1478 logic frames identical (49 of all memory) | beam identical | reached: 1192 say menu; 1278 say file 2 loaded
    m_erase        seed 1: FAIL the scenario did not get to its end: STEPFAIL 2112 step 37: until s2F0!=52 600 | reached: 1192 say menu; 1400 say erase of an empty file
    m_damaged      seed 1: OK   1721 logic frames identical (57 of all memory) | beam identical | reached: 1192 say menu; 1305 say players; 1325 say name; 1520 say new game
    m_unmarked     seed 1: OK   1394 logic frames identical (46 of all memory) | beam identical | reached: 1192 say menu
    m_idle         seed 1: OK   5162 logic frames identical (172 of all memory) | beam identical | reached: 1192 say menu; 4762 say left the menu
    m_erase        seed 1: OK   1615 logic frames identical (53 of all memory) | beam identical | reached: 1192 say menu; 1400 say erase of an empty file; 1511 say file 2 erased
    m_damaged      seed 1: OK   1720 logic frames identical (57 of all memory) | beam identical | reached: 1192 say menu; 1192 say the damaged file is cleared; 1305 say players; 1325 say name; 1520 say new game

The FAIL lines above are scenarios that did not do what I had meant, and were changed: `m_save` first wanted the file to be empty until the cave (it is written at once), then waited for the sum to change at SAVE
(it does not); `m_erase` waited for the mark to go (only the sum is cleared). Their last lines are the OK ones.

### 3. French
    fr_talka       seed 1: OK   7916 logic frames identical (263 of all memory) | beam identical
    fr_talkb       seed 1: OK   8668 logic frames identical (288 of all memory) | beam identical
    fr_talke       seed 1: OK   9127 logic frames identical (304 of all memory) | beam identical
    fr_talkf       seed 1: OK   8502 logic frames identical (283 of all memory) | beam identical
    fr_placesa     seed 1: OK   5901 logic frames identical (196 of all memory) | beam identical
    fr_bearsa      seed 1: OK   4046 logic frames identical (134 of all memory) | beam identical | no logic frame in the original from video frame 6017 to the end at 6086, and none in the program (loading, or it hangs)
    fr_areasa      seed 1: OK   4805 logic frames identical (160 of all memory) | beam identical | no logic frame in the original from video frame 7435 to the end at 7490, and none in the program (loading, or it hangs)
    fr_level:80    seed 1: OK   3163 logic frames identical (105 of all memory) | beam identical
    fr_level:81    seed 1: OK   3311 logic frames identical (110 of all memory) | beam identical
    fr_level:37    seed 1: OK   3176 logic frames identical (105 of all memory) | beam identical
    fr_level:29    seed 1: OK   3372 logic frames identical (112 of all memory) | beam identical
    fr_level:100   seed 1: OK   3179 logic frames identical (105 of all memory) | beam identical

In every one of them low memory differs from the English run of the same tour or level from the first logic frame on (`$06D6`). Whether a text was on the screen was looked at only in the cave (`m_french`, by pictures of an
earlier try in English; the French picture was not looked at).

### 4. The endings
    end_cast       seed 1: OK   25194 logic frames identical (839 of all memory) | beam identical | reached: 1696: mode B38076 after 808493; 2096: left as done, no button from here; 2097: mode 808051 after B38076; 2760: mode B38076 after 808493; 2977: mode 80B2C8 after B38076; 2979: mode B38076 after 808493; 3186: mode 80B2C8 after B38076; 3188: mode B38076 after 808493; 3402: mode 80B2C8 after B38076 ...
    end_turns      seed 1: OK   39328 logic frames identical (1310 of all memory) | beam identical | reached: 1696: mode B38076 after 808493; 2096: left as done, no button from here; 2097: mode 808084 after B38076
    end_again      seed 1: OK   25194 logic frames identical (839 of all memory) | beam identical | reached: 1696: mode B38076 after 808493; 2096: left as done, no button from here; 2097: mode 808051 after B38076; 2760: mode B38076 after 808493; 2977: mode 80B2C8 after B38076; 2979: mode B38076 after 808493; 3186: mode 80B2C8 after B38076; 3188: mode B38076 after 808493; 3402: mode 80B2C8 after B38076 ...

`end_cast`, `end_again`: mode $808051, then the cast ($80B2C8 and one demonstration level after the other until logic frame 19298), $80B33D, then $B293EF, which stays (seen with buttons: Start, Start, B, Start change nothing in 2000 frames).
`end_turns` (`$04C4 = 2` written into a game for one player): mode $808084 and nothing after it in 37000 logic frames: the screen before the cast waits. Not pressed there yet.
The best times ($80B593 with `$BA` 0 or 2) were not reached by any of them: `$BA` was 4 at the end.

### 5. Two players, and the ending with buttons (2026-12-25)
    python3 tools/pclockstep.py --scenario two_team:40,end_played --jobs 2 --exe build/scratch/parity/exe      (all published C of 01:34, built with AREA=kernel)
    two_team:40    seed 1: OK   6350 logic frames identical (211 of all memory) | beam identical | reached: 1192 say menu; 1286 say name; 1418 say name 2; 1511 say level; 2712 say exit 1 written; 3349 say next level; 4050 say done written; 5450 say life lost written
    end_played     seed 1: OK   21285 logic frames identical (709 of all memory) | beam identical | reached: 1192 say menu; 1265 say name; 1358 say level; 18961 say cast over; 19261 say the last screen; 21285 say it stays
    2 of 2 runs identical
    python3 tools/pclockstep.py --scenario two_contest,end_contest --jobs 1 --exe build/scratch/parity/exe
    two_contest    seed 1: OK   4961 logic frames identical (165 of all memory) | beam identical | reached: 1192 say menu; 1307 say name; 1439 say name 2; 1532 say level; 1861 say level left by play, a life lost; 2293 say cave, player 2's turn; 2929 say map; 2960 say level, the other player; 3861 say done written
    end_contest    seed 1: OK   20165 logic frames identical (672 of all memory) | beam identical | reached: 1192 say menu; 1307 say name; 1439 say name 2; 1532 say level; 2333 say the screen before the cast; 19565 say cast over
    2 of 2 runs identical

`two_contest` was repaired (the scenario's fault, no difference): random pads never lose a life in level 29 within 12000 frames. It now starts in level 45, where they do after 329 frames (`$195B` = $FFFF, wanted by the scenario;
levels 37, 38, 39, 42-46 do, 0, 40, 47-49 not within 4000). What follows is not the map but the cave again, with `$04C6` = 1 (player 2's turn): his game is new, too. B of **pad 2** leaves the cave (pad 1 was not tried there).
Then level 29 by a write, for player 2, random pads for 900 frames, done by a write.
`end_played`: after the cast the screen $B293EF stays through Start, Start, B, Start (2000 frames). `end_contest`: a game by turns shows mode $808084 before the cast; Start of pad 1, Start of pad 2 and B were pressed there, the cast ran to its end ($80B33D).
Which of the three buttons ended the screen was not looked at.

### 6. Level 27, seed 1, stands still: the original does the same (2026-12-25)
`LEVEL=27 SEED=1 RIGHT=1 FRAMES=4200 LEVEL_LOG=1 build/scratch/parity/exe --enhanced <rom>`: "MODE $808493 from video frame 3448, logic frame 3271", "LOGIC last in video frame 3448 of 4200"; with HASH_EVERY=10 NATIVE=0 (playcheck's way):
"stopped by signal 15 at $B28485, video frame 9094, logic frame 3272, S=01EB, mode $808493". No readable C is in play there (NATIVE=0).
- **What is loaded:** `DUMP_AT=3271`: `$C0` = 0, `$195B` = 0, `$04E6` = 0, `$04E8` = 0. Level 27 is of kind 6 (first word of its record in bank $FD; kinds: 26-28 are 6, 77 is 5, 80-160 are 2). Kinds 2 and 6 go back to the level
  in `$04E6` when they are left (docs/world.md); a jump by LEVEL from the map never set it, so **level 0** is loaded. The random pads of this seed reach the room's end; Mesen's own play of level 27 seed 1 (other moments of the same
  buttons, since the program without the console's timing does not lag) does not, and goes on.
- **The sound CPU:** `APU_PORTS`: the last commands (word, number in port 0) are $04FB/62, $00FE/63, $00FA/64, $074D/65 at video frames 3620-3628 (parity mode), all answered by a sound CPU inside $0696-$07B0. At frame 3919
  $00FF/66 is sent at $B2825D with the sound CPU at $AC5F; it is never answered, and $B28489 (`cpx $2140`) waits for 66 for ever.
- **The same buttons in Mesen2:** a private copy of the program (bus.c with one line more, build/scratch/parity/l27/exe_j) wrote the pad value of each read of $4218: 4261 reads. Mesen got exactly these, read for read
  (build/scratch/parity/l27/padfeed.lua: read callbacks on $4218/$4219 give the list's values; run_mesen.py), with LEVEL=27 and lockstep.lua behind it. The program in parity mode got them as a replay.
  Result: **3271 logic frames, the fingerprint of $0000-$1FFF equal in all 3271** (the last: 76C52847 on both sides), the mode becomes $808493 at Mesen's video frame 3836 (program 3834, whose counter ticks at
  line 0, not 225), and from then to the end at frame 5000 Mesen is at $B2848A-$B2848E with `$C0` = 0 and no further read of the pad. Only low memory was compared in this run (no VRAM, no beam).
  **So the original stands still there, too.** It is not a fault of the program or of the C; it is what the game does in a state that only LEVEL makes (a room of kind 6 entered from the map).
- **The won sideshow (things: th_sidewon)**: scenario `par_sidehang` (th_sidewon's rule without its last line, which holds the level): "HANG 3244 logic frames identical, then | ... 3244: mode B48000 after B38076 | no logic frame in
  the original from video frame 3800 to the end at 5200, and none in the program". The program with that replay: "stopped by signal 15 at $B28485 ... logic frame 3244, mode $B48000"; the last commands $02FB/75, $00FE/76,
  $00FA/77 (frames 3294-3301), then $00FF/78 at frame 3855 with the sound CPU at $0034, never answered. **The same picture**: after $FE and $FA the sound CPU has left its driver when $FF is sent. Level 77 is of kind 5.
  Probably the same cause: these kinds have no sound data of their own and are entered here with the map's. Not proven: no run entered them the game's way (from a level, with `$04E6` set); what $FE and $FA ask of the driver was not looked up.
- For the lead: LEVEL (tools/lua/random_input.lua, pc/src/main.c) goes by way of level 41 for kind 2 only. Kinds 5 and 6 (levels 26-28, 77) need the same or a level to come back to, or their plays end in this wait when the room is left.

### 7. Every replay of build/lockstep with everybody's published C in place (2026-12-25, 01:36-02:08)
The program: build/scratch/parity/exe = `nice make -s -j2 pc PCB=build/parity AREA=kernel` at 01:34 (AREA=parity is refused: "stage.py: no area parity in cfg/owners.txt"; kernel's files in the tree are the published ones byte for byte,
so this is build/good and nothing else). Published C of 01:25 and before; what the areas published later is not in it.

    NATIVE_POISON=1 python3 tools/playcheck.py --exe build/scratch/parity/exe --replays <12 names> --jobs 1 --timeout 240        (17 pieces: build/scratch/parity/pc/rp_aa.txt ... rp_aq.txt; the list: pc/replays.txt, 195 names)

Added up from the 17 last lines (by a script, not by hand): **194 of 195 plays identical, 133028 fingerprints, 21470818 calls of C**; all memory but the stack page, every 10th logic frame. No time limit was reached.

| play | result | routine | owner |
|---|---|---|---|
| an_kong37 | "FAIL replay an_kong37: NATIVE=1: exit 2 cpu_fail: brk executed at $80F105 (A=318C X=DCB6 Y=5240 S=01F1 D=0000 DB=80 P=45 E=0)" | `tools/culprit.py all --replay an_kong37`: "culprit: logic_lake" ($B3A6C1, c/scene_frames.c:93), the same with --no-poison. With NATIVE_ONLY=logic_lake the mode becomes $FF8076 at logic frame 12683 (LEVEL_LOG: "MODE $FF8076 from video frame 12874, logic frame 12683"); the original's code stays in $B38076 to the replay's end (11673 level frames). Not looked for: which way through logic_lake sets the bank | scene |

Places where the game itself breaks an ASSUME (the plays are identical all the same; playcheck names the first play of each piece):

| place | condition | plays | first plays named | owner |
|---|---|---|---|---|
| world_draw.c:76 | `(at & 0xFFFF) + 0x0E + 2 * sprites <= 0xFFFF` | 23 | an_animal37 (frame 3007), areasa (1809), fr_areasa, fr_talkf, placesb, talkc, tkz, toh | world |
| items_fall.c:241 | `x < 0x16` | 4 | an_kong58 (frame 1706), animal58 (1706), exitpause, tok (5254) | items |
| enemies.h:26 | `is_object(a)` (known_object) | 1 | an_animal70 (frame 1910) | enemies |

end_cast and end_again no longer break world_draw.c:59 and :67 (their piece: "12 of 12 plays identical ... 0 places").
Not among the 195: `par_sidehang` (made later; it ends in the original's own wait for ever), and the 322 `level<n>` replays, which playcheck's "all" leaves out; the levels are played by --levels below.

### 8. All 161 levels, seeds 3 and 4, with everybody's published C in place (2026-12-25, 02:08-02:52)
    NATIVE_POISON=1 python3 tools/playcheck.py --exe build/scratch/parity/exe --levels <12 levels> --seeds 3-4 --jobs 1 --timeout 100      (14 pieces, each with attract: build/scratch/parity/pc/lv_aa.txt ... lv_an.txt)

Added up from the 14 last lines by a script: **331 of 336 plays identical, 139400 fingerprints, 19068776 calls of C** (322 plays of levels, 14 times attract). The program is the one of section 7.

| play | result | routine (`tools/culprit.py all --level n --seed s --frames 4000`) | owner |
|---|---|---|---|
| level 39 seed 3 | "first difference at logic frame 2120" (the second fingerprint: $7E2000-$7FFFFF) | "culprit: state_swim" | kongs |
| level 84 seed 3 | "first difference at logic frame 1510" | "culprit: state_swim"; the same with --no-poison | kongs |
| level 84 seed 4 | "first difference at logic frame 1690" | "culprit: state_swim" | kongs |
| level 85 seed 4 | "first difference at logic frame 1920" | "culprit: state_swim" | kongs |
| level 28 seed 4 | "time limit (NATIVE=0)" | no C in play. `LEVEL=28 SEED=4 ... HASH_EVERY=10 NATIVE=0`: "stopped by signal 15 at $B28485 ... logic frame 3428 ... mode $808493": level 28 is of kind 6, the wait of section 6 | (LEVEL) |

state_swim is $B8A85F, c/kong_states.c:483 (published 20:47, the same as in the tree). The culprit is the routine that makes the play differ when it alone is C; the fault may lie in what it calls (read_buttons, swim_move): not looked for.
All four are levels of the lake (37-39, 80, 81, 84, 85, 104, 105 in docs/scene.md).
ASSUME broken by the game itself in identical plays: world_draw.c:76 in 10 plays (first named: level 20, 31, 37, 50, 60, all seed 4, frames 3512-3515), items_fall.c:241 in 2 (level 58 seed 3, frame 1517), enemies.h:26 in 1 (level 72 seed 3, frame 2809).

### 9. Three differences that anims found with planted animations (asked for by the lead, 2026-12-25)
Scenarios of mine: `par_anim3b:n`, `par_anim11:n` = anims' `an_kong:n` with $3B, or $11, left in its list. Both sides get the same writes. Private trial programs in build/scratch/parity/tr/ (copies of bus.c and main.c; pc/src was not touched).

**(a) Animation $3B written to Kong 1: the cause is the byte that is read where nothing answers ("open bus"). Three places, two of them proven by a trial.**

    par_anim3b:37  seed 1: FAIL first difference at logic frame 6249: low WRAM | beam differs in 53, first at logic frame 6249 by -36616 clocks      (build/scratch/parity/exe)

The written animation makes the Kong show a picture whose entry points to $04:2CC9 (table $BC8000 + $0B35: bytes C9 2C 04), where nothing answers. Traces of every instruction (program: a build with PC_DEFS=-DPC_TRACE, TRACE=; Mesen2:
tools/lua/trace.lua behind rule.lua; compared by build/scratch/parity/tr/cmp.py):
1. **$B788B9 `lda [$28],y`** (16 bits, Y = 5, so $04:2CCE): Mesen2 A = $0404, the program $2C2C. The first instruction that differs in what the game uses. The console's bus holds the last byte that was on it: here the pointer's bank
   byte, read from $2A. pc/src/bus.c:346 (`return lo >> 8;` in bus_read) and :263 (`return a >> 8;` in cpureg_read) give the address's upper byte, which is right only for an absolute operand.
   Trial 1 (the byte of the instruction's last read, where there was one): frame 6249 is identical; the next difference is one byte at 6250.
2. **$B79375 and $B79309 `lda [$2C],y`** (8 bits): the same, but between the pointer's read and the data's read the memory refresh (frame 6250: 82 clocks for the instruction) or an HDMA transfer (frame 6253, line 93, h 1082-1196: Mesen2 A = $AA,
   the bank byte would be $04) comes in. So the byte is the last one on the bus **whoever put it there**. Trial 2 (reset at each instruction; DMA and HDMA bytes count, too): all low memory and the beam are identical to the end.
3. **The sprites' upload $B3D86C `sty $420B`** with the source $04:2CE9: Mesen2 writes $8A into VRAM $3400-$341A, the program $00 (bus.c:189, `dma_last`, whose comment says "approximately: at a transfer's start it is the previous
   transfer's, not the CPU's"). $8A is the instruction behind the write (`txa`, $B3D86F): the transfer begins when its opcode has been fetched. Trial 3 (a transfer begins with that byte): these 27 bytes are equal. **Open:** from the 28th
   byte on Mesen2 has $00 and the trial $8A ("229 bytes differ: V341B:00/8A ..."); probably something else is on the bus then (by my count the 28th byte is near h = 504 of line 229; the refresh is at 536): not found.
- Proposed (the lead's files): one byte `snes.open_bus` for CPU, DMA and HDMA. Set it in rd8() and wr8() (bus.c:314-325), in dma_bus_read()/dma_bus_write() (bus.c:199-200, in place of dma_last), and to the last fetched code byte in FETCH
  (cpu.h:48; tools/recomp.py knows the bytes: the operand's last one, for a one-byte instruction the opcode). Return it at bus.c:263 and :346, and use it for the open bits of $4210-$4212 and $4016/$4017 (bus.c:245-250).
  Then `bit $4000` still reads $40, a long operand reads its bank, and the NMI handler's `lda $004210` gives $82 as in Mesen2 (the program gives $C2 now; the value is dropped). The trials' results with it: bear3sale, level:27, attract "OK ... beam identical".
- Seen on the way, harmless here: $BBA68B/$BBA68E read $4216 twice after a write to $4202; the first read is $0000 in Mesen2 and $0040 in the program (Mesen2's multiplier takes time; the game drops the first value).

**(b) "cop executed at $B9F080": not seen again; the same class was: the program stops at brk and cop, the original executes them.**
With $11 in the list the write is at logic frame 2853 of level 37, and nothing happens: the run is identical until frame 5472. There (after animation $3F at 5448) the game itself goes astray on both sides ("5473: mode 85848F after B38076"):
Mesen2 runs on through rubbish and reaches one more end of a frame (LS 5473 at video frame 6100), the program stops: "cpu_fail: brk executed at $B3A741" (the middle of an instruction; the last addresses before it: $B3A6F1, $B3A6F3).
`par_anim11:37 seed 1: FAIL the original's log ends at video frame 6100, the program has 5472 logic frames until frame 14000`. $B9F080 is likewise the middle of an instruction (the operand of `bra` at $B9F07F is $02 = cop).
- Where: tools/recomp.py:151-152, `else: # brk, cop, stp` -> `cpu_fail("%s executed")`. Proposed: brk and cop as the CPU does them (two bytes fetched, K, PC + 2 and P pushed, D cleared, I set, on through the vector $00FFE6 or $00FFE4 by the
  interpreter). This ROM's vectors are $5003 and $2045, where nothing answers, so what runs next is open bus again: (b) can only become identical after (a). Whether it is worth it is the lead's call: the game was lost by then on both sides.
- Not explained: with which run anims saw the cop 26 frames after $11; no log of it is in build/scratch/anims.

**(c) an_animal:136 and an_animal:158: not reproduced.**

    an_animal:136  seed 1: OK   8143 logic frames identical (271 of all memory) | beam identical | reached: ... 1560: animal 234; 2881: mode 808493 after B38076; 2882: mode B38076 after 808493; 2882: animal 0
    an_animal:158  seed 1: OK   8139 logic frames identical (271 of all memory) | beam identical | reached: ... 1623: animal 23C; 4406: mode 808493 after B38076; 4407: mode B38076 after 808493; 4407: animal 0

The program's side takes 4 seconds, with four programs: mine of 01:34, build/pc of 01:29, build/anims of 02:26, build/lead of 23:21 (136 with all four, 158 with mine). Mesen's logs were made anew at 02:39 (by somebody else) under the same keys as before.
Probably the run that did not end used the stale build/pc of 12-24 13:49, the default of --exe; that program is gone, so this is a guess. tools/pclockstep.py gives the program 1200 seconds (line 142) and no message when it is cut.

### 10. The window program without a display (2026-12-25, 03:10-03:40)
    make -s -j1 window pc PCB=build/parity AREA=kernel        (02:59; copies in build/scratch/parity/win/)
    SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy python3 tools/check_window.py --program build/scratch/parity/win/dkc3 --jobs 1 <names>        (9 pieces: win/pub_01.txt ... pub_09.txt)

No window was opened. tools/check_window.py came from ../dkc2 and still held that game's numbers; changed in it (each with its reason beside it in the file):
- first_start: its "other edition" was the ROM with `$FFDB` = 0, which is this ROM's own byte: the file was the ROM and the game began. Now 1.
- TITLE 520 -> 1400 ticks, LEVEL 1500 -> 2300 (this game's title is mode $B28E05 from video frame 1338).
- two_players, presses: at tick 300 the logos run, which do not fill the game's pad words; now on the title. presses counts the frames in which the **port** shows the short press (1), and makes that press last:
  on the title the game's own word `$04CA` keeps a press (63 frames seen) and the game then takes no pad for a while.
- killed: this game writes the battery memory twice by itself before the script does (ticks 20 and 80): 3 versions, not 2.
- states_title, widths: no picture with hi-res lines exists in this game so far (tools/check_video.py: 0 hi-res in all pictures): widths {256} is accepted; the change between widths cannot be tested. widths uses level 40 (level 3's picture is black).

Results with the published window program (after these changes):

| test | result |
|---|---|
| first_start, first_start_quit, rom_beside_program, not_writable, ini_by_hand, settings_restart ("11 settings"), pages_small, pages_normal, pages_large, pages_fullscreen, menu_mouse, menu_pad, bindings, presses, disk_full, battery, older_state, state_complete, states_title ("2068 frames of logic, pictures [256] wide"), states_other_timing, widths ("0 changes of width"), damaged_states ("28 files refused; of 40 with a right checksum 18 refused, 22 loaded"), rewind_same, pace ("vsync off: 60.0989 a second, much too late 0 times; vsync on: 60.0989 a second, much too late 0 times"), sound ("clock +0: 0 gaps ..."), background, as_headless ("3 of 3 identical; after the reset 491 of 491 frames as after switching on") | ok |
| two_players | FAILED: the columns "game" are 0000 0000 throughout |
| pad_2_plugging | FAILED "player 2's buttons hardly reach the game: 0 frames of 1771" |
| states_play | FAILED "4 of 5 saved" |
| rewind_size | FAILED "only 1433 frames" |
| killed | ok "steps: state 14, load 14, settings 14, battery 28, rom 21" (run alone afterwards: win/pub_killed.txt) |

Causes, each shown with a private trial (build/scratch/parity/win/sdl_main_t.c, linked as win/trial/dkc3; pc/src was not touched):
1. **pc/src/sdl_main.c:557-558 and :648-649** print the game's pad words, level and mode from the other game's addresses ($0502, $0504, $0508, $D3, $24). Here they are `$04CA`, `$04CC`, `$04D0` (cfg/ram.d/kernel.txt), `$C0`, `$4E`.
   It is the test's log that is wrong, not the pads: with these addresses two_players is ok and pad_2_plugging "ok ... 1660 frames of logic, player 2 held something in 326 of them".
2. **pc/src/sdl_main.c:493** (DKC3_LEVEL) jumps into the level when mode $B48009 is set, before the map has loaded: the trap of docs/TRAPS.md ("Level runs are identical, but nothing is played in them"). With DKC3_RANDOM=1 DKC3_LEVEL=3 the last
   checkpoint is at video frame 1784 of 4621; after it nothing can be saved and no history grows. With the condition of pc/src/main.c ($B4B179 about to run): rewind_size "ok ... 545 bytes a frame: 64 MiB last 34 minutes".
   Rooms (by way of level 41) are not in the front end's jump either.
3. **Open, perhaps a fault of the saved states:** with the trial program states_play is "FAILED ... seed 1, level 3, saved at 1200: memory: frame 1506 differs: ('D34B5ADC', '37'), was [('D0F822E5', '37')]"; alone, (seed 4, level 21) fails the same
   way ("saved at 1200: memory: frame 1454 differs ... was []"), (2, 9) and (3, none) are ok ("1584 frames of logic"). A state saved at tick 1200 and loaded in a new process does not go on as the uninterrupted run does, about 250-300 frames
   later. Not analysed: it may be the trial's jump or something a state does not hold. The published program cannot show it (it stops at point 2 first).
All other tests are ok with the trial program, too (win/tri_01.txt ... tri_09.txt; killed: "ok ... steps: state 14, load 14, settings 14, battery 28, rom 21").
Never tried by a person; pace and sound were measured on a machine with a load of 12-15.

## What is left out of a comparison, and why
| check | left out | reason | evidence |
|---|---|---|---|
| tools/pclockstep.py (program in parity mode against Mesen2) | nothing of WRAM, VRAM, CGRAM, OAM, battery memory, beam; the big ones only every 30th logic frame | cost | a difference in between shows at the next 30th frame unless it is undone before (par_anim3b: VRAM found at frame 6270, made at 6249) |
| the same | the sound CPU (no `--apu` in any run here) | the echo buffer differed then; repaired since, and compared in every frame: docs/runtime.md, "The sound chip against Mesen2" | not compared in these runs |
| tools/playcheck.py (C in place against the original's code, both in the program) | `$0100-$01FF`; `$5A/$5B` are set to the number of the logic frame on both sides; only every 10th logic frame | the C pushes no return addresses; the count of NMIs depends on how long a load takes | the tool's own text and docs/kernel.md (the lead's; not tested again by me) |
| the same | **the console's timing and Mesen2 altogether**: it compares the program with itself | | so a fault of the runtime shows in pclockstep only |
| tools/check_video.py | pictures between the 200th logic frames; the pictures after the program's last logic frame (their number is printed: none here); scenarios with SRAM_FROM | cost; the run may end a frame early; not built into the tool | - |
| section 6 (Mesen2 fed read for read) | everything but `$0000-$1FFF` | a quick probe | the 3271 fingerprints |
| tools/check_window.py | the game's logic: it asks what the front end does | | as_headless compares 3 runs with the headless program |

## What no scenario visits
Measured: the program printed every mode (`$50:$4E`) of 222 replays (all scenarios of build/lockstep and levels 0, 3, 18, 27, 29, 35, 40, 77, 100; build/scratch/parity/modes.py, modes_seen.json): **41 modes**.
Every mode that the code sets with `lda #..: ldx #..: jmp $808003` (28 found in src/ by pattern) is among them. The rarest: $80B593 (best times) and $80B714 in 1 replay each, $80AE3E in 2, $809489 in 3.
Modes set in other ways (through the table at $808009, or computed) are not known to that count.
Inside the modes, by what I know from the scenarios (not measured by instruction; `make disasm` says 37489 of 98533 instructions were never run by anything):
- the sideshow's games 1 and 2, and a sideshow or a room of kind 6 entered the game's way (from the map or a level with `$04E6` set); what follows a won sideshow (section 6);
- a boss beaten by play (30, 32-36 are hit by writes), the ending reached by play (level 35 is written as done); the screen $808084 of a game by turns: which button ends it;
- game over reached by losing the last life by play (leave_over writes it); a second player joining by play in a team game beyond the written ways out;
- French chosen in the menu and then levels (fr_* write `$06D6`); saving in a save cave other than the first; a battery memory with more than one byte damaged; all three files used;
- pause and its menu in levels except `exitpause`; the demonstrations' recording; anything after 40000 video frames of one run;
- only seed 1 for all scenarios of sections 1-5 and for the pictures; seeds 1 and 3 for the levels against Mesen2 (the lead's runs), seeds 3 and 4 with the C in place.

### 11. Pictures (2026-12-25, 02:05-04:25)
    python3 tools/check_video.py --scenes <names> --every 200 --jobs 1 --exe build/scratch/parity/exe        (pieces: build/scratch/parity/vid/sc_*.txt, sd_*.txt)

Every 200th logic frame the program's picture (parity mode) against Mesen2's, pixel for pixel. Summed over the pieces by script:
**208 scenes, 2918 pictures equal, 0 different, 0 with hi-res lines.** No class of difference exists to explain.
- levels 0-160, seed 1 (161 scenes; a level's 6 to 8 pictures; some levels' first picture or all are blank, the tool prints "n not blank");
- title 5, intro 10, attract 16, random 14; the map: areasa 23, placesa 29, bearsa 20, bear3sale 18, talka 39, talke 45;
- menus: m_save 17, m_options 8, m_french 18, m_idle 25, m_music 13, m_codes 25, m_turns 9, m_times 13, m_winner 16, m_timesp 24;
- endings: end_cast 125, end_played 106, end_contest 100; two players: two_contest 24, two_team:40 31; ways out: leave_done 14, leave_died 14, leave_over 16, leave_room 16, leave_demo, leave_exit1;
- French: fr_talka 39, fr_placesa 29; sideshow and throws: th_side 56, th_lake 67, th_throws 31; scene: sc_names 33, sc_opens 24, sc_finds 20;
- bosses: boss29 44, boss30 44, boss31, boss32 106, boss33 125, boss34, boss35 116, boss36.
Is the check awake: with a program that changes one pixel of its last picture (build/scratch/parity/spoil_exe.sh), `--scenes level:40`: "level:40   seed 1:    6 pictures equal,   1 different ... 2800: 1 pixels, rows 222-222", exit 1.
Not looked at: end_turns (39328 frames of one standing screen), scenarios with SRAM_FROM (the tool cannot), the other 199 of each 200 frames, seeds other than 1.
Two pieces of the first chain (bosses) ended with exit 124 and 143 and no result: tools/check_video.py wrote a RULE into Lua with `'"%s"'`, Mesen2 could not read it and ran to its time limit. Repaired (json.dumps), the bosses run again: the numbers above.
The program was the one of 01:34 (published C of 01:25); pictures are made in parity mode by the translated code, without the readable C.

### 12. Sections 7 and 8 again with the C published until 03:56 (2026-12-25, 04:00-05:10)
Asked by the lead after world, engine, items and anims published repairs. Program: `make -s -j1 pc PCB=build/parity AREA=kernel` at 03:56, copied to build/scratch/parity/exe2.

    NATIVE_POISON=1 tools/playcheck.py --exe build/scratch/parity/exe2 --replays <12 names> --seeds 1        (18 pieces, pc/r2_*.txt; all 216 replays of build/lockstep but par_sidehang, which stands still)
    NATIVE_POISON=1 tools/playcheck.py --exe build/scratch/parity/exe2 --levels <12 numbers> --seeds 3-4     (14 pieces, pc/l2_*.txt)

Summed by script:
- replays: **215 of 216 plays identical, 173404 fingerprints, 30179162 calls of C.** The one: "FAIL replay par_anim1137: the original's code alone: exit 2 cpu_fail: brk executed at $B3A741" - my own scenario of section 9 (b), in which the
  translated code itself stops; no fault of any C. an_kong37 and end_cast are identical now. ASSUME broken by the game in identical plays: only in par_anim3b37 (a state the game probably cannot make): anims_things.c:11 `has_block(a)` and
  world_draw.c:72, both at frame 6260. world_draw.c:76 and items_fall.c:241 of section 7 no longer appear.
- levels: **331 of 336 plays identical, 139400 fingerprints, 22792127 calls of C.** The same five as in section 8: level 39 seed 3 (logic frame 2120), 84 seed 3 (1510), 84 seed 4 (1690), 85 seed 4 (1920) - `tools/culprit.py all --level 39 --seed 3
  --exe build/scratch/parity/exe2`: "culprit: state_swim | first difference at logic frame 2120" (c/kong_states.c, kongs; the published file is still the one of 12-24 20:47) - and "FAIL level 28 seed 4: time limit (NATIVE=0)", the standstill of section 6.
  ASSUME: "1 plays, first level 72 seed 3: enemies.h:26 frame 2809: is_object(a)" (as before).
The lead's warning (Mesen processes killed by another agent between 02:00 and 03:50): every log of mine from that time ends at its last frame (LOGEND or the last TM line at the scenario's FRAMES), every piece of check_video ended with its sum and exit 0
except the two with the tool's own fault (section 11), which were repeated. Nothing had to be discounted.

### 13. After the runtime's repairs (2026-12-25, 06:50-)
The agent `runtime` repaired the faults of sections 6, 9 and 10 in pc/src (docs/runtime.md); the lead published them. Three changes in the tools, written out by runtime, taken over:
- tools/lua/random_input.lua: LEVEL goes into a level of kind 5 (77) by way of 41 and into kind 6 (26-28) by way of LEVEL + 27 (53-55), as the program now does. The record's address checked by me against the ROM: first word of the
  records of 26, 27, 28 is 6, of 77 is 5, of 41, 53-55 is 1.
- tools/pads.py: a replay's POKE (by video frames) becomes RPOKE (by pad reads), so that the write falls on the same moment of the game with the C in place.
- tools/check_window.py: states_play loads its slots with `DKC3_STATE_BATTERY=1`. Loading a slot keeps the battery memory that is there now, on purpose (a state must not take saved games back), and the run that saved the states had
  begun with an empty one: without the switch the loading run goes on with another battery memory than the saving run and parts from it 250-300 frames later (point 3 of section 10: no fault of the states). With the switch the state's own
  battery memory is taken, so the test compares what a state holds. The message of line 324 names `$04D0`.

Program: `make -s -j2 window pc PCB=build/parity AREA=kernel` at 06:52 (copies: build/scratch/parity/exe3, win3/).

**Levels 26, 27, 28, 77** (`tools/pclockstep.py --scenario level:26,level:27,level:28,level:77 --seeds <s> --frames 3400 --jobs 1 --exe build/scratch/parity/exe3`; pc/k6.txt): seeds 1, 3 and 4 each "4 of 4 runs identical"; e.g.
"level:27       seed 1: OK   2711 logic frames identical (90 of all memory) | beam identical", "level:77       seed 4: OK   2706 logic frames identical (90 of all memory) | beam identical". The standstill of section 6 was the test's way in, not the game.

**th_bird and the replays with a POKE** (fr_areasa, fr_bearsa, fr_level100, fr_level29, fr_level37, fr_level80, fr_level81, fr_placesa, fr_talka, fr_talkb, fr_talke, fr_talkf; `NATIVE_POISON=1 tools/playcheck.py --exe build/scratch/parity/exe3
--replays ... --seeds 1`): "14 of 14 plays identical, 7561 fingerprints, 1414410 calls of C, 0 places where the game itself breaks an ASSUME". (The replays of RULE scenarios hold their writes by logic frame, `LP`; they are in the run over all replays below.)
That run still played the fr_* copies made before RPOKE (tools/pads.py kept a copy as long as the replay had not changed; now a copy with a POKE line is made anew). Again at 09:40 with the program of 07:20 and new copies (each with its RPOKE line):
"14 of 14 plays identical, 7561 fingerprints, 1413841 calls of C, 0 places where the game itself breaks an ASSUME".

**The window** (`tools/check_window.py --program build/scratch/parity/win3/dkc3 --jobs 1`, all tests in 9 pieces, offscreen, win/w3_*.txt): **all 32 tests ok**, every piece "check_window: all passed". Among them: two_players ok; "pad_2_plugging
... 1660 frames of logic, player 2 held something in 326 of them"; "states_play 70.6 s 6619 frames of logic"; "rewind_size ... 545 bytes a frame: 64 MiB last 34 minutes"; "killed ... steps: state 14, load 14, settings 14, battery 28, rom 21";
"as_headless ... 3 of 3 identical; after the reset 491 of 491 frames as after switching on".

**Sound, a sample** (`tools/pclockstep.py --scenario attract,level:40,level:100,areasa,boss29,m_music --apu 60 --frames 3400 --jobs 1 --exe build/scratch/parity/exe3`; pc/apu3.txt): "6 of 6 runs identical" in logic and beam. The sound CPU, of the samples taken every 60 video frames:

| run | samples | RAM without the present echo buffer | registers | echo buffer | RAM that was never echo buffer | first difference in video frame |
|---|---|---|---|---|---|---|
| attract | 56 | 56 | 56 | 25 | 56 | -/-/360/- |
| level:40 | 56 | 37 | 56 | 24 | 56 | 2280/-/360/- |
| level:100 | 56 | 45 | 56 | 26 | 56 | 2280/-/360/- |
| areasa | 123 | 102 | 123 | 69 | 123 | 2820/-/360/- |
| boss29 | 158 | 37 | **157** | 29 | 158 | 2280/4320/360/- |
| m_music | 57 | 55 | 57 | 29 | 57 | 2820/-/360/- |

**These are the numbers of the program before the sound chip was replaced (2026-12-25); now every sample is identical: docs/runtime.md, "The sound chip against Mesen2".**
The echo buffer differed as known. "RAM without the present echo buffer" differs where the buffer lay before (a song with another echo length): that follows from the echo buffer and is no second fault, as "never echo buffer" is identical throughout.
boss29's one register at video frame 4320 was ENDX; the cause is there, too, and it is repaired.

**brk and cop** (`--scenario par_anim11:37,par_anim11:40,par_anim11:43,par_anim11:47,par_anim3b:37,par_anim3b:40`; pc/brk3.txt): "4 of 6 runs identical".
- par_anim3b:37 "OK   6577 logic frames identical (219 of all memory) | beam identical" (section 9 (a): repaired), par_anim3b:40 OK 6587.
- par_anim11:37 "HANG 5473 logic frames identical, then ... no logic frame in the original from video frame 6101 to the end at 14000, and none in the program"; par_anim11:40 "HANG 7591 logic frames identical, then ... 7591: mode FF8076 after B38076".
  The program alone says where it ends: "stp executed at $0061F8 (... E=1)" in level 37 and "stp executed at $E1FC87 (... E=1)" in level 40: what runs behind the vector reaches a `stp` within the same frame, the CPU stops for good.
- par_anim11:43 "OK   13379 logic frames identical", par_anim11:47 OK 11690: no brk or cop is executed in them.
So **no scenario of mine has a logic frame behind a brk or cop**; in the two that execute one the original stops, too, and that both stop is all that is compared (memory at the standstill is not). A scenario that goes on would need a brk whose
garbage path comes back into the game's code; none found, and it was not searched for beyond these four levels. tkuold was left alone.

**Pictures again, with the new bus** (`tools/check_video.py --scenes ... --every 200 --jobs 1 --exe build/scratch/parity/exe3`, the same 24 pieces as in section 11; vid/se_*.txt, every piece exit 0), summed by script:
**208 scenes, 2923 pictures equal, 0 different, 0 hi-res.** (5 more pictures than before: levels 26, 27, 28 and 77 are now entered the game's way and have 7 pictures each where they had 8 of the wrong way in; other scenes a picture more or less.)

### 14. Everybody's C of 07:20, and which plays got where they should (2026-12-25, 07:20-09:45)
Program: `make -s -j1 pc PCB=build/parity AREA=kernel` at 07:20 (build/scratch/parity/exe4). One process, pieces of 12.

**All replays** (`NATIVE_POISON=1 tools/playcheck.py --exe build/scratch/parity/exe4 --replays <12 names> --seeds 1`; 239 replays: all of build/lockstep but level<n>_<seed>; pc/r3_*.txt).
19 pieces summed by script: "215 of 227 plays identical, 177818 fingerprints, 32183743 calls of C"; the 20th piece ran into its time limit (m_lang2 never ends) and was run again replay by replay (pc/r3_ak2.txt): 11 of 12 identical. Together **226 of 239**.
The 13:

| replays | printed | routine, owner |
|---|---|---|
| bear3sale (frame 2520), thc, thd, toa, tob (1820), tof (4820), tol (4420), tng (6320), tod (7820) | "FAIL replay bear3sale: first difference at logic frame 2520 ..." | `tools/culprit.py all --replay <name> --exe build/scratch/parity/exe4` for bear3sale, thc, tng, tod, tof, tol each: "culprit: bear3_wants" ($B4932C, c/map_steps.c:229; scene). The published file changed again at 07:52, after this program was built: not tested |
| m_lang2 | no end within 150 s; the original's code alone (`--enhanced`, NATIVE=0) does not end either, in parity mode the replay ends after 1305 frames | menu's own scenario, "FAILS, kept as the way to show it" (cfg/scenarios.json); the difference between the two modes of the program is open, the lead's |
| par_anim1137, par_anim1140 | "the original's code alone: exit 143 ..." (stopped by me) | mine: behind the brk the CPU never comes back (section 13); no play |
| par_anim3b37 | "first difference at logic frame 6250", with ASSUMEs broken from frame 6259 (anims_things.c:11, world_draw.c:72) | mine: a state the game probably cannot make; C need not follow there |

ASSUME broken in identical plays: only in par_anim1143 (scene_logic.c:347 and scene_upload.c:682, frame 3165: the planted animation, not the game).

**All 161 levels, seeds 3 and 4** (`... --levels <12 numbers> --seeds 3-4`, each piece with attract; pc/l3_*.txt): **332 of 336 plays identical, 139800 fingerprints, 22734537 calls of C**, no ASSUME broken (enemies.h:26 in level 72 is gone).
- kongs' plays, separately: the four FAILs are level 39 seed 3 (logic frame 2120), 84 seed 3 (1510), 84 seed 4 (1690), 85 seed 4 (1920): state_swim, as in sections 8 and 12, unchanged.
- everything else: 332 of 332. Level 28 seed 4 is identical now (the LEVEL jump's new way).

**Did the plays get there?** (asked by the lead after an audit: old replays that stay in the file menu and still count as identical)
- The level runs of sections 8, 12 and 14 use no replay: the program plays LEVEL and SEED itself, and tools/playcheck.py fails a play with fewer than 60 logic frames in mode $B38076 ("was in the level for fewer than 60 frames": never printed).
  Checked apart with `tools/played.py --seed <3|4> --frames 4000 --jobs 1 --mode enhanced --exe <program>`: with the program of 07:20 "161 of 161 levels with at least 60 frames played" for both seeds, with the one of 03:56 (section 12) the same, both seeds.
  The stale level<n>_3.replay files were never played by me. **Of "331 of 336": 0 NOT REACHED.** (Levels 26, 27, 28 and 77 were then entered by a way the game does not go; they had their 60 frames, and are right only from section 13 on.)
- The replays: build/scratch/parity/reached.py played each of the 240 there were by then in parity mode and compared its fingerprints with the Mesen2 log it came from, counted the frames in a level, looked for STEPFAIL in the log, and compared the modes
  visited with those of the play tools/playcheck.py makes (the copy of tools/pads.py, `--enhanced`, NATIVE=0). Result (reached.txt, reached2.py):
  - every replay with a LEVEL has at least 60 level frames; no log ends with STEPFAIL; the copy's play visits the same modes in the same order in all but m_lang2, par_anim1137, par_anim1140 (above);
  - 208 replays give exactly their log; 10 more give all of their log and 5 logic frames beyond it (areasa, areasc, bearsa, bearsc, fr_areasa, fr_bearsa, leave_again81, leave_done23, leave_done23again, leave_roomban: reached; why 5 more is open);
  - 18 `levelw_*` replays have no Mesen2 log at all (not mine): they can be compared with nothing; they reach their levels (60 frames and more);
  - **NOT REACHED with the new program, 4:** leave_room6, par_sidehang, th_side, th_sidewon follow their logs only to logic frame 1694 or 1514: they were recorded with the old LEVEL jump into levels 28 and 77. With the program of 03:56 the
    three that were in section 12's run gave their whole logs (leave_room6 3172, th_side 11345, th_sidewon 3444 frames). **Of "215 of 216": 0 NOT REACHED**, but those three were plays by the wrong way in.
    Made anew (`tools/pclockstep.py --scenario leave_room6,par_sidehang,th_side,th_sidewon --jobs 1 --exe build/scratch/parity/exe4`): "leave_room6    seed 1: OK   3044 logic frames identical (101 of all memory) | beam identical",
    "par_sidehang   seed 1: OK   4403", "th_side        seed 1: OK   11201", "th_sidewon     seed 1: OK   3302", "4 of 4 runs identical"; then with the C: "4 of 4 plays identical, 2194 fingerprints, 377599 calls of C, 0 places where
    the game itself breaks an ASSUME". In the count of 226 of 239 above these four were still the old replays.
  - leave_died and leave_done (named by the audit): both reach level 40 (401 level frames), leave it by the written way and are then on the map, where random pads walk into the cave; both give their whole log (2936 frames). Their last
    fingerprints are the same (E96769D1) though one writes `$195B` = $FFFF and the other 0: whether the two scenarios differ in anything that lasts was not looked at (the lead's scenarios).
- tools/playcheck.py itself counts a replay as reached without looking (`reached = ... or len(j) > 2`, line 55; the lead's file): a check like reached.py belongs there.
Left behind by runs of mine that were stopped: empty files build/lockstep/pads/m_lang2.replay.<number>.log (not deleted: outside my folders).
