/* c/boot.c: the kernel's part around the start of the console and of a game. docs/boot.md */
#ifndef BOOT_H
#define BOOT_H
#include "game.h"
#define StartFlags       W16(0x06AB)            /* START_...; kept when memory is cleared */
enum { START_WAS_RESET = 1 /* the console was reset, not switched on; also set when the still picture has been shown */,
       START_BUTTON = 2 /* a button ended one of the screens before the game */, START_SEEN_ALL = 4 /* the still picture has been shown twice (probably: once round) */ };
void reset_registers(void);                     /* $8081C5 (others call $808009): the picture is off, every register has its first value */
void clear_vram(void);                          /* $80825E (others call $80800C) */
void new_game(void);                            /* $808411 (others call $808042): the game's course from the beginning */
void spawn_screen_kong(void);                   /* $808669 (others call $808057) */
void send_flash_palette(void);                  /* $8087F9: send_palette() while the flash runs ($1D8B set) */
bool flash_rows_in_reach(void);                 /* what begin_flash() ($808550) asks of the palette slots $073E-$074A */
#endif
