# Donkey Kong Country 3: Dixie Kong's Double Trouble! in C

A matching disassembly, readable C and a native PC program of **Donkey Kong Country 3: Dixie Kong's Double Trouble!** (Super Nintendo, USA,
English and French, version 1.0, 1996). Our own work, written from the cartridge's machine code and compared with it routine by routine and
frame by frame.

**You need your own ROM.** Nothing of the game is in this repository: no ROM, no graphics, no sound, no text, no maps, and not the disassembly
either, which `make disasm` writes from your ROM. The ROM that fits has the SHA-1 `d737e90d91dba8620fd5c2985eb6ff2cda7f23f9`.

## State (2026-12-25): work in progress
| part | state |
|---|---|
| ROM rebuilt byte for byte | `make`: "OK: build/game.sfc matches" |
| the game's code in readable C (`c/`) | 3024 routines, 98.3 % of the code's bytes; the rest still runs as translated machine code |
| C against the original | each routine is compared with the original's code while the game is played; whole plays with and without the C are compared too. No difference is known in a state the game itself makes. Last run of everything (2026-12-25, 13:30): all levels with two seeds "323 of 323 plays identical", all replays "247 of 248"; the one writes a state into memory that the game probably cannot make. C changed after that run was checked on a sample only |
| PC program against the emulator (Mesen2) | logic and pictures identical in every play that was compared; the sound's echo buffer still differs |
| the window program | passes its scripted tests; **nobody has played it yet** |
| assets as files | the program can start from a folder extracted from your ROM (`tools/assets_extract.py`) |
| packages | not released |

Open points are in [docs/TODO.md](docs/TODO.md); what was compared and how, in [docs/parity.md](docs/parity.md) and [docs/PORT.md](docs/PORT.md).

## How the PC program is made
The ROM's code is translated to C by `tools/recomp.py` and runs on a small runtime (`pc/src`); no processor is emulated for the game's logic. The
readable C in `c/` replaces the translated routines one by one, and `pc/src/native.c` can run both and compare them at every call. The sound
processor is emulated (LakeSnes, MIT).

## Building
Linux, or Windows with WSL; `gcc`, `make`, `python3`, SDL2 for the window.
1. Put your ROM into `baserom/` as `game.sfc`.
2. `tools/setup.sh` builds the assembler (and the emulator for the comparisons) inside the project.
3. `make disasm`, then `make`: the disassembly, and the proof that it gives your ROM back.
4. `make pc` gives `build/pc/dkc3_headless`; `make window` gives `build/pc/dkc3`.

This way was only walked on the computer the project was made on; a fresh checkout has not been tried.

## Where things are
| folder | holds |
|---|---|
| `c/` | the game in readable C, by area |
| `cfg/` | names of code and memory, the code map, scenarios for the tests |
| `docs/` | how the parts of the game work, what was compared, decisions, traps |
| `pc/src/` | the runtime, the window, the comparison of C and original |
| `tools/` | disassembler, translator, checks |
| `licences/` | code by others (LakeSnes) and code taken from the author's Umihara Kawase project |

## Licence
MIT, see [LICENSE](LICENSE). Donkey Kong Country 3 belongs to Nintendo; this project is not connected with Nintendo or Rare.
