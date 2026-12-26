/* c/kernel.c: what everybody calls */
#ifndef KERNEL_H
#define KERNEL_H
#include "game.h"
enum { OAM_BUFFER = 0x0200, OAM_BUFFER_END = 0x0400 };
enum { FLAG_PAUSED = 0x0040, FLAG_SWAP_SIDES = 0x0200, FLAG2_ASK_PAUSE = 0x0010 };
enum { PAD_B = 0x8000, PAD_Y = 0x4000, PAD_SELECT = 0x2000, PAD_START = 0x1000, PAD_UP = 0x0800, PAD_DOWN = 0x0400, PAD_LEFT = 0x0200, PAD_RIGHT = 0x0100,
       PAD_A = 0x0080, PAD_X = 0x0040, PAD_L = 0x0020, PAD_R = 0x0010, PAD_NOT_A_PAD = 0x0007 };
u16  next_random(void);                                /* $808C60 */
u16  draw_from_bag(bool *was_last);                    /* $808EBE: 0..BagMask, each once before any comes again */
void clear_for_new_screen(void);                       /* $808CB0 */
void refill_bag(void);                                 /* $808EA8 */
void set_brightness(u16 brightness_and_fade);          /* $808501 */
void run_fade(void);                                   /* $808508 */
void hide_unused_sprites(void);                        /* $808992 */
void prepare_oam_dma(void);                            /* $808C43 */
void copy_to_vram(u16 source, u8 bank, u16 size);      /* $8087E0 */
u16  clear_memory(u16 address, u8 bank, u16 size);     /* $808CEC; size 0 = 64 KiB */
void send_palette(void);                               /* $808799 */
void polar(u16 length, u16 angle, u16 *along, u16 *across);     /* $808D5A */
bool read_pads(void);                                  /* $8089CA: the game is paused */
#endif
