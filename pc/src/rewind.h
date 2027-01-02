/* The history behind the newest checkpoint, for going back in time (pc/src/rewind.c). */
#ifndef REWIND_H
#define REWIND_H
#include <stddef.h>
#include <stdint.h>

void rewind_open(size_t most_bytes);              /* 0 = keep nothing; also throws away what is there */
void rewind_push(uint32_t resume_pc);             /* at a checkpoint: the state now */
void rewind_jump(const uint8_t *state, size_t size);      /* the game is about to go on from this state: going back leads across the jump */
void rewind_pad(const uint16_t joy[2]);           /* what the console has just read from the pads */

/* Going back. The picture of a frame is only whole if the frame before it was drawn too (a checkpoint lies in the middle of the
 * picture), so a step loads the state two frames before the wanted one and runs the game with the same buttons up to it.
 * At each checkpoint while the player holds the key:
 *   rewind_step()  does not return if there is an older frame: the game goes on in the past. 0 = that was the oldest
 * and between two steps, at the checkpoints on the way:
 *   rewind_arrived()  counts them; nonzero = this is the wanted frame: show it, then the next step, or go on playing from here */
int rewind_step(void);
int rewind_arrived(uint32_t resume_pc);
void rewind_let_go(void);                         /* at the wanted frame: the game goes on from here. Also before the program ends */
int rewind_running(void);                         /* between rewind_step and the wanted frame */
int rewind_replay(uint16_t joy[2]);               /* then: the buttons of that time; 0 = none are known */

int rewind_is_open(void);
size_t rewind_depth(void);                        /* frames */
size_t rewind_bytes(void);
extern unsigned long rewind_wrong;                /* arrived at a frame that was not the one of the history: must stay 0 */
#endif
