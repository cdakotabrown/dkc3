/* Sound and screens: the way in for other banks: the jumps at $B28000-$B28029 and $B284D0, three bytes each, in the order of the ROM. docs/sound.md, docs/screens.md
 * Other banks call these with jsl (or jml, those marked OBJ and LEAVE); each is the routine of its name and leaves what that one leaves. */
#include "game.h"

#define SAME_AS(routine) { void native_##routine(void); native_##routine(); }

NATIVE(0xB28000, enter_init_sound, RTL, 0)                  SAME_AS(init_sound)          /* $B2802D */
NATIVE(0xB28003, enter_load_song, RTL, 0)                   SAME_AS(load_song)           /* $B2804B */
NATIVE(0xB28006, enter_start_song, RTL, 0)                  SAME_AS(start_song)          /* $B28064 */
NATIVE(0xB28009, enter_play_song, RTL, 0)                   SAME_AS(play_song)           /* $B2807D */
NATIVE(0xB2800C, enter_play_song_part, RTL, 0)              SAME_AS(play_song_part)      /* $B280AA */
NATIVE(0xB2800F, enter_change_song_part, RTL, 0)            SAME_AS(change_song_part)    /* $B280E5 */
NATIVE(0xB28012, enter_queue_effect, RTL, X | Y | C | V)    SAME_AS(queue_effect)        /* $B28124 */
NATIVE(0xB28018, enter_play_effect_if_free, RTL, X | Y | C) SAME_AS(play_effect_if_free) /* $B28207 */
NATIVE(0xB2801B, enter_play_effect, RTL, A | X | Y | C)     SAME_AS(play_effect)         /* $B28172 */
NATIVE(0xB2801E, enter_set_sound_volume, RTL, 0)            SAME_AS(set_sound_volume)    /* $B28249 */
NATIVE(0xB28021, enter_set_sound_pitch, RTL, 0)             SAME_AS(set_sound_pitch)     /* $B28235 */
NATIVE(0xB28024, enter_hold_effect, RTL, X | Y | C)         SAME_AS(hold_effect)         /* $B2814E */
NATIVE(0xB28027, enter_send_to_apu_far, RTL, A | X | Y | C) SAME_AS(send_to_apu_far)     /* $B281FB */
NATIVE(0xB284D0, enter_queen_mode, LEAVE, A | X)            SAME_AS(queen_mode)          /* $B29952 */
