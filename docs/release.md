# Packages (phase 15)
State of 2026-12-25. **Nothing is published**: the packages are files in `build/packages/` (ignored by git) for the user to look at. No upload, release, push, commit
or tag was made, and phase 16 is not begun. The phase's entry condition in the kit, "`make test-long` passes", is **not met**: that target does not exist yet
(CLAUDE.md, Commands). What is here is the method and a first set of packages, to be made again when the program is ready (they go stale with each change).

## What a package is
From kit/4-player.md, phase 15: "A package contains the program, a README for players and the licences of other people's code. Nothing else: check against a list of
allowed files." And the kit's README: "packages for Windows and Linux, without anything of the game in them".

| in the package | what |
|---|---|
| `dkc3`, `dkc3.exe` | the window program (pc/src/sdl_main.c and the ui_*.c files, on SDL2) |
| `dkc3_headless`, `dkc3_headless.exe` | the program without window and sound, the one all comparisons with the original use |
| `README.txt` | for the player (tools/package_readme.txt): which ROM, how to start, keys, where the files go, what is untested |
| `licences/*.txt` | the licence of every part that is linked in and was not written for this project (below) |

**What the player brings:** their own ROM, USA version 1.0, 4,194,304 bytes (or 512 more with a copier's header), SHA-1 `d737e90d91dba8620fd5c2985eb6ff2cda7f23f9`
(docs/ROM.md, baserom/game.sha1). Other files are refused with a sentence that says why (pc/src/sdl_main.c `take_rom`).

**How the program gets the game's data** (docs/runtime.md): the first name on the command line, a ROM or a folder of asset files that `tools/assets_extract.py` made from
the ROM; else the copy `dkc3.sfc` in the player's folder; else a ROM beside the program; else the start screen asks. The window program copies the ROM once into
the player's folder (`~/.local/share/dkc3/`, `%APPDATA%\dkc3\`, or `--folder`). The headless program takes ROM or folder as its first argument, each time.
The package itself holds no ROM, no asset file, no saved state, no picture: tools/package.py refuses every file that is not on its list, and tools/package_check.py
looks into each file.

**Licences of what is linked in** (`objdump -p` of the programs, the link lines of Makefile and pc/window.mk, licences/README.md):

| part | how it is in the program | licence, file in the package |
|---|---|---|
| SDL2 2.32.10 | static: built here from source for Linux (tools/package_sdl2.sh), SDL's MinGW release for Windows | zlib licence, `licences/SDL2.txt` (the LICENSE.txt that comes with each) |
| LakeSnes (sound chip) | pc/3rd/lakesnes, compiled in | MIT, `licences/lakesnes.txt` (its LICENSE.txt) |
| Umihara Kawase project (same author): parts of the front end and tools | pc/src (each file names it) | MIT, `licences/umihara-kawase.txt` |
| MinGW-w64 runtime, winpthreads, libgcc (Windows only) | static | `licences/MinGW-w64.txt` (the `copyright` file of Ubuntu's mingw-w64-common); libgcc under the GCC runtime exception |
| glibc (Linux) | **not** in the package: `libc.so.6`, `libm.so.6` of the player's system, versions up to 2.34 | none needed |
| the inflate routine from ../dkc2, recompiler and runtime from snes-libble | pc/src, tools | the same author's own (licences/README.md); no file |

Missing: **the project's own licence text.** The user decided on MIT, but no LICENSE file exists in the tree (the name on it is the user's to give). The README of
the package says "under the MIT licence"; the text has to go in before anything is passed on. This is open, see the proposals at the end.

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
no 32 bytes in common with the ROM (measured: tools/package_check.py finds nothing in the `-translated` packages), so the kit's exit check passes. But the code is
"extracted from" the ROM in the sense of hard rule 1, and a package with it is not "without anything of the game". The kit was written from one hand-written port
that was packaged and one translated port (Libble Rabble) that never was ("Not published", kit/tools.md), so the case did not come up. The sister project ../dkc2
packaged its translated program; its check passed for the same reason. **What the kit says to do about it: nothing explicit.** Its rules taken at their word leave one
way: the game's code stays out, and the program gets it from the player's ROM.

**That way exists and was built here.** recomp.py also writes `interp.c`, the same statements as a switch over the opcode with the operand fetched at run time: an
interpreter for the console's processor that holds nothing of the game. tools/package.py links a program from the runtime, the readable C and this interpreter
alone (tools/package_interp_table.c: no translated stretch, and the three kinds of calls the translated code makes into the program at an instruction's start: end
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
others are called `-translated`, their README says in its first paragraph what they hold, and package.py and package_check.py print for each that the game's code is
inside and that passing it on needs the user's decision. **Recommendation:** pass on the interpreted packages only; then the kit's sentence holds as written. If the
user wants the translated ones passed on, that is a decision for docs/DECISIONS.md, with its reason.

The readable C (c/) is in both kinds, linked but used only with `NATIVE` set. It is written by hand from the game's behaviour, which is what the user asked for and
put under MIT (CLAUDE.md, "Decided by the user"); the kit's hand-written project published exactly that. It reads tables from the ROM by address and holds none
(docs/PORT.md, Rules), and the leak check found none.

## The leak check: tools/package_check.py
`tools/package_check.py package...` looks into every file of each package (.tar.gz, .zip; a plain file as it is) and ends with status 1 if
- **a.** 32 bytes in a row also occur in the ROM (the kit's number; the 64 that were asked for are covered by it; `--run N` changes it). Each file is also read as if
  its bytes were spread out to 16 or 32 bits. Not counted, as in ../dkc2: runs that are blank but for fewer than 8 bytes, that deflate to 10 bytes or less, or that
  count in even steps with at most two breaks. Two exceptions were added here, each for a find that was looked at byte by byte (the comments in the script give the
  offsets): 4 or more equal bytes followed by a perfect ramp (zeros, then the 16-bit numbers 0 to 31, a constant of the compiler's in both Linux programs; the ROM has
  zeros and then 0 to 20 at $297FAF), and, only in the spread-out views, runs of two values (every 4th byte of a table of the program's own addresses is 00 or 01;
  the ROM has such a stripe at $33AC31; ../dkc2 had the same rule for 00 and FF);
- **b.** this computer's home path, the project's path, the host's name or `home/<user>` is inside, or any path into anybody's home folder (under `/home/`, `/Users/`,
  `C:\Users\`, `/mnt/<letter>/`), as text of 8 or of 16 bits a letter;
- **c.** an email address is inside (the licences of other people's code aside: they name their authors), or the name or address that git or the system know for this
  user. Names the user publishes under are in tools/package_public_names.txt (now: the account name that kit/tools.md and licences/umihara-kawase.txt already show);
- **d.** a file is not on the list of what a package may hold, or is empty.

It cannot see data that was compressed or converted, and it says so: for a `-translated` package it prints a NOTE that the game's code is inside.

`tools/package_check.py --plant` spoils a file in each way; 2026-12-25: "plants: 17 of 17 as they should be". Failing, as printed (paths cut by the script; the planted address is left out here, so that this file passes the same check):
```
PLANTED 40 bytes of the ROM in the README: FAILS (as it should be)
    ROM DATA in README.txt: 40 bytes at $3E8 are ROM offset $200000: 80 02 1a c9 00 02 86 d2 86 e6 c4 22 87 4f 88 34...
PLANTED 40 bytes of the ROM, one in each 32-bit number, in a program: FAILS (as it should be)
    ROM DATA in dkc3 (every 4th byte from 0): 40 bytes at $FA are ROM offset $200000: 80 02 1a c9 00 02 86 d2 86 e6 c4 22 87 4f 88 34...
PLANTED 8 zeros, then 32 bytes of the ROM: FAILS (as it should be)
PLANTED this computer's home path in a program: FAILS (as it should be)
    PATH in dkc3: a path of somebody's computer: /home/<cut>
PLANTED the user name in a Windows path, 16 bits a letter: FAILS (as it should be)
    PATH in dkc3.exe: a path of somebody's computer: C:\Users\<cut>
PLANTED the project's path in a program: FAILS (as it should be)
PLANTED the host's name in the README: FAILS (as it should be)
PLANTED an email address in the README: FAILS (as it should be)
    EMAIL in README.txt: (the planted address)
PLANTED a file that is not on the list: FAILS (as it should be)
    NOT ON THE LIST: notes/todo.txt does not belong into a package
PLANTED an empty file: FAILS (as it should be)
PLANTED the address git knows for this user, in a licence: FAILS (as it should be)
```
Passing on purpose: a clean file, 31 bytes of the ROM, zeros followed by a ramp, the table of addresses, an email address inside a licence, the public account name.
Not a plant but real: the project's own `build/pc/dkc3_headless` given to the script FAILS with the project's path (it has debug information), and package.py's
check of libraries says of `build/pc/dkc3` "NOT PACKAGED: dkc3 needs libSDL2-2.0.so.0". The packages' programs are built without `-g`, with `-ffile-prefix-map`, and
stripped.

A user name of three letters or fewer is not looked for as a bare word (it is part of too many words); it is found as part of a path.

## How the packages are made
On Ubuntu 26.04 under WSL2 (gcc 15.2.0, glibc 2.43), from the tree as it was on 2026-12-25 at 09:24 (other agents were changing c/ at the time; the runs of 08:46 and 09:19 gave the same results). These are the commands that were run:
```
tools/package_sdl2.sh 2             # once: downloads SDL2 2.32.10 (SHA-256 checked), builds a static library into build/scratch/release/sdl2-linux
tools/package.py                    # the four packages into build/packages, or NOT PACKAGED and why
tools/package_check.py --plant      # the leak check's own test
tools/package_check.py build/packages/dkc3-*        # the leak check alone
tools/package.py --stale            # are the packages older than the newest source file?
```
`tools/package.py` does, in this order:
1. **A clean copy** of what git would take (`git ls-files` and `git ls-files --others --exclude-standard`; the tree has no commit yet: 419 files) into
   `build/scratch/release/tree`, and the ROM into its `baserom/`. So a fresh checkout plus the ROM is what gets built; a file that exists only on this machine would
   be missing there and the build would fail. Nothing was missing.
2. In the copy: `make disasm PY=python3` ("99277 instructions (235346 bytes; 38233 statically inferred)") and `python3 tools/recomp.py`.
3. `make pc window` in the copy with the copy's own Makefile, for each system and each kind, with flags given on the command line: `PCB=build/rel-linux`,
   `PC_CFLAGS`/`PC_GENFLAGS` without `-g` and with `-ffile-prefix-map=<copy>=.`, `SDL_CONFIG=tools/package_sdl_config.sh`, `PC_LDFLAGS=-s old_glibc.o -Wl,--wrap=...`;
   for Windows `PC_CC=<MinGW>/bin/x86_64-w64-mingw32-gcc-posix`, `SDL_CONFIG=tools/win_sdl_config.sh`, `PC_DEFS=-D__USE_MINGW_ANSI_STDIO=1`,
   `PC_LDFLAGS=-s -static -mwindows resources.o`; for the interpreted kind `GEN=package_table`. One line of the Makefile is changed in a private copy
   (`build/scratch/release/Makefile.release`): the headless program's link line takes no flags (proposal below).
4. The checks of "What a package is", the leak check, and the try-out; a package that fails any of them is deleted again.

**Linux and old systems** (kit/traps-tools.md: "a program linked here does not start on an older Linux"): tools/package_old_glibc.c (from ../dkc2) sends the
functions that got new versions in glibc 2.35, 2.38 and 2.43 to their old ones; package.py reads `objdump -T` and refuses anything newer than **glibc 2.34**
(Ubuntu 22.04, Debian 12, Fedora 35) and any library but libc and libm. SDL is static and loads X11, Wayland, PulseAudio and the rest at run time if they are there.
Printed: "dkc3 needs libm.so.6 libc.so.6, glibc up to 2.34; dkc3_headless needs libm.so.6 libc.so.6, glibc up to 2.34". Not run on any such older system.

**Windows:** there is no cross compiler installed on this machine, and none was installed. The kit's way ("Works without root: unpack compiler and SDL2 into
`build/`") was already done in the sister project: `../dkc2/build/mingw-root/usr` (Ubuntu's packages gcc-mingw-w64-x86-64-posix 13, binutils-mingw-w64-x86-64,
mingw-w64-x86-64-dev, mingw-w64-common and their -base/-runtime packages, unpacked; probably with `apt download` and `dpkg -x`, the commands are not written down
there) and `../dkc2/build/sdl2-mingw/SDL2-2.32.10` (SDL's release for MinGW). package.py reads both where they are (`--mingw`, `--sdl-windows`) and writes nothing
there. **For a fresh checkout on another computer these two have to be fetched first; that step was not run here.** The exe gets a manifest (UTF-8 file names,
high-density screens, long paths) and version information (tools/package_windows.rc); `dkc3.exe` opens no console, `dkc3_headless.exe` is a console program.
Printed: "dkc3.exe imports advapi32.dll comdlg32.dll gdi32.dll imm32.dll kernel32.dll msvcrt.dll ole32.dll oleaut32.dll setupapi.dll shell32.dll user32.dll
version.dll winmm.dll; dkc3_headless.exe imports kernel32.dll msvcrt.dll".

## What exists (tools/package.py, 2026-12-25 09:25, build/scratch/release/package7.txt)
| file in build/packages | bytes | SHA-1 | the game's code |
|---|---|---|---|
| dkc3-linux-x86_64.tar.gz | 3,020,358 | 26f7c4ae7bd79a86a8e8093a711f95848e466305 | not inside |
| dkc3-windows-x86_64.zip | 2,425,007 | 062f9f36cc7dcd3b378cca4413d6c0698be78daa | not inside |
| dkc3-linux-x86_64-translated.tar.gz | 30,526,175 | a05b4ed601979058b6d9dd89fbbfb1d6574c9d12 | inside, translated |
| dkc3-windows-x86_64-translated.zip | 27,435,883 | 56dd571392e858f927998debbb0300508d284405 | inside, translated |

Two runs from the same tree (09:19 and 09:25) gave the two Linux packages byte for byte the same. The two Windows packages differed: the exes were linked
anew and carry the time of linking (open: `-Wl,--no-insert-timestamp`). Not tried on a second machine. Inside, Linux: README.txt 4292, dkc3 5,311,000, dkc3_headless 2,788,088,
licences/SDL2.txt 884, lakesnes.txt 1088, umihara-kawase.txt 1069. Windows: README.txt 4452, dkc3.exe 4,265,472, dkc3_headless.exe 2,479,616, licences as before
(with CR LF) and MinGW-w64.txt 44,918.

## What was tried, and how
Each package is unpacked into a folder whose name has a space and an accent ("dkc3 é ..."), the ROM is given as "game é.sfc". All four printed the same:
- **dkc3_headless** with `--parity`, the ROM and a replay from build/lockstep: its whole output (the fingerprints of memory after each logic frame and the beam's
  position) has the same SHA-1 as that of the project's `build/pc/dkc3_headless` (built 08:16 from the tree of that time; its translated code comes from an older
  `build/disasm.json` than the copy's, which changes nothing that is printed). "3 of 3 replays print what the reference prints (13232 logic frames ...)":
  attract_1 (2850 logic frames, SHA-1 e0f67a54654d...), level58_3 (3049, 6aa10b632d07...), toa_1 (7333, f3d1249b5d0c...).
- **dkc3** without a display (`SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy SDL_RENDER_DRIVER=software`, `DKC3_FAST`, `DKC3_ACTIONS`): "took the ROM, 600 ticks:
  frame 599, memory E61D8314; second start from its copy: the same there, then two presses of Start, 1600 ticks: frame 1599, memory 5AAFC2E4". Its files went to
  `--folder`; the program's own folder held afterwards only what the package had.
- The two exes ran **under Wine 10.0, which is a test under Wine and not a test on Windows.** Nothing was run on Windows itself.
- More for the interpreted Linux program, because it is new (build/scratch/release/many.sh; with the programs of the run before the last, 08:46): every second
  replay of build/lockstep that is not a plain level and every eighth level replay, output and exit status against `build/pc/dkc3_headless`: "155 of 155 replays:
  the interpreted program prints what the reference prints". How many of them end early in both programs was not counted.
- tools/check_window.py with the window program of the unpacked interpreted Linux package (again that of 08:46), five of its tests (the others were not run): first_start,
  rom_beside_program, states_title ("2068 frames of logic, pictures [256] wide"), rewind_same, as_headless ("3 of 3 identical; after the reset 491 of 491 frames as
  after switching on"): "check_window: all passed".

## Untested, open
- **Nobody has played the program**, in any form. Not tested: a real display, sound by ear, a real controller, the file dialog, pace on a real screen, Windows itself,
  an older Linux, another distribution, macOS, ARM. The README in the packages says so.
- The kit's entry condition (`make test-long`) is not met; the kit's builds "with gcc, clang, unsigned `char`, sanitizers and MinGW" were not compared here: only gcc
  and MinGW, on the replays above.
- package.py's refusals other than the leak check (file list, missing licence, library, glibc, stale program) have no planted test of their own as ../dkc2 has
  (`--plant`); the library and path refusals were seen on the project's own build, as said above.
- The interpreted program was compared on the replays named above, not on all 567, and not in the window program beyond the tests named. NATIVE (readable C) with
  it was not tried.
- The window program keeps the ROM as `dkc3.sfc` in the player's folder; the folder of asset files is made by a Python tool that is not in the package. So a player
  cannot make that folder with a package alone (phase 14 is open).
- No LICENSE file for our own code; no decision on the translated packages.
- Packages are stale as soon as a source file changes: `tools/package.py --stale` (at 09:31: all four "up to date", newest source 09:24 tools/package_check.py; at 09:05 it had said STALE of the packages of 08:46). While other agents work, package.py says how many files of the tree changed
  after its copy was taken.
