/* Items: the way in for other banks: jumps at $BBC809-$BBC826, $BEC02D-$BEC04A and $BFF000-$BFF00B that lead to this area's routines, three bytes each,
 * in the order of the ROM. docs/items.md
 * Other banks call these with jsl (or jml, those marked OBJ and LEAVE); each is the routine of its name and leaves what that one leaves. */
#include "game.h"

#define SAME_AS(routine) { void native_##routine(void); native_##routine(); }

NATIVE(0xBBC809, enter_approach_screen_point, RTL, X | Y | N | Z) SAME_AS(approach_screen_point)    /* $BBD68C */
NATIVE(0xBBC80F, enter_mix_with_color, RTL, Y)                    SAME_AS(mix_with_color)           /* $BBCB24 */
NATIVE(0xBBC812, enter_bunch_gives, OBJ, 0)                       SAME_AS(bunch_gives)              /* $BBD046 */
NATIVE(0xBBC815, enter_kong_letter, OBJ, 0)                       SAME_AS(kong_letter)              /* $BBCCEB */
NATIVE(0xBBC818, enter_banana_bunch, OBJ, 0)                      SAME_AS(banana_bunch)             /* $BBD015 */
NATIVE(0xBBC81B, enter_counted_item, OBJ, 0)                      SAME_AS(counted_item)             /* $BBD24E */
NATIVE(0xBBC81E, enter_room_prize, OBJ, 0)                        SAME_AS(room_prize)               /* $BBD2CB */
NATIVE(0xBBC821, enter_mix_palettes_of_map, RTL, Y)               SAME_AS(mix_palettes_of_map)      /* $BBCAE0 */
NATIVE(0xBBC824, enter_counted_item_that_stays, OBJ, 0)           SAME_AS(counted_item_that_stays)  /* $BBD26A */
NATIVE(0xBEC02D, enter_follow_hands_far, RTL, 0)                  SAME_AS(follow_hands_far)         /* $BEDBB8 */
NATIVE(0xBEC030, enter_barrel_pieces, RTL, 0)                     SAME_AS(barrel_pieces)            /* $BEDAF7 */
NATIVE(0xBEC033, enter_picked_up_far, RTL, C)                     SAME_AS(picked_up_far)            /* $BEDB73 */
NATIVE(0xBEC036, enter_carried_message_far, RTL, X | Y | C)       SAME_AS(carried_message_far)      /* $BED903 */
NATIVE(0xBEC039, enter_carried_hits_far, RTL, X | Y | C)          SAME_AS(carried_hits_far)         /* $BEDB1B */
NATIVE(0xBEC03C, enter_carried_hits_far_2, RTL, X | Y | C)        SAME_AS(carried_hits_far_2)       /* $BEDB37 */
NATIVE(0xBEC045, enter_way_to_stop_far, RTL, A | X | Y)           SAME_AS(way_to_stop_far)          /* $BECDAD */
NATIVE(0xBEC048, enter_kong_platform, RTL, X)                     SAME_AS(kong_platform)            /* $BEE919 */
NATIVE(0xBFF000, enter_level_sound, RTL, A | N | Z)               SAME_AS(level_sound)              /* $BFF00C */
NATIVE(0xBFF003, enter_play_level_sound_at_once, RTL, X | Y | C)  SAME_AS(play_level_sound_at_once) /* $BFF02E */
NATIVE(0xBFF006, enter_play_level_sound, RTL, X | Y | C)          SAME_AS(play_level_sound)         /* $BFF053 */
NATIVE(0xBFF009, enter_hold_level_sound, RTL, X | Y | C)          SAME_AS(hold_level_sound)         /* $BFF078 */
