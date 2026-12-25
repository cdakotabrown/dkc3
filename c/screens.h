/* What the screens of bank $B2 share: c/sound_intro.c (before the game), c/screens.c (before a bonus level, the cave of the queen). docs/screens.md */
#ifndef SCREENS_H
#define SCREENS_H
#include "game.h"
#include "kernel.h"
#define FadeBegun        W16(0x00BC)            /* 1: the screen is fading out */
#define ScreenTime       W16(0x00F4)            /* frames since the mode began: the frame routines $808370 and $808362 count it */
#define DmaAndHdma       W16(0x04E4)            /* goes to $420B and $420C at the start of a frame */
void no_hdma(void);                             /* $B28521 */
u16  begin_fade_out(void);                      /* $B28603: once; what the original leaves in A */
bool screen_fade_is_over(void);                        /* $B28612: one step of the fade; true when the screen is black */
void run_screen_objects(void);                  /* the engine's loop over the objects, $BB85C1 */
bool screen_object_is_sane(u16 o);              /* an object as the game makes it: what run_screen_objects() asks of each */
void window_circle(u16 radius);                 /* $B29BCE, c/sound_window.c: the window's edges for a circle around 128, 128; 0 = nothing is changed */
void draw_wavy_texts(void);                     /* $B29816 (others call $B284CD): the first object of the list at TextList as a line of letters that go up and down */
#endif
