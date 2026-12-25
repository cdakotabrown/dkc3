/* The Kongs, 12: the way in for other banks: 34 jumps at $B8805A-$B880BF, three bytes each, in the order of the ROM. docs/kongs.md
 * Other banks call these with jsl; each is the routine of its name and leaves what that one leaves. $B8809C is in c/kong_start.c. */
#include "kong.h"

#define SAME_AS(routine) { void native_##routine(void); native_##routine(); }

NATIVE(0xB8805A, enter_set_active_kong, RTL, X | C)               SAME_AS(set_active_kong)           /* $B89C62 */
NATIVE(0xB8805D, enter_start_kongs, RTL, 0)                       SAME_AS(start_kongs)               /* $B89CBD */
NATIVE(0xB88060, enter_normal_fall_max, RTL, X | Y)               SAME_AS(normal_fall_max)           /* $B8E198 */
NATIVE(0xB88063, enter_begin_free_flight, RTL, 0)                 SAME_AS(begin_free_flight)         /* $B8E369 */
NATIVE(0xB88066, enter_free_flight, RTL, 0)                       SAME_AS(free_flight)               /* $B8E3A3 */
NATIVE(0xB88069, enter_request, RTL, X | Y | C)                   SAME_AS(request)                   /* $B882B6 */
NATIVE(0xB8806C, enter_run_request, RTL, 0)                       SAME_AS(run_request)               /* $B882E6 */
NATIVE(0xB8806F, enter_make_kongs_1, RTL, 0)                      SAME_AS(make_kongs_1)              /* $B89EC6 */
NATIVE(0xB88072, enter_make_kongs_2, RTL, Y)                      SAME_AS(make_kongs_2)              /* $B89EFB */
NATIVE(0xB88075, enter_gravity_rising, RTL, X | Y)                SAME_AS(gravity_rising)            /* $B8E15A */
NATIVE(0xB88078, enter_gravity_falling, RTL, X | Y)               SAME_AS(gravity_falling)           /* $B8E179 */
NATIVE(0xB8807B, enter_other_object_has_flag, RTL, X | Y | C)     SAME_AS(other_object_has_flag)     /* $B8E22A */
NATIVE(0xB8807E, enter_leave_level, RTL, 0)                       SAME_AS(leave_level)               /* $B8837A */
NATIVE(0xB88081, enter_add_lives, RTL, X)                         SAME_AS(add_lives)                 /* $B880DB */
NATIVE(0xB88084, enter_add_lives_shown, RTL, X)                   SAME_AS(add_lives_shown)           /* $B880CE */
NATIVE(0xB88087, enter_take_from_lives_shown, RTL, 0)             SAME_AS(take_from_lives_shown)     /* $B880C0 */
NATIVE(0xB8808A, enter_lose_life, RTL, 0)                         SAME_AS(lose_life)                 /* $B880F1 */
NATIVE(0xB8808D, enter_take_life, RTL, 0)                         SAME_AS(take_life)                 /* $B880FA */
NATIVE(0xB88090, enter_lose_life_with_music, RTL, 0)              SAME_AS(lose_life_with_music)      /* $B8810B */
NATIVE(0xB88093, enter_apply_stomp_speed_far, RTL, X)             SAME_AS(apply_stomp_speed_far)     /* $B8906D */
NATIVE(0xB88096, enter_start_bob, RTL, A | X | C)                 SAME_AS(start_bob)                 /* $B8E587 */
NATIVE(0xB88099, enter_bob, RTL, 0)                               SAME_AS(bob)                       /* $B8E5B3 */
NATIVE(0xB8809F, enter_select_active_kong, RTL, A | X | Y)        SAME_AS(select_active_kong)        /* $B89C4C */
NATIVE(0xB880A2, enter_carry_partner, RTL, A)                     SAME_AS(carry_partner)             /* $B8EFE7 */
NATIVE(0xB880A5, enter_no_tag_now, RTL, C)                        SAME_AS(no_tag_now)                /* $B8E25D */
NATIVE(0xB880A8, enter_leave_at_once, RTL, 0)                     SAME_AS(leave_at_once)             /* $B88368 */
NATIVE(0xB880AB, enter_enter_barrel_at_once, RTL, 0)              SAME_AS(enter_barrel_at_once)      /* $B88A97 */
NATIVE(0xB880AE, enter_end_bob, RTL, X | Y)                       SAME_AS(end_bob)                   /* $B8E5A6 */
NATIVE(0xB880B1, enter_height_at_far, RTL, A | X | C)             SAME_AS(height_at_far)             /* $B8C91E */
NATIVE(0xB880B4, enter_active_leaves, RTL, C)                     SAME_AS(active_leaves)             /* $B88307 */
NATIVE(0xB880B7, enter_not_the_partner, RTL, X | Y | C)           SAME_AS(not_the_partner)           /* $B8831A */
NATIVE(0xB880BA, enter_land_on_foot, RTL, 0)                      SAME_AS(land_on_foot)              /* $B8813B */
NATIVE(0xB880BD, enter_land_riding, RTL, 0)                       SAME_AS(land_riding)               /* $B8821D */
