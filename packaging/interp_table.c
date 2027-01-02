/* A program that holds none of the game's code (packaging/make_packages.py, docs/release.md). Template: make_packages.py fills in @HOOKS@ and writes the
 * result beside the generated files, as package_table.c. It is linked in place of game_table.c, game_NN.c and interp.c.
 *
 * No translated stretch exists here, so game_step() in pc/src/run.c finds nothing for any address and runs every instruction with the
 * interpreter, which fetches it from the player's ROM. The translated code calls the program at a few addresses, as an instruction starts
 * (tools/recomp.py: the end of a frame's logic, HOOKS, routines that exist as readable C); the generated interpreter does not, because it
 * only ran single instructions between translated ones. Here it does: PRE() is the place, right after EV() as in the translated code. */
#include "cpu.h"
#include "snes.h"

#undef PRE
/* a_: the address as the translated code names it, whichever mirror runs (after reset the game runs in bank $00): tools/disasm.py cpu_addr() */
#define PRE(pc) do { const uint32_t k_ = rom_key(pc); if (k_ != ~0u) { const uint32_t a_ = (k_ & 0x8000 ? 0x800000u : 0xC00000u) | k_; \
@HOOKS@
    if (native_mode && native_call(a_)) return; } } while (0)

#include "interp.c"                          /* the generated interpreter (build/pc/gen): a switch over the opcode, nothing of the game */

static const chunk_fn none[1];
const chunk_fn *const chunk_files[1] = { none };
const int chunks_per_file = 1, chunk_count = 0;
const uint32_t chunk_start[1] = { 0 };
