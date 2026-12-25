/* A level's frame and the map: the way in for other banks: the jumps at $B3800F and $B48000-$B48020, three bytes each, in the order of the ROM. docs/scene.md, docs/map.md
 * Other banks call these with jsl (or jml, those marked OBJ and LEAVE); each is the routine of its name and leaves what that one leaves. */
#include "game.h"

#define SAME_AS(routine) { void native_##routine(void); native_##routine(); }

NATIVE(0xB3800F, enter_multiply_far, RTL, Y)       SAME_AS(multiply_far)       /* $B3DBC7 */
NATIVE(0xB48000, enter_load_screen, LEAVE, A | X)  SAME_AS(load_screen)        /* $B4807B */
NATIVE(0xB48003, enter_fill_in_names_far, RTL, X)  SAME_AS(fill_in_names_far)  /* $B4A0DF */
NATIVE(0xB48006, enter_draw_lines_far, RTL, 0)     SAME_AS(draw_lines_far)     /* $B4A656 */
NATIVE(0xB48009, enter_load_map, LEAVE, A | X)     SAME_AS(load_map)           /* $B4B087 */
NATIVE(0xB4800C, enter_open_all_places, RTL, 0)    SAME_AS(open_all_places)    /* $B4BC2B */
NATIVE(0xB4800F, enter_go_direction_far, RTL, 0)   SAME_AS(go_direction_far)   /* $B4B81E */
NATIVE(0xB48012, enter_take_path_far, RTL, 0)      SAME_AS(take_path_far)      /* $B4B826 */
NATIVE(0xB48015, enter_is_path_open, RTL, C)       SAME_AS(is_path_open)       /* $B4BA36 */
NATIVE(0xB48018, enter_find_new_place_far, RTL, 0) SAME_AS(find_new_place_far) /* $B4B965 */
NATIVE(0xB4801B, enter_show_name_of, RTL, 0)       SAME_AS(show_name_of)       /* $B4B889 */
NATIVE(0xB4801E, enter_find_belonging, RTL, 0)     SAME_AS(find_belonging)     /* $B4811C */
