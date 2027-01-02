# Code by others in this project
This project is MIT ([LICENSE](../LICENSE)). The game itself belongs to its makers; nothing of it is here.

## In the repository
| what | where | licence |
|---|---|---|
| LakeSnes: SPC700 and S-DSP emulation, changed here (pc/3rd/lakesnes/README.md) | pc/3rd/lakesnes | MIT, pc/3rd/lakesnes/LICENSE.txt |
| Umihara Kawase project (same author): tools and parts of the front end | tools/, pc/src (each file names it), packaging/rom_check.py, packaging/make_packages.py, packaging/linux/, packaging/windows/ | MIT, umihara-kawase.txt |
| snes-libble (same author, unpublished): recompiler, runtime | tools/recomp.py, pc/src | the author's own |

From the sister projects Donkey Kong Country and Donkey Kong Country 2 (same author, MIT as this project), each file says so at its head:
- the front end behind `pc/src/game_port.h` (part `front`, 2026-12-31) and `pc/src/assets_files.c/.h` (whole files, folders, CRC-32, SHA-1; ../dkc1, taken 2026-12-31);
- `pc/src/assets_png.c`: the inflate routine from ../dkc2 (2026-12-25), the deflate routine (`zlib_pack`) from ../dkc1/pc/src/assets_png.c (2026-12-31);
- the order of events of `pc/src/assets.c` (assets.new, list last, read back, rename) after ../dkc1/pc/src/assets.c; `tools/check_start.py` after ../dkc1's;
- `packaging/leak_check.py`, `rom_check.py`, `audit.py`, `take_rom.py`, `build.sh`, `packages.mk` from ../dkc1/packaging (2026-12-31), adapted to this game's catalogue.

## In a program that is built from it, and so in the packages
| what | how it gets in | licence |
|---|---|---|
| LakeSnes | compiled in | MIT, as above |
| SDL2 (window, sound, controllers) | built by `packaging/build.sh` on the player's system: the system's shared library, not part of the program. Linux package: SDL2 2.32.10 built from its source, linked statically (packaging/linux/build_sdl2.sh). Windows package: SDL2 2.32.10's MinGW development archive from SDL's releases, linked statically | zlib licence, SDL2.txt |
| MinGW-w64 runtime, libgcc, winpthreads | Windows only: linked statically by the compiler | MinGW-w64: Zope Public License 2.1 and others, all permissive (its COPYING.MinGW-w64-runtime.txt); libgcc: GPL-3 with the GCC Runtime Library Exception, which allows this; winpthreads: MIT and BSD |
| the game's code, translated to C | only in the packages named `-translated`: made from the ROM by tools/recomp.py | not ours and not free; whether such a package may be passed on is the user's decision (docs/release.md) |

The packages carry these texts in licences/ (packaging/make_packages.py refuses to make one without them): SDL2.txt, lakesnes.txt, umihara-kawase.txt, dkc3.txt (this project's own LICENSE),
and for Windows MinGW-w64.txt.

## Only used while working, not part of any program
cc65 (zlib licence) and Mesen2 (GPL-3), both built from source into tools/ by tools/setup.sh, never linked or copied; MinGW-w64 as a compiler; Python.
