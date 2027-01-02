# Packages (phase 15)
State of 2027-01-01 (part `start`; the sections from "The game's code" on, where not marked, are of 2026-12-25). **Nothing is published**: the packages are files in
`build/packages/` (ignored by git) for the user to look at. No upload, release, push, commit or tag was made for them.
Since 2026-12-31 the packaging lives in `packaging/` (the sisters' layout): `make_packages.py` (this project's tools/package.py, moved), `leak_check.py` and `rom_check.py`
(../dkc1's, with this game's catalogue), `README-players.txt`, `linux/`, `windows/`, `build.sh` (from a fresh clone and the ROM to a program, one command), `audit.py`.

## What a package is
From kit/4-player.md, phase 15: "A package contains the program, a README for players and the licences of other people's code. Nothing else: check against a list of
allowed files." And the kit's README: "packages for Windows and Linux, without anything of the game in them".

| in the package | what |
|---|---|
| `dkc3`, `dkc3.exe` | the window program (pc/src/sdl_main.c and the ui_*.c files, on SDL2) |
| `dkc3_headless`, `dkc3_headless.exe` | the program without window and sound, the one all comparisons with the original use |
| `README.txt` | for the player (packaging/README-players.txt): which ROM, how to start, keys, what the options do, where the files go, what is untested |
| `licences/*.txt` | the licence of every part that is linked in and was not written for this project (below) |

**What the player brings:** their own ROM, USA version 1.0, 4,194,304 bytes (or 512 more with a copier's header), SHA-1 `d737e90d91dba8620fd5c2985eb6ff2cda7f23f9`
(docs/ROM.md, baserom/game.sha1). Other files are refused with a sentence that says why (pc/src/sdl_main.c `take_rom`).

**How the program gets the game's data** (docs/assets.md, "The first start"): at the first start the player gives the ROM (dropped on the window, chosen, beside the program,
or named on the command line). The program writes what is in it as files into a folder `assets` with the player's files and plays from that folder from then on;
**no ROM and no copy of it is kept**, and every later start needs none. A folder of a version until 2026-12-25 with its copy `dkc3.sfc` goes on working: the copy is
taken once, without a question. The headless program: `--import <rom> <folder>` once, then the folder as its first argument.
The package itself holds no ROM, no asset file, no saved state, no picture: packaging/make_packages.py refuses every file that is not on its list, and
packaging/leak_check.py looks into each file.

**Licences of what is linked in** (`objdump -p` of the programs, the link lines of Makefile and pc/window.mk, licences/README.md):

| part | how it is in the program | licence, file in the package |
|---|---|---|
| SDL2 2.32.10 | static: built here from source for Linux (packaging/linux/build_sdl2.sh), SDL's MinGW release for Windows | zlib licence, `licences/SDL2.txt` (the LICENSE.txt that comes with each) |
| LakeSnes (sound chip) | pc/3rd/lakesnes, compiled in | MIT, `licences/lakesnes.txt` (its LICENSE.txt) |
| Umihara Kawase project (same author): parts of the front end and tools | pc/src (each file names it) | MIT, `licences/umihara-kawase.txt` |
| MinGW-w64 runtime, winpthreads, libgcc (Windows only) | static | `licences/MinGW-w64.txt` (the `copyright` file of Ubuntu's mingw-w64-common); libgcc under the GCC runtime exception |
| glibc (Linux) | **not** in the package: `libc.so.6`, `libm.so.6` of the player's system, versions up to 2.34 | none needed |
| the inflate routine from ../dkc2, recompiler and runtime from snes-libble | pc/src, tools | the same author's own (licences/README.md); no file |

**The project's own licence:** `LICENSE` (MIT, "Copyright (c) 2026 cdakotabrown") is in the tree since 2026-12-25 and tracked; the packages carry it as `licences/dkc3.txt`.
The name on it is the one git and the public repository show; whether it is the name the user wants there is the user's to say (nothing was changed or invented).

## The game's code: the most important question of this phase (for the user to decide)
**What the generated C contains.** `tools/recomp.py` turns every decoded instruction of the game into one C statement: 99,277 instructions, 235,346 bytes of the ROM
(5.6 % of it), in `build/pc/gen/game_NN.c` (17 MB). Each line carries the instruction's own bytes as a number (`FETCHB(3, 0x21008D)` is `sta $2100`), the opcode
after it, its address, and what it does. It is the game's program in another notation, as complete as `src/bank*.s`; recomp.py's own header says "The output holds
the game's instructions (like src/bank*.s) and stays in build/". Compiled, it is about 30 MB of machine code in each program. It holds no pictures, music, levels or
texts: the translated code reads those from the ROM as the game runs.

**What the kit says.**
- CLAUDE.md, hard rule 1: "Never commit ROM bytes or anything extracted from them: no ROM, graphics, sound, text, maps, memory dumps, recordings, screenshots, and not
  the generated disassembly either."
- The kit's README: "packages for Windows and Linux, without anything of the game in them", and "The kit keeps the ROM and everything extracted from it out of git and
  out of the packages; more is not promised."
- kit/4-player.md, phase 15: "A package contains the program, a README for players and the licences of other people's code. Nothing else", with the exit check
  "32 bytes in a row of any file are also in the ROM".
- kit/3-pc-program.md, the table of phase 7, row "ROM at each start": "yes" for the machine-translated way.

**Whether the kit allows the translated code in a package: by its words, no; by its check, yes; and it never says which counts.** A translated and compiled program has
no 32 bytes in common with the ROM (measured: packaging/leak_check.py finds nothing in the `-translated` packages), so the kit's exit check passes. But the code is
"extracted from" the ROM in the sense of hard rule 1, and a package with it is not "without anything of the game". The kit was written from one hand-written port
that was packaged and one translated port (Libble Rabble) that never was ("Not published", kit/tools.md), so the case did not come up. The sister project ../dkc2
packaged its translated program; its check passed for the same reason. **What the kit says to do about it: nothing explicit.** Its rules taken at their word leave one
way: the game's code stays out, and the program gets it from the player's ROM.

**That way exists and was built here.** recomp.py also writes `interp.c`, the same statements as a switch over the opcode with the operand fetched at run time: an
interpreter for the console's processor that holds nothing of the game. packaging/make_packages.py (then tools/package.py) links a program from the runtime, the readable C and this interpreter
alone (packaging/interp_table.c: no translated stretch, and the three kinds of calls the translated code makes into the program at an instruction's start: end
of a frame's logic at $808397 and $8083BD, the mode change at $8083A1 and $8083C9, readable C by NATIVE). Measured:

| | interpreted | translated |
|---|---|---|
| holds of the game | nothing (the two pairs of addresses above; the readable C in c/, our own work) | its whole program code as machine code |
| size of dkc3 / dkc3_headless (Linux) | 5,311,000 / 2,788,088 bytes | 35,338,776 / 32,815,864 bytes |
| package (Linux / Windows) | 3.0 MB / 2.4 MB | 30.5 MB / 27.4 MB |
| the replay toa_1 (7333 logic frames), headless, user time | 5.08 s | 4.65 s |
| what dkc3_headless prints, against build/pc/dkc3_headless | identical in every replay tried (below) | identical |
| build | seconds | two minutes more for each system |

So the interpreter costs about a tenth of the speed and nothing else that was measured. (Why so little: most of the time goes into the clock, the bus and the
picture, which both share.)

**What was done, so that nothing is decided silently:** both kinds are in `build/packages`. The files without a word in their name are the interpreted ones; the
others are called `-translated`, their README says in its first paragraph what they hold, and make_packages.py and leak_check.py print for each that the game's code is
inside and that passing it on needs the user's decision. **Recommendation:** pass on the interpreted packages only; then the kit's sentence holds as written. If the
user wants the translated ones passed on, that is a decision for docs/DECISIONS.md, with its reason.

The readable C (c/) is in both kinds, linked but used only with `NATIVE` set. It is written by hand from the game's behaviour, which is what the user asked for and
put under MIT (CLAUDE.md, "Decided by the user"); the kit's hand-written project published exactly that. It reads tables from the ROM by address and holds none
(docs/PORT.md, Rules), and the leak check found none.

## The leak check: packaging/leak_check.py
Since 2026-12-31 the sisters' check (../dkc1/packaging/leak_check.py, taken that day) with this game's catalogue in place of theirs; tools/package_check.py is replaced by it
(its rules for blank runs and ramps live on in packaging/rom_check.py, which had them from here). `packaging/leak_check.py package...` looks into every file of each package and ends
with status 1 on any finding:
- **ROM**: 32 bytes in a row that are also in the ROM: in the file as it is, in every 2nd and 4th byte and every 2nd word of it, inside every deflated stream it can find in the file
  (zlib, gzip, raw), and in numbers written out (rows of `0x12`, `$12`, decimal; hex digits; base64);
- **GAME**: the same search for the ROM's contents **in the forms the asset files have** (made from the ROM by `tools/assets_extract.py`'s plan, in memory): the dots of every sheet
  (a byte a dot, tile after tile and row after row), every packed block unpacked, the colours as RGB, BGR, RGBA, BGRA in three scalings, the samples as 16-bit sound;
- **TEXT**: a line of the game's texts (English, French) of 12 letters or more, 8 or 16 bits a letter;
- **MEDIA**: a PNG, WAV, zip, 7z, saved state or list of asset files inside a file;
- **PRIVATE**: this computer's paths, its name, the user's name, names and addresses git knows, any path into anybody's home folder, any email address outside other people's licences.
  Names the user publishes under: packaging/public_names.txt;
- **LIST**: a file that a package may not hold, an empty file, a link.
A NOTE, no finding, says of each program that holds the game's code translated and compiled that passing it on is the user's decision.
What it cannot see, and says: data that was encrypted, xored, resampled, written backwards or compressed in a way it does not know; runs shorter than 32 bytes; what translated code says.

Rules added here on 2026-12-31, each for a find in this project's own clean program that was looked at byte by byte (the comments in the script give the bytes). They hold only for the
contents in other forms and only in the spread-out views; the file as it is, is searched without them:
- `thin()`: a run in which fewer than half of the bytes differ from the commonest one, or with fewer than 8 different values (24 zeros, then 02 03 03 04 05 06 07 08 in every 4th byte of
  a table of the program; a sheet of sprites has such a row of dots);
- a ramp that ends in a blank stretch (0115 0116 ... 0122, then zeros, in every 2nd word; an unpacked map of tiles counts the same way);
- a line of texts with fewer than 6 different letters is no line ("ZZZZ...": the third "language" of the ROM is none).

`packaging/leak_check.py --plant <package>` makes each kind of leak in a copy of the package and says whether it was found. 2026-12-31, on the new Linux package:
"leak_check --plant: PASS: 38 of 38 as they should be": 34 kinds of leak found (the ROM as a file and inside the program, a sprite, a block unpacked, dots, colours, a sample as the chip takes it
and as sound, deflated, base64, numbers written out, 16 and 32 bits wide, a text line, paths, names, an address, a foreign file, an asset file, a saved state, an empty licence ...), and four that pass
on purpose and are said: the package as it is, 31 bytes of the ROM, the stripe of 00 and 01, and 4 KiB xored ("not found (expected: what this check cannot see)").
`packaging/make_packages.py --plant`: foreign-file, no-licence, old-program, leak, path, kept-rom: each ended in NOT PACKAGED for its own reason (two of the plants were first noticed for a wrong
reason, a fault of the plants: repaired and run again).
`packaging/audit.py` looks the same way at every file git would take (the tree, not the packages).

## How the packages are made
One command, from a clean copy (2026-12-31; before that `tools/package.py`, the same script):
```
packaging/linux/build_sdl2.sh 2        # once: downloads SDL2 2.32.10 (SHA-256 checked), builds a static library into build/scratch/release/sdl2-linux
packaging/make_packages.py             # the four packages into build/packages, or NOT PACKAGED and why   (also: make packages)
packaging/make_packages.py --plant X   # the script's own refusals: leak, path, old-program, no-licence, foreign-file, kept-rom; each must end in NOT PACKAGED
packaging/leak_check.py --plant build/packages/dkc3-linux-x86_64.tar.gz      # the leak check's own test
packaging/make_packages.py --stale     # are the packages older than the newest source file?
packaging/build.sh <ROM>               # for somebody with a fresh clone: checks the ROM, reads the code out of it, builds build/pc/dkc3 for this computer
```
`packaging/make_packages.py` does, in this order:
1. **A clean copy** of what git would take (`git ls-files` and `git ls-files --others --exclude-standard`; `--list FILE` gives the names instead, for a private tree) into
   `build/scratch/release/tree`, and the ROM into its `baserom/`. So a fresh checkout plus the ROM is what gets built; a file that exists only on this machine would
   be missing there and the build would fail.
2. In the copy: `make disasm PY=python3` and `python3 tools/recomp.py`.
3. `make pc window` in the copy with the copy's own Makefile, for each system and each kind, with flags given on the command line: `PCB=build/rel-linux`,
   `PC_CFLAGS`/`PC_GENFLAGS` without `-g` and with `-ffile-prefix-map=<copy>=.`, `SDL_CONFIG=packaging/linux/sdl_config.sh`, `PC_LDFLAGS=-s old_glibc.o -Wl,--wrap=...`;
   for Windows `PC_CC=<MinGW>/bin/x86_64-w64-mingw32-gcc-posix`, `SDL_CONFIG=tools/win_sdl_config.sh`, `PC_DEFS=-D__USE_MINGW_ANSI_STDIO=1`,
   `PC_LDFLAGS=-s -static -mwindows resources.o`; for the interpreted kind `GEN=package_table` (packaging/interp_table.c). The headless program's link line takes `$(HEADLESS_LDFLAGS)` (Makefile), which only this script gives;
   it refuses a Makefile without it.
4. The list of allowed files, the licences, the libraries, the leak check.
5. **The try-out**, each package unpacked into a folder with a space and an accent in its name: the window program (offscreen, no sound device) takes the ROM, writes its folder
   `assets`, and must leave no file of the ROM's size in the player's folder; `--image` of that folder must be the ROM; the ROM is deleted; the second start plays with no ROM anywhere
   and must have the same memory at the same tick. `dkc3_headless --import` must write the same files, and play the recordings from them to the very output the project's own program
   prints from the ROM. All packages must write the same asset files and end with the same memory. A package that fails anything is deleted again.

**Linux and old systems** (kit/traps-tools.md: "a program linked here does not start on an older Linux"): packaging/linux/old_glibc.c (from ../dkc2) sends the
functions that got new versions in glibc 2.35, 2.38 and 2.43 to their old ones; make_packages.py reads `objdump -T` and refuses anything newer than **glibc 2.34**
(Ubuntu 22.04, Debian 12, Fedora 35) and any library but libc and libm. SDL is static and loads X11, Wayland, PulseAudio and the rest at run time if they are there.
Printed: "dkc3 needs libm.so.6 libc.so.6, glibc up to 2.34; dkc3_headless needs libm.so.6 libc.so.6, glibc up to 2.34". Not run on any such older system.

**Windows:** there is no cross compiler installed on this machine, and none was installed. The kit's way ("Works without root: unpack compiler and SDL2 into
`build/`") was already done in the sister project: `../dkc2/build/mingw-root/usr` (Ubuntu's packages gcc-mingw-w64-x86-64-posix 13, binutils-mingw-w64-x86-64,
mingw-w64-x86-64-dev, mingw-w64-common and their -base/-runtime packages, unpacked; probably with `apt download` and `dpkg -x`, the commands are not written down
there) and `../dkc2/build/sdl2-mingw/SDL2-2.32.10` (SDL's release for MinGW). make_packages.py reads both where they are (`--mingw`, `--sdl-windows`) and writes nothing
there. **For a fresh checkout on another computer these two have to be fetched first; that step was not run here.** The exe gets a manifest (UTF-8 file names,
high-density screens, long paths) and version information (packaging/windows/dkc3.rc); `dkc3.exe` opens no console, `dkc3_headless.exe` is a console program.
Printed: "dkc3.exe imports advapi32.dll comdlg32.dll gdi32.dll imm32.dll kernel32.dll msvcrt.dll ole32.dll oleaut32.dll setupapi.dll shell32.dll user32.dll
version.dll winmm.dll; dkc3_headless.exe imports kernel32.dll msvcrt.dll".

## What exists (trial packages: packaging/make_packages.py in the tree of part `start`, 2027-01-01, build/scratch/start/pack4.txt)
| file in build/packages | bytes | SHA-1 | the game's code |
|---|---|---|---|
| dkc3-linux-x86_64.tar.gz | 3,354,096 | 9f4843fb54d7b505794c436e80e521cfae5d6e44 | not inside |
| dkc3-windows-x86_64.zip | 2,744,648 | 992c0c46705bbf1d0fe19cf1cb959ff98e59c6c1 | not inside |
| dkc3-linux-x86_64-translated.tar.gz | 30,895,207 | b23754bdd0bdf81d5793ef5264728623bbe7bff0 | inside, translated |
| dkc3-windows-x86_64-translated.zip | 27,758,997 | f9ccc799e9eaf8c1b9e105da1be34cbf295aa0a7 | inside, translated |

They are of the tree on the front end's base of 2026-12-31 19:44, before the merge: trial packages. **The final ones are made by the lead with one command: `packaging/make_packages.py --jobs 2`** (or `make packages`).
How long: 45 minutes from an emptied folder on the shared, busy machine ("real 45m16s, user 48m29s"; compiling: Linux 32 s and 730 s, Windows 58 s and 693 s, the rest is checking and trying out). A run after a
small change compiles only what changed, but the translated code is made anew whenever a tool in `tools/` changed. The packages of 2026-12-25 (which kept a copy of the ROM) are superseded.

## What was tried, and how (2026-12-31; the same lines on the packages of 2027-01-01)
Each package is unpacked into a folder whose name has a space and an accent ("dkc3 é ..."), the ROM is given as "game é.sfc". All four printed the same:
- **dkc3** without a display (`SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy SDL_RENDER_DRIVER=software`, `DKC3_FAST`, `DKC3_ACTIONS`, its files in `--folder`): "took the ROM, wrote assets
  (1045 files, together 9679230634a8, give the ROM back), kept no copy; 600 ticks: frame 599, memory E61D8314; second start with no ROM anywhere: the same there, then two presses of Start,
  1600 ticks: frame 1599, memory 5AAFC2E4". The two memories are those the packages of 2026-12-25 printed with the ROM kept.
- **dkc3_headless**: "--import writes the same files; from them, with no ROM, 3 of 3 replays print what the reference prints from the ROM (13656 logic frames ...)": attract_1 (3274 logic frames),
  level58_3 (3049), toa_1 (7333); the reference is the tree's own `build/pc/dkc3_headless` with the ROM.
- The program's own folder held afterwards only what the package had.
- The two exes ran **under Wine, which is a test under Wine and not a test on Windows.** Nothing was run on Windows itself. The first try under Wine failed and found a fault: `dkc3_headless.exe`
  took its arguments in the system's old code page, the file functions want UTF-8, and the folder with "é" was "missing" (repaired in pc/src/main.c: the arguments come from the wide command line).
- A first run refused the translated Linux package for 37 bytes in every 4th byte of the program that are also a stripe of 00 and 01 in the ROM at $33AC31: the chance find this project's check of
  2026-12-25 already knew; its rule is in packaging/rom_check.py now, with a plant ("stripe").

## What a player does at the first start, what is refused, and what it says
1. Unpack the package, start `dkc3`. The start screen asks for the ROM: drop the file on the window, press Enter to choose it, put it beside the program, or name it on the command line.
2. The program writes the folder `assets` (1045 files, about two seconds of work and the disk's time) with the player's files: beside the program, or in the user's folder if nothing can be
   written there, or in `--folder`. It keeps no ROM. From then on it starts from that folder alone.

Refused, each with its sentence, and nothing is written:
| file given | what the program says |
|---|---|
| a packed archive (window program) | "... is a packed archive. Please unpack it first and give me the .sfc or .smc file inside." |
| another size | that it is not the game, and its size |
| the right size, another name inside | "... has the right size but is another game." |
| the Japanese edition | "... is the Japanese edition of the game. I need the American one (English and French), version 1.0." |
| another country or version | "... is another edition of the game (European, version 1.0). I need the American one (English and French), version 1.0." |
| the right game with changed bytes | "... is the right game, but some bytes of it were changed. I need an unchanged copy (SHA-1 d737e90d...)." |
A ROM with a copier's header of 512 bytes is taken. At a later start a file of `assets` that is missing or cannot be read is named ("The file assets/... is missing.", "... is damaged, or was changed in a
way the game cannot use: ..."), and the ROM once more repairs the folder; a file that was changed and still reads is used and named (docs/assets.md, "What happens to a file that is not as it was made").

## What a person must try by hand
No script can say these; none of them was done by a person yet.
1. Windows itself: unpack `dkc3-windows-x86_64.zip` into a new folder, start `dkc3.exe`. Does SmartScreen or a virus scanner stop it, and is "More info, Run anyway" enough?
2. The first start with the mouse: drop the ROM on the window; in a second new folder press Enter and choose it in the file dialog. Does the bar move, does the game start by itself?
3. Close, take the ROM away (also from the folder beside the program), start again: the game must come without a question.
4. Give a wrong file (a picture, a zip with the ROM in it, another game): is the sentence clear?
5. Put the program where nothing can be written ("Program Files", a read-only folder): it must say where it keeps its files instead.
6. Open a WAV of `assets/sound` and a PNG of `assets/sprites` in ordinary programs; change a dot or two in the PNG with a paint program that keeps the list of colours, start: the program must name the file
   and show the change. (A paint program that saves true colour makes a file that is refused by name: that is meant.)
7. Copy the folder with `assets` to another computer without the ROM and start there.
8. Linux on another distribution than this one: does `./dkc3` start, with sound, under X11 and under Wayland?
9. Play for a quarter of an hour: picture, sound by ear, a real controller.

## Untested, open
- **Nobody has played the program**, in any form. Not tested: a real display, sound by ear, a real controller, the file dialog, pace on a real screen, Windows itself,
  an older Linux, another distribution, macOS, ARM. The README in the packages says so.
- `packaging/build.sh` (a fresh clone and the ROM to a program for this computer; ../dkc1's, adapted) was run once, on Linux, in a fresh copy of the 450 files of the list with the ROM given by
  name: "build.sh: built build/pc/dkc3", 12 minutes with one job; that program prints for the recording attract_1 what the tree's own prints. `--windows`, macOS and MSYS2 were not run.
- The kit's builds "with gcc, clang, unsigned `char`, sanitizers and MinGW" were not compared: only gcc and MinGW, on the replays above.
- The interpreted program was compared on the three replays above and in the window program's two starts; the wider comparison of 2026-12-25 (155 replays) was not repeated. NATIVE (readable C) with it was not tried.
- A ROM of another edition was never at hand: the sentences for them were tested with this ROM's header changed.
- Which kind may be passed on (interpreted only, or the translated one too) is the user's decision; nothing here decides it.
- Packages are stale as soon as a source file changes: `packaging/make_packages.py --stale`.
