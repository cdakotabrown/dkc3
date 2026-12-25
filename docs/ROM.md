# The cartridge

All values from 2026-12-24. "seen" means: seen in the runs named; nobody has looked further yet.

| | | source |
|---|---|---|
| title in the header | DONKEY KONG COUNTRY 3 | `tools/rominfo.py` |
| game code, maker, version | A3CE, "01" (extended header at $FFB0), 0 (V1.0) | header |
| region, year | North America ($01), NTSC; 1996 | header; the copyright screen (frame 1200) |
| languages | the file menu offers English and French | file name; picture at frame 1800 |
| size | 4,194,304 bytes, no copier header | file |
| SHA-1 | `d737e90d91dba8620fd5c2985eb6ff2cda7f23f9` | sha1sum |
| checksum | $B28C, valid | rominfo.py |
| mapping, speed | HiROM, FastROM (map mode $31) | header; the reset code sets $420D |
| chips | none (type $02) | header |
| SRAM, battery | 2 KiB with battery, used at $B0:6000 | header, Mesen2 (`SIZES ... sram 800`), reset code |
| vectors | reset $80C4, NMI $CA45 (to $80CA49), IRQ $CA6E (`sei, rti`) | header, ROM bytes |
| a frame's logic | runs inside the NMI (`jmp ($004A)`), sets the stack back to $01FF, goes to the mode's routine (`jml [$004E]`) | disassembly |
| wait for the next frame | `wai` at $80839A (main) and $8083C0; the logic is over one instruction before: $808397, $8083BD | `tools/lua/identify.lua`: 11,673 NMIs in three runs of 4500 frames, all but one found the program at one of the two. The one ($8091E5) is a frame whose logic took too long |
| code in RAM | none seen | `tools/lua/ram_exec.lua`: random input, seeds 1-2, 5000 frames; attract, 6000 frames |
| BG modes | 0, 1, 7, 9 (mode 1 with BG3 in front) seen; no hi-res or interlace seen ($2133 only gets 0) | `tools/lua/modes.lua`, same runs |
| HDMA | channels 1-7, to $210D $210F $2111 $2121 $2126 $212C $2130 $2131 $2132 | modes.lua |
| timer IRQ | never switched on ($4200 only gets $00, $01, $81) | modes.lua |
| sound | loader $B28273 and $B28485; $88 bytes from $ED0000 to sound RAM $04D8, then the driver, $67F words (3326 bytes) from $ED0088 to $0560, which starts at $0672. Rare's own family: **both are byte for byte the same as in DKC2** | disassembly, identify.lua; compared with `../dkc2/baserom/game.sfc` at $EE0000 |
| code | 51,337 instructions, 118,538 bytes decoded, 27,399 of the instructions never seen running (found by following jumps); banks $80 $B2 $B3 $B4 $B5 $B6 $B7 $B8 $B9 $BB $BC $BE | first coverage log, `make disasm` |

## What fits the method
No chip, no code in RAM seen, one clear end of a frame's logic, normal pads. The design is that of DKC2, for which disassembler, recompiler, runtime, renderer and lockstep exist in `../dkc2`.
Of the 51,337 decoded instructions 9612 (18.7 %) lie in runs of 32 or more instructions whose opcodes DKC2 has in the same order (11,221 in runs of 20 or more); operands were ignored, so this is a hint where to look, not a proof that code is the same.

## What needs extra work or is untested
- The logic runs in the NMI handler and never returns from it. Solved in `../dkc2`; to be checked here.
- Mode 7 is used. `../dkc2` has a renderer for it; to be compared with this game's pictures.
- French: texts exist twice, and tests need both languages.
- Many tables of code addresses. The disassembler found 95 (1396 entries) by itself; whether each is right is not checked.
- Addresses of DKC2 do not hold here (reset, NMI, waits and direct page are all elsewhere). Every name and script with an address has to be found again.

## Open
- Three times (attract mode, first at frame 3125) the wait at $80839A was reached with the stack at $01F6 instead of $01FF. Probably a wait from inside a routine; it matters for the runtime.
- Modes, HDMA and code in later worlds, bosses, bonus games and the end have not been seen.

## Results of the tool checks
| check | output |
|---|---|
| `tools/bin/ca65 --version` | `ca65 V2.19 - Git 77b648461` |
| script at frame 60 (`tools/lua/hello.lua`) | `HELLO frame 60`, exit 0 |
| seed 1 twice, all WRAM at frame 1000 | `BAAA4D45`, `BAAA4D45` |
| **frame 1000 cannot show that input arrives** | seed 2 and no input give `BAAA4D45`, too: the intro ignores the pad. So the next line uses frame 2500 |
| frame 2500: seed 1 twice / seed 2 / no input | `92527108`, `92527108` / `C1C7D58E` / `0874DCA3` |
| `tools/shots.py --frames 300,...,3600` | logo, title, file menu, name entry, world map |
| `make` | `OK: build/game.sfc matches` |

The assembler and the emulator were copied from `../dkc2/tools` (same pinned commits: cc65 77b6484, Mesen2 b9fa69d); `tools/setup.sh` ran on the copy. A build from nothing was not tried in this project.
