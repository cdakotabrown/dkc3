/* c/anims_waits.c: the waits of the animation scripts (command $80), for the reader in c/engine_anim.c. A header of its own, since anims.h
 * brings the Kongs' names with it. */
#ifndef ANIMS_WAITS_H
#define ANIMS_WAITS_H
#include "game.h"
typedef struct { u16 at; bool carry; } WaitAnswer;                 /* at: the place in the script behind the command; carry: as the original leaves it when the script waits */
bool wait_is_over(u16 routine, u16 o, WaitAnswer *answer);        /* false: the command is asked again at the next step */
/* c/anims_animals.c: the lists of the level's stretches that $B9B22F looks through have an end for this object */
bool drink_places_end(u16 o);
#endif
