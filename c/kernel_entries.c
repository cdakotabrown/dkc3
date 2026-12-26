/* The kernel: the way in for other banks: jumps at $808009-$808086, three bytes each, in the order of the ROM. docs/kernel.md
 * Other banks call these with jsl (or jml, those marked LEAVE); each is the routine of its name and leaves what that one leaves. $808003, $808006 and
 * $80803C are the kernel's ways to the end of a frame and stay the runtime's (kernel_end() in pc/src/native.c). */
#include "game.h"

#define SAME_AS(routine) { void native_##routine(void); native_##routine(); }

NATIVE(0x8084EC, no_palette_free, RTL, A | X | Y | C | Z | N | V) { }              /* a bare `rtl`: called when no sprite palette is free (number $20 in A, probably for the makers) */
NATIVE(0x808027, enter_no_palette_free, RTL, A | X | Y | C | Z | N | V) { native_no_palette_free(); }
NATIVE(0x808009, enter_reset_registers_far, RTL, 0)             SAME_AS(reset_registers_far)  /* $808258 */
NATIVE(0x80800C, enter_clear_vram_far, RTL, 0)                  SAME_AS(clear_vram_far)       /* $808282 */
NATIVE(0x808018, enter_next_random, RTL, A | X | Y | C | N | Z) SAME_AS(next_random)          /* $808C60 */
NATIVE(0x80801B, enter_clear_for_new_screen, RTL, 0)            SAME_AS(clear_for_new_screen) /* $808CB0 */
NATIVE(0x808024, enter_set_brightness, RTL, A | X)              SAME_AS(set_brightness)       /* $808501 */
NATIVE(0x80802A, enter_save_game_far, RTL, 0)                   SAME_AS(save_game_far)        /* $8091A3 */
NATIVE(0x808033, enter_merge_upper_planes, RTL, 0)              SAME_AS(merge_upper_planes)   /* $808D2B */
NATIVE(0x808039, enter_begin_level_mode, LEAVE, A | X)          SAME_AS(begin_level_mode)     /* $8084C7 */
NATIVE(0x80803F, enter_next_demo, LEAVE, A | X)                 SAME_AS(next_demo)            /* $808EE6 */
NATIVE(0x808045, enter_file_menu_begins, LEAVE, A | X)          SAME_AS(file_menu_begins)     /* $809489 */
NATIVE(0x808048, enter_totals_begin, LEAVE, A | X)              SAME_AS(totals_begin)         /* $80AE3E */
NATIVE(0x80804B, enter_swap_players_far, RTL, 0)                SAME_AS(swap_players_far)     /* $809399 */
NATIVE(0x80804E, enter_run_flash, RTL, 0)                       SAME_AS(run_flash)            /* $8086C9 */
NATIVE(0x808051, enter_cast_next, LEAVE, A)                     SAME_AS(cast_next)            /* $80B2C8 */
NATIVE(0x80805A, enter_times_begin, LEAVE, A | X)               SAME_AS(times_begin)          /* $80B593 */
NATIVE(0x80805D, enter_record_time, RTL, C)                     SAME_AS(record_time)          /* $80B4C8 */
NATIVE(0x808066, enter_load_game, RTL, 0)                       SAME_AS(load_game)            /* $8092EB */
NATIVE(0x80806F, enter_clear_text_rows, RTL, X)                 SAME_AS(clear_text_rows)      /* $80BCDC */
NATIVE(0x80807B, enter_tint_palette, RTL, 0)                    SAME_AS(tint_palette)         /* $80C05A */
NATIVE(0x80807E, enter_fill_073c, RTL, 0)                       SAME_AS(fill_073c)            /* $80C0F1 */
NATIVE(0x808081, enter_empty_073c, RTL, 0)                      SAME_AS(empty_073c)           /* $80C104 */
NATIVE(0x808084, enter_winner_begins, LEAVE, A | X)             SAME_AS(winner_begins)        /* $80C114 */
