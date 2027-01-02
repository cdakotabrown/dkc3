# Taken from the sister projects

What this project's front end has from `../dkc1` and `../dkc2` (same author, same runtime), when it was taken, and what was changed for this game.
A file counts here only after a check against this ROM; the checks are in docs/frontend.md. Nothing was changed in the sisters' folders.

## 2026-12-31: the front end in the form of game_port.h (area `front`)

Source: `../dkc1/build/wide/tree` as it was at 17:45 (its newest shared files; they equal `../dkc2/build/good/pc/src` but for the games' names).
The form: the shared files know the game only through `pc/src/game_port.h`, and everything of one game is in files named `game_*.c`.

### Taken as they are (pc/src)
early.h, profile.c, profile.h, rewind.h, sdl_log.c, sdl_pace.c, sdl_wait.c, settings.h, ui_api.h, ui_draw.c, ui_extra.c, ui_files.c, ui_font.c, ui_input.c, ui_log.h, ui_menu.c,
ui_play.c, ui_states.c, video.h, video_beam.c (with dkc2's repair `from <= 254`), video_beam.h, video_pixel.h, video_wide.h, assets_files.c, assets_files.h.

### Taken and changed (each change is marked `front` in the file)
| file | change | why |
|---|---|---|
| early.c | `RUNTIME_EARLY_PARTS` in the table of what the copy keeps | this runtime has six variables of its own that a copy must take back (snes.h) |
| sdl_main.c | `level_moment()` calls `game_test_level(level, step, mode_changes)`; the two hooks return while `bus_watch`; a folder of asset files is taken in place of the ROM; `GAME_ZOOM`; `battery_save` waits while the rewind runs old frames; "BATTERY" in the trace | a room needs two moments here; native.c's compared calls; GAME_ASSETS 0; zoom is dkc2's only; the rewind's repair below |
| settings.c | the wide view's rows follow `GAME_WIDE` and `GAME_ZOOM` | no zoom here |
| rewind.c | the frames run again get the battery memory of their time; the present one is noted in the history when going back ends | this game writes its battery memory when a game begins and reads it in the menu (docs/frontend.md, "Rewind and the battery memory") |
| pc/3rd/lakesnes/dsp.c, dsp.h | `dsp_overTheLimit`: counts where the chip cuts the sum of the voices (told in the trace) | the volumes' test: there the tune alone cannot be the chip's sound without the effects |
| apu_glue.c | this runtime's log of the ports (`APU_PORTS`) kept; the count of notes by mark and channel; with a side silent at its source the sound program reads the volumes it wrote (`watched_read`) | the volumes' test |
| tools/check_window.py (18:44's, 70 tests) | this game's levels, recordings, frame routines, rumble table; follows `GAME_ASSETS`; rewind_same knows the battery memory; new: a play that asks for a level must reach one, a press while something loads (`presses`), a made picture with 40 sprites on a line (`all_sprites`), a rider who gets off by himself (`rumble`), frames counted themselves (`freeze`) | this game's menus and sprites; faults that no test saw |
| tools/check_early.py (17:42) | the block at its head: levels, kinds, frame routines, moments; `AT_LEVEL`: readings of its own for a level | in levels 18, 57, 77 no button does anything at the usual moments |

### This game's own, written new after the sister's pattern
game_port.h, game_front.c (where the game is, the level for tests, rumble), game_none.c (the wide view and the first start from the ROM: not here yet), tools/rumble_count.py.

### Kept from this project (the runtime), with hooks only
bus.c, timing.c, snes.h, savestate.c, savestate.h, main.c, assets.c, assets.h, native.c (unchanged), ppu.c, run.c and the rest. Open bus, brk and cop, DMA over registers,
the 16-bit chunk index, joy_side and the ASSUME said in play are this game's repairs and stay. The hooks: pc NOTES in build/front/base/NOTES.md.

### Not taken
The wide view (`wide` takes it), the first start from the ROM with asset files (`start`), "zoomed out" (asked for in dkc2 only: `GAME_ZOOM 0`, not in the menu, not in the file).

## Earlier
tools/test.py (from ../dkc1, 2026-12-25), the merged sound chip (docs/DECISIONS.md 6), names and meaning of the frame machinery (../dkc1): see docs/DECISIONS.md.
