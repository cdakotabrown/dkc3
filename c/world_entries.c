/* The world: the way in for other banks: jumps at $B78003-$B78032, $B7B015, $B7B018, $B7E4A8 and those of the list $BB8564-$BB8614 that lead to this area's
 * routines, three bytes each, in the order of the ROM; the engine's are in c/engine_entries.c. docs/world.md
 * Other banks call these with jsl (or jml, those marked OBJ and LEAVE); each is the routine of its name and leaves what that one leaves. */
#include "game.h"

#define SAME_AS(routine) { void native_##routine(void); native_##routine(); }

NATIVE(0xB78003, enter_sort_objects, RTL, 0)                    SAME_AS(sort_objects)            /* $B79BCC */
NATIVE(0xB78006, enter_draw_all_objects, RTL, 0)                SAME_AS(draw_all_objects)        /* $B78857 */
NATIVE(0xB78009, enter_queue_tiles_for_sprites, RTL, X | Y | C) SAME_AS(queue_tiles_for_sprites) /* $B78041 */
NATIVE(0xB78012, enter_queue_block, RTL, X | Y | C)             SAME_AS(queue_block)             /* $B78036 */
NATIVE(0xB78018, enter_draw_object_at, RTL, A)                  SAME_AS(draw_object_at)          /* $B780AA */
NATIVE(0xB7801B, enter_place_on_screen, RTL, A | X | Y | C)     SAME_AS(place_on_screen)         /* $B780B8 */
NATIVE(0xB78021, enter_sprite_position, RTL, A | X | Y | C)     SAME_AS(sprite_position)         /* $B780EB */
NATIVE(0xB78024, enter_mark_sprite, RTL, X | Y)                 SAME_AS(mark_sprite)             /* $B787DF */
NATIVE(0xB78027, enter_unpack_texts, RTL, 0)                    SAME_AS(unpack_texts)            /* $B79D35 */
NATIVE(0xB7802A, enter_unpack_more_texts, RTL, 0)               SAME_AS(unpack_more_texts)       /* $B79D2B */
NATIVE(0xB78030, enter_draw_sign_above, RTL, 0)                 SAME_AS(draw_sign_above)         /* $B7A88F */
NATIVE(0xB7B015, enter_fetch_column_sideways, RTL, 0)           SAME_AS(fetch_column_sideways)   /* $B7B618 */
NATIVE(0xB7B018, enter_fetch_column_16, RTL, 0)                 SAME_AS(fetch_column_16)         /* $B7BBF2 */
NATIVE(0xB7E4A8, enter_show_banana_counter, RTL, Y)             SAME_AS(show_banana_counter)     /* $B7EDCE */
NATIVE(0xBB8564, enter_screen_off, RTL, 0)                      SAME_AS(screen_off)              /* $BB9B42 */
NATIVE(0xBB8579, enter_read_level_header_to, RTL, C)            SAME_AS(read_level_header_to)    /* $BB97B1 */
NATIVE(0xBB85DF, enter_unpack_tile_map_far, RTL, 0)             SAME_AS(unpack_tile_map_far)     /* $BB8A6F */
NATIVE(0xBB85E5, enter_unpack_to_7E, RTL, X | Y)                SAME_AS(unpack_to_7E)            /* $BB861E */
NATIVE(0xBB85F1, enter_play_music, RTL, 0)                      SAME_AS(play_music)              /* $BBA1F3 */
NATIVE(0xBB8606, enter_draw_status_of_map, RTL, 0)              SAME_AS(draw_status_of_map)      /* $BBADD4 */
