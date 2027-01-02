/* The whole machine as one block of bytes, and going on from such a block (pc/src/savestate.c). After snes-libble (same author).
 *
 * The translated game keeps nothing on the C stack while it waits for the next frame, so a state is taken and loaded only at that place:
 * inside `wai`, once for each frame of logic (checkpoint_hook, timing.c). A state is the CPU, the console with all its registers, the
 * scheduler of the picture, and the sound CPU. Loading jumps back into game_top(), which goes on inside the same `wai`.
 *
 * The block has fixed-width little-endian fields in a fixed order, so it does not depend on the compiler. The files of the player
 * (checksum, time, picture) are made in ui_states.c, the history for rewinding in rewind.c. */
#ifndef SAVESTATE_H
#define SAVESTATE_H
#include <stddef.h>
#include <stdint.h>

/* called at every checkpoint with the address to go on at; may save or load */
extern void (*checkpoint_hook)(uint32_t resume_pc);

void game_top(uint32_t reset_pc);                         /* runs the game, never returns; a loaded state starts anew in here */
size_t state_save(uint8_t **out, uint32_t resume_pc);     /* malloc'ed */
int state_load(const uint8_t *b, size_t n);               /* only from checkpoint_hook. Does not return; 0 = not a state */
uint8_t *state_battery(uint8_t *state);                   /* front (dkc3): the battery memory inside a state of this version */
int state_load_keep_battery(const uint8_t *b, size_t n);  /* the same, but the battery memory stays as it is now */
const char *state_difference(const uint8_t *a, const uint8_t *b, size_t n);     /* the first one between two of a size, the battery memory aside; NULL = the same */
const char *state_problem(const uint8_t *b, size_t n);    /* NULL = could be loaded, else a sentence. Nothing is changed */

void state_power_on(uint32_t reset_pc);                   /* once, after snes_init and timing_set_mode: remembers the machine as switched on */
void state_reset(void);                                   /* only from checkpoint_hook: off and on again, the battery memory stays. Does not return */

const char *state_field_names(void);                      /* for tests: the table's fields as written in savestate.c, with spaces between */
const char *state_unlisted(void);                         /* for tests: a member of Snes or Cpu that is not in the state, NULL = none */
#endif
