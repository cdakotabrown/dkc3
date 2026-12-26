# LakeSnes APU (vendored)

The SPC700 CPU, S-DSP and APU glue from [LakeSnes](https://github.com/angelo-wf/LakeSnes) by angelo_wf and
contributors, MIT license (`LICENSE.txt`), commit `9db90b86e46a377609305e298dd92d71cd1d4c8a`.

Local changes: `#include "snes.h"` became `lake_host.h`, and the `Snes` type `LakeHost` (the APU only reads
its `palTiming` flag), so these files don't clash with the port's own `pc/src/snes.h`. The timers' first
tick comes after SPC cycle 128 (timer 2: 16) instead of cycle 1, the phase Mesen2 has (lines marked `libble:`),
and `apu_cycle` calls `apu_cycle_hook` before every SPC cycle, which `pc/src/apu_glue.c` uses to stop the SPC
at an exact cycle, mid-instruction if need be (the SPC runs as a coroutine).
`dsp.c` is rewritten below its tables, `dsp.h` with it: LakeSnes worked out a whole sample at one instant every 32 SPC cycles; here `dsp_cycle` runs once per SPC cycle and does one of the chip's 32 steps (voice n+1 three
steps behind voice n, echo at steps 22-30, key-on read every second sample), reading registers at the step the chip reads them. Also: counter period 30720 (was 30721); a negative BRR nibble with shift 13-15 gives -2048 (was -4096);
the envelope for the bent increase is cleared at key-on; ENDX, ENVX and OUTX reach their registers some steps late; FLG as the chip uses it is `dsp->flg`. The formulas for interpolation, BRR filters and envelope are LakeSnes's.
Where the order of the 32 steps comes from: public research on the chip (blargg's timing findings, as general documentation such as fullsnes and the SNESdev wiki retells them), written from memory by an AI model that very probably
also remembers how other emulators' code is built (snes_spc, LGPL, and its descendants). No such code was opened, searched for or copied; the code is new, and each step was checked against Mesen2 by measurement (docs/parity.md).
`dsp->split` (dsp.c, "the tune and the effects apart") adds up beside the chip's sums what the game's sound effects give to them, for two separate volumes; it is not part of a state and changes nothing while both volumes are 1.
The PC port drives it from `pc/src/apu_glue.c`.
