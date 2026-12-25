/* Enemies: the way in for other banks: the jumps at $B68003-$B68056, three bytes each, in the order of the ROM. docs/enemies.md
 * Other banks call these with jsl (or jml, those marked OBJ and LEAVE); each is the routine of its name and leaves what that one leaves. */
#include "game.h"

#define SAME_AS(routine) { void native_##routine(void); native_##routine(); }

NATIVE(0xB68006, enter_random_step_of_16, RTL, A | X)    SAME_AS(random_step_of_16)       /* $B69232 */
NATIVE(0xB68009, enter_remember_place, RTL, X)           SAME_AS(remember_place)          /* $B6F3DA */
NATIVE(0xB6800C, enter_remove_known_object_far, RTL, X)  SAME_AS(remove_known_object_far) /* $B6F3E7 */
NATIVE(0xB6800F, enter_strike_silently, RTL, X | C)      SAME_AS(strike_silently)         /* $B6F3F8 */
NATIVE(0xB68012, enter_object_in_box, RTL, X | Y | C)    SAME_AS(object_in_box)           /* $B6F3AB */
NATIVE(0xB68015, enter_split_place, RTL, X)              SAME_AS(split_place)             /* $B6840E */
NATIVE(0xB6801E, enter_begin_defeat_far, RTL, X | C)     SAME_AS(begin_defeat_far)        /* $B68081 */
NATIVE(0xB68021, enter_throw_off_far, RTL, X | C)        SAME_AS(throw_off_far)           /* $B680A5 */
NATIVE(0xB68024, enter_fall_away, OBJ, 0)                SAME_AS(fall_away)               /* $B680C9 */
NATIVE(0xB6802D, enter_limit_x_speed_far, RTL, X | Y)    SAME_AS(limit_x_speed_far)       /* $B6F2AD */
NATIVE(0xB68030, enter_limit_y_speed_far, RTL, Y)        SAME_AS(limit_y_speed_far)       /* $B6F2C5 */
NATIVE(0xB68033, enter_goes_way_far, RTL, X | Y | C)     SAME_AS(goes_way_far)            /* $B6AFB5 */
NATIVE(0xB68036, enter_becomes_burst, RTL, X | C)        SAME_AS(becomes_burst)           /* $B6B3C6 */
NATIVE(0xB68039, enter_platform_carries, RTL, 0)         SAME_AS(platform_carries)        /* $B68360 */
NATIVE(0xB6803C, enter_platform_gives_way_far, RTL, 0)   SAME_AS(platform_gives_way_far)  /* $B683AF */
NATIVE(0xB6803F, enter_touches_with_box, RTL, X | Y | C) SAME_AS(touches_with_box)        /* $B6F1EA */
NATIVE(0xB68042, enter_palette_begins, RTL, Y)           SAME_AS(palette_begins)          /* $B6F0C6 */
NATIVE(0xB68045, enter_clear_text_map_far, RTL, X)       SAME_AS(clear_text_map_far)      /* $B6F532 */
NATIVE(0xB68048, enter_write_text_line, RTL, 0)          SAME_AS(write_text_line)         /* $B6F4E0 */
NATIVE(0xB6804B, enter_draw_texts, RTL, 0)               SAME_AS(draw_texts)              /* $B6F108 */
NATIVE(0xB6804E, enter_draw_drops, RTL, 0)               SAME_AS(draw_drops)              /* $B6DFF9 */
NATIVE(0xB68051, enter_on_screen, RTL, X | Y | C)        SAME_AS(on_screen)               /* $B6F186 */
NATIVE(0xB68054, enter_put_at_same_place, RTL, X | Y)    SAME_AS(put_at_same_place)       /* $B6F272 */
