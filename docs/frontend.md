# The window program (`dkc3`)

The front end is the one of the sister projects (../dkc1, ../dkc2; same author), in the form that keeps everything of one game in `pc/src/game_port.h` and the files
`pc/src/game_*.c`. docs/FROM_SISTERS.md lists each file, its date and what was changed. This page says what this game has, what is this game's own, and what was
checked with this ROM. How the shared parts work inside (files, states, pacing, the log) is written once, in ../dkc1/docs/frontend.md; it holds here word for word
but for the names (`dkc3`, `DKC3_`).

    dkc3 [ROM] [--fullscreen] [--folder PATH] [--parity]

Build: `make pc window` (build/pc/dkc3_headless, build/pc/dkc3). Checks: `tools/check_window.py`, `tools/check_early.py`, `tools/check_video.py`, `tools/rumble_count.py`.

## What it has

| feature | key, setting | why in this game (one line) |
|---|---|---|
| Fast forward while held | Tab, right trigger; `fast_speed` 2 to 10 | the map's walks, the bears' talk and the boat are long and cannot be skipped in the game; only while the key is held |
| Retry | F2, right stick | a lost life sends the player back to the map and through the level's loading; retry is the start of this visit at once |
| Rumble | `rumble`, off at first | hits, barrels and bosses are what this game is felt by; the original had no such thing |
| Music and effects apart | `music_volume`, `effects_volume`, 0 to 100 | the tunes are long and loud beside the effects; the sound program marks whose note a voice plays, so it can be done exactly |
| No sprite limit | `all_sprites`, off at first | **next to nothing to show here**: see "Sprite limit" |
| Less button delay | `less_delay`, on at first | the game answers a button two pictures later; one of them can be taken away without the game noticing |
| Rewind | R, left trigger | as in the sisters |
| Saved states | F5 / F7, six slots in the menu | |
| Saving by itself | `autosave`, on | the last three levels' starts and the moment the program was closed ("Go on?") |
| Screenshots | F12 | the console's own pixels, 256 x 224 |
| Freeze, one frame on | P, N | |
| The window's place and size | kept in dkc3.ini | |
| Frame pacing | `frame_pacing` = display or original | by the display where its rate fits (59.94, 60, 120, 240 Hz), else by the clock; `original` is the console's 60.0988 a second always |
| Timing log | `timing_log` | dkc3-log.txt: late pictures and where the time went |
| Files beside the program | | the player's files lie beside the program if that folder can be written; files of an earlier version in the system's folder are moved once |

Not here: the wide view (`GAME_WIDE 0`; area `wide`), the first start that takes the data out of the ROM (`GAME_ASSETS 0`; area `start`: until then a copy of the ROM is kept
as dkc3.sfc in the player's folder and checked at each start), "zoomed out" (`GAME_ZOOM 0`: asked for in ../dkc2 only; not in the menu, not in the file, never on).
No stage editor. Nothing skips or speeds up the game by itself.

## Parity mode
`--parity`: the program behaves as the console. Every feature above that is not a key is off whatever dkc3.ini says: no picture made ahead, the console's sprite limit,
both volumes 100 (every sample as the chip makes it), no rumble and no look at the memory for it, nothing saved by itself, nothing kept at the end, the console's pace.
Test `parity_off`. The headless program (`dkc3_headless`, what tools/pclockstep.py compares with Mesen2) has none of it at all: it takes EARLY, ALL_SPRITES, APU_VOLUMES,
PEEK, PICTURES only from the environment, for tests.

## This game's part: game_port.h, game_front.c
Everything is read from the work RAM after a frame of logic; nothing is written but by `game_test_level()`, which only a test asks for.

**Where the game is** (`game_where()`), by the frame's routine (ModeRoutine $4E, bank $50; docs/kernel.md) and DemoMode $0523:

| routine | place |
|---|---|
| $B38076 (a level's frame) and DemoMode 0 | level |
| any routine with DemoMode not 0 | no game: the demonstration shows the map ($B4B179), loads ($B48009, $808493) and plays levels ($B38076) |
| $808493 (a level is loaded), $B48009 (the map is loaded), $B4B087 (a map area), $B4807B (a screen) | between |
| $B4B179 (the map), $B49930, $B4813A, $B4874E, $B49CD3, $B49ED0, $B48D82 (caves, bears, shops and the other screens reached from it) | map |
| anything else (logos, title, file menu, endings) | no game |

Test `where_is` plays recordings through all of them and wants each routine with the place this table gives it.

- A level's start (for retry and saving by itself) is the first frame of $B38076 after the map or "no game". A room entered from inside a level comes through
  $808493 only, so it is no new start: retry leads out of the room to where the level was entered.
- The picture counts as bright when Brightness $04EC is $0F (the small picture of a state saved by itself).
- The level's number is $C0; in a game for two by turns ($04C4 = 2) the turn ($04C6) is added, so that the same level for the other player is another start.
- For tests (`DKC3_LEVEL`, a recording's LEVEL): when the map has loaded and is about to run, $C0 gets the level and the mode $808493. A room has no song of its own,
  so level 41 (or the level that leads there) is loaded first, then the room: two moments (`game_test_level(level, step, mode_changes)`).

## Retry
The game's own way after a lost life: back to the map ($B48009, then $B4B179) with one life less, and the player walks into the level again; it begins at its start, or at
the halfway barrel if that was reached. Retry (F2) is the state of the first frame of this visit, kept in memory: the Kongs, lives, bananas and coins are as they were then,
so a retry costs no life and gives none back that was lost before; the music begins as it sounded then (the sound CPU is part of the state). Where this visit began at the
halfway barrel, retry leads there. The battery memory stays as it is. Rewinding takes a retry back. It is offered only while the start of this visit is known: not after
the program was started with a state from the last time, not on the map.

## Rumble
`game_rumble()` looks at the memory after each frame of a level's logic; an event is a change against the frame before. The Kongs are the objects at $0878 and $08E6
(c/object.h, c/kong.h, c/kong_requests.c). Strongest first; one event for a frame:

| event | seen as | strength, ms |
|---|---|---|
| life lost | GameFlags $05AF gets bit $2000 (set with the life taken: at the hit, or when the Kong has fallen out of the picture) | 100, 500 |
| Kong lost | a Kong comes into state $36 (hurt: it runs off and the partner takes over) or $5E (off the swordfish) | 70, 300 |
| animal lost | Mount $7C becomes 0 and a Kong begins to blink ($1494 or $14E6 rises) in the same frame (the hit, $B894A1); getting off does not blink | 60, 220 |
| thrown back | a Kong comes into state $21 or, on the bird, $31: it ran into something it cannot beat (request $13; the shield of a Koin) | 50, 150 |
| boss hit | in levels 29 to 36, HitsLeft $1B75 is one less | 50, 150 |
| barrel | a Kong comes into state $1D (shot out of a barrel) | 45, 120 |
| ground shakes | the camera's shake $04B2 or $04B4 rises to $200 or more. In a level one thing does that: the heavy Kong, thrown, comes down (c/kong_team.c, $0800) | 30 to 60, 150 |
| hard landing | the active Kong stands at least 176 pixels below the highest point since it last stood or rose, and not in water. 176 is chosen: a jump falls 60 to 100 | 35, 100 |

A team ($04C4 = 1) feels it on both controllers, players by turns on the one whose turn it is. tools/rumble_count.py counts the same events apart from the program
(it reads the bytes that `dkc3_headless` prints with PEEK and applies the table above, written a second time); test `rumble` wants the program to shake as often as that,
in the same picture for lives, and the game's memory to be the same with rumble on, off and in parity.
Not reached by any recording: the ground's shake, and an animal hit away (in the recordings with animals the rider gets off, which is no hit). For these two the test
writes the bytes into a recording ($0800 to $04B4; the blinking $60 to $1494 in the frame in which the rider gets off): that shows the rule, not that the game does so.
The same stretch without the written bytes (`bird_off`) has the rider getting off twice by himself, and nothing is felt.
That the game writes them is read from the code ($B8BBE4 in c/kong_team.c; $B894A1 in c/kong_requests.c), not seen. Stomps are left out on purpose: they are the game's ordinary step, many a second.

## Two volumes
The sound program is DKC2's (docs/sound.md, docs/runtime.md): 16 channels, 0 to 7 the tune, 8 to 15 effects; channel 8 + n plays on the voice of channel n and marks it at
$01E0 + n of the sound memory (`GAME_SPC_EFFECT_FLAGS`). The chip's part `split` (pc/3rd/lakesnes/dsp.c) sums the effects' voices a second time, with an echo of their own;
the finished sample is (all - effects) x music + effects x effects' volume. At 100 and 100, and always in parity, the chip's sample goes out untouched. The sound memory,
the registers and the echo buffer stay the chip's: the game can read nothing of it.
Measured at every note (test `volumes`): the mark beside the channel the sound program has in X when it keys the voice on. They never disagree, and with the neighbour's
mark ($01E1) they do: that closes the gap of 2026-12-25 (the samples alone did not see a wrong neighbour's mark). This game: 1860 notes in the test's play, 849 of
effects, 0 disagree. The test's other truth, one side silent at its source, needs a care here that ../dkc1 did not: this sound program reads the volumes back, so what it
reads is kept as it wrote it (apu_glue.c, watched_read); without that a level loaded one picture sooner with the tune silent.
What cannot be parted: an effect takes a voice from the tune, so with effects at 0 the tune lacks that voice as long as the effect lasts, as on the console.
And where the chip's own sum of all voices goes over its limit, the chip cuts the whole; the tune's part is then what is left of the cut whole, not the tune the chip
would make alone. Seen: 2 pieces of sound of 3000 in the test's play (pictures 1423 and 1424, off by up to 2899 of 32767 for about 50 samples). The program counts
these moments (`OVER` in the trace, `dsp_overTheLimit` in dsp.c) and the test leaves out those pieces and no others; everywhere else the tune alone is within 4 of
the chip's sound with the effects' voices silent at their source.

## Sprite limit
The console shows at most 32 sprites and 34 sprite tiles on a line. This game stays below that: in the recordings of all its levels (3400 frames each with random buttons),
of the eight bosses and of the animals **no picture of a level reaches the limit**; the only one that does is a logo before the title (picture 164, more than 32 sprites
on a line), and there the sprites that are lost cannot be seen: with the setting on, that picture is the same. So "No sprite limit" changed **no picture at all** in
anything that was played (tools: `PICTURES=1` of dkc3_headless prints "DROPPED"; test `all_sprites`). It is there because the shared front end has it, and it is harmless
(off at first, off in parity); whether it stays in this game's menu is the user's choice. Recommended: leave it out of this game's list of features.
That the setting works is shown by a made picture: in a recording of level 58, 40 sprites of 16 x 16 are written onto the same lines after frame 2500. The console
shows 32 of them, the setting all 40, `--parity` 32 whatever the setting says; the game's memory is the same each time (test `all_sprites`).

## Less button delay
early.c (from the sisters, with this runtime's hooks in timing.c and bus.c): at line 224 the machine is copied, the copy runs through the blank and the next picture with the
buttons held now, its picture is shown, and the machine is taken back. The game, the sound and every later picture are those of the play without it.
tools/check_early.py compares the three plays (without, with, and the old way `EARLY=3`) blank by blank.
A press while the game does not look at the pads (between two frames of logic something loads, 30 to 100 pictures) is kept and given to the first frame that looks, once.
The copy must not use it up; when it did (a planted fault) the press was lost in 5 of 5 places tried, and only the last part of test `presses` sees that.


## Rewind and the battery memory
Going back never takes the battery memory back: what the game saved stays saved. Two things follow for this game, which writes its battery memory when a game begins and
reads it in the file menu (found here on 2026-12-31, repaired in rewind.c, sdl_main.c, savestate.c; the sisters have the same code):
- The frames that a step back runs again (two before the wanted one) get the battery memory of their time, which is in the state; the present one comes back when the wanted
  frame is reached. Before, they ran with the present one and came out otherwise ("rewind: not the frame it was", the clock off): every frame before the first level.
  The file is not written while such frames run.
- When going back ends, the present battery memory is noted in the history (a jump behind the newest state), because the frames that follow are made with it.
- A frame reached by going back is always the frame it was. A frame run forward again after going back across a save may go another way (the menu sees the file): that
  is the game's, not a fault. Test `rewind_same` tells the two apart by the line "BATTERY" of the trace.

## States
Format unchanged: version 4, version 3 is converted (savestate.c), anything else is refused with a sentence before anything is touched (tests `older_state`,
`damaged_states`). `state_globals` wants every variable of the runtime either in the state or named with its reason; the six of this runtime that early.c must take back
for its copy are `RUNTIME_EARLY_PARTS` (snes.h).

## Checks
On the program handed over (2027-01-01); `make test` runs `tools/check_window.py --short`.

| check | last line, as printed |
|---|---|
| `tools/pclockstep.py --scenario attract,level:58,boss33,level:41 --seeds 1` | 4 of 4 runs identical |
| `tools/pclockstep.py --scenario level:58,attract --seeds 1 --apu 1` | 2 of 2 runs identical (sound CPU, registers, echo buffer: 3999 samples each) |
| `tools/check_bus.py` | check_bus: 4 of 4 parts pass |
| `tools/check_video.py --scenes title,attract,level:58,level:41,level:7` | 434 pictures equal, 0 different |
| `tools/check_window.py --old <program of 2026-12-31 17:45>` | run in parts, on a computer with a load of 30 to 60: every test ok but the two below |
| of these `frame_time` | **FAILED, not proved**: 8.4 to 10.7 ms for the slowest or the first picture where the test wants 8.3 (half of a picture's time), each of six tries at loads of 30 to 50. Mean 4.2 to 5.0 ms. The cost is not new: a whole play of 3600 pictures, least of 4 in turns, takes 8.81 ms a picture (8.64 with less button delay) and 9.00 with the program of 2026-12-31 17:45 under the same load. To be run on a quiet computer | |
| of these `frame_pacing` | **not proved on the final program**: 7 tries on 2027-01-01 at loads of 30 to 55 FAILED, each at one of its seven display rates, not always the same one (the pretended display's pictures came late). ok on 2026-12-31 with the same sdl_pace.c: "59.94 Hz: the display, 1 for each frame; ... 240 Hz: the display, 4 for each frame". To be run on a quiet computer |
| `tools/check_early.py same --levels kinds --frames 4200` | 37 of 37 runs ok (2026-12-31; WRONG 0) |
| `tools/check_early.py press --levels kinds` | run in parts on two days, put together: 34 of 37 kinds ok; 15, 16 and 19 have no input and are left out |

Not run, because this program does not have them: `wide_view`, `tall_window` (GAME_WIDE 0), `zoom_view` (GAME_ZOOM 0).

Planted faults: one change each in a copy of the program, built, and the named test run against it. Found (the test said FAILED for the right reason): `retry` (the battery memory
taken back; the start of the attempt noted again and again), `rumble` (a Kong's state off by one; the animal's loss by the protection in place of the blinking; felt in parity mode), `volumes` (the neighbour's
mark; the sound program reads the silence; a straight volume curve; the cut sums not told), `parity_off` (volumes, fast forward, less delay, saving by itself each let through), `all_sprites` (let through in parity;
never on), `fast_forward` (one picture more left out; a frame's buttons dropped), `rewind_same` (the old frames with the present battery memory; the present one not noted; the present one not brought back),
`where_is` (the map's loading; the demonstration), `autosave` (a room as a level's start; the demonstration), `less_delay` (the sound CPU hears the copy), `presses` (the copy reads the player's pads), `freeze` (two frames for one).
Not found: the line `if (rewind_running()) return;` in `battery_save()`. It is a second lock: nothing reaches it while old frames run, so no test can tell.

Two things about the tests, learned here:
- The random buttons of some seeds never leave this game's file menu (2, 3, 7, 8 at least). A play that asks for a level and was never in one is a failure now (`run()`), since
  eight tests had passed while they compared menus. Use seeds 1, 4, 5, 6.
- `check_early.py press` in level 77, the throwing game's booth: the master speaks first and no button does anything until about picture 2900; so that level has readings of its own
  (`AT_LEVEL`), and so have 57 (with seed 1 nothing answers from reading 1570 on) and 18 (the lake: its buttons count only after 1280 frames). 15, 16 and 19 are rooms without input
  (docs/scene.md) and are left out of `press` (`NOBODY`); `same` has them.

## What a person has to try
Nothing here was seen or heard by a person. By hand: the picture on a real display (scaling, TV look, fullscreen, 59.94 and 144 Hz), the sound by ear (no crackle, the two
volumes, fast forward), a real controller (buttons, both triggers, rumble: strengths and lengths are numbers nobody has felt), retry in a level with a halfway barrel,
two players with two controllers, the start screen's file dialog, Windows itself (only under Wine, and only with `--folder`).
