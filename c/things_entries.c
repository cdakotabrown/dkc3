/* Things: the way in for other banks: the jumps at $B58000-$B58047, three bytes each, in the order of the ROM; the others of that list are with their routines. docs/things.md
 * Other banks call these with jsl (or jml, those marked OBJ and LEAVE); each is the routine of its name and leaves what that one leaves. */
#include "game.h"

#define SAME_AS(routine) { void native_##routine(void); native_##routine(); }

NATIVE(0xB5F182, bare_rtl, RTL, A | X | Y | C | Z | N | V)       { }              /* a bare `rtl`, which $B5F17E calls, too */
NATIVE(0xB58000, enter_bare_rtl, RTL, A | X | Y | C | Z | N | V) SAME_AS(bare_rtl) /* $B5F182 */
NATIVE(0xB58006, enter_random_below, RTL, A | X | Y | C) SAME_AS(random_below)        /* $B5F2B9 */
NATIVE(0xB58009, enter_random_step, RTL, A | X | Y)      SAME_AS(random_step)         /* $B5F2F6 */
NATIVE(0xB58015, enter_divide_fixed, RTL, A)             SAME_AS(divide_fixed)        /* $B5F31C */
NATIVE(0xB58018, enter_tmp_times, RTL, A | X | Y)        SAME_AS(tmp_times)           /* $B5F1E4 */
NATIVE(0xB5801B, enter_direction_to, RTL, A | X | Y)     SAME_AS(direction_to)        /* $B5F1F8 */
NATIVE(0xB58027, enter_move_hidden_place, RTL, X | C)    SAME_AS(move_hidden_place)   /* $B5F183 */
NATIVE(0xB5802A, enter_set_collides_bit, RTL, X)         SAME_AS(set_collides_bit)    /* $B5F14A */
NATIVE(0xB5802D, enter_clear_collides_bit, RTL, X)       SAME_AS(clear_collides_bit)  /* $B5F152 */
NATIVE(0xB58033, enter_leave_when_dark, RTL, 0)          SAME_AS(leave_when_dark_far) /* $B5F0F7 */
NATIVE(0xB58039, enter_spawn_splash, RTL, X | Y)         SAME_AS(spawn_splash_far)    /* $B5B3BC */
NATIVE(0xB5803F, enter_lab_swap_palette, RTL, X | Y)     SAME_AS(lab_swap_palette)    /* $B5E98A */
NATIVE(0xB58042, enter_lab_set_barrel_wait, RTL, 0)      SAME_AS(lab_set_barrel_wait) /* $B5E40B */
NATIVE(0xB58045, enter_move_along, RTL, Y)               SAME_AS(move_along_far)      /* $B5CC29 */
