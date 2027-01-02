/* Less button delay (pc/src/early.c): the next picture, before the console sends it. For the front ends:
 *
 *   early_on = 1;                                   may change at any time; off = nothing here runs
 *   const VideoPicture *p = early_picture();        in frontend_vblank(), in place of video_picture(). NULL: the picture shown last is still the right one
 *
 * hook_logic_done() and hook_mode_change() are called in the copy, too: while early_running they must not count or keep anything. How it works: docs/frontend.md, "Less button delay". */
#ifndef EARLY_H
#define EARLY_H
#include <stdint.h>
#include "video.h"
#include "video_wide.h"

extern int early_on;
extern int early_go_on;                         /* 1 normally: the copy works out the coming frame with the buttons held so far; 0, for tests: it stops when it asks for them */
const VideoPicture *early_picture(void);
const WidePicture *early_wide_picture(void);    /* the same for the wide view, in place of wide_picture() */
int early_is_next(void);                        /* early_picture() is the coming picture, whole, whatever happened to the present one */
extern unsigned long early_made, early_missed;  /* for tests: vblanks with a coming picture; without one */
extern unsigned long early_port_reads;          /* for tests: how often the last copy asked the sound CPU, which does not answer it. Thousands: it waited in vain */

/* ---- between timing.c, bus.c, video_beam.c, native code and early.c only ---- */
extern int early_running;                       /* the machine is a copy: nothing may be shown, heard, read from the player or kept */
extern uint8_t early_due;                       /* line 224 has begun: at the next instruction the copy is made */
extern int early_covers;                        /* the picture being sent has been shown already: need not be drawn */
void early_run(uint32_t pc, int asleep);        /* at an instruction's beginning, or in a wai (pc: behind it) */
void early_vblank(void);                        /* line 225 of the copy: the second one is the end */
void early_pads(void);                          /* the copy reads the pads... */
void early_screen(uint8_t v);                   /* ...and writes $2100 */
void early_shown(void);                         /* frontend_vblank() is over */
void early_forget(void);                        /* a state was loaded */
#endif
