/* c/engine_anim.c: animation. Not yet part of engine.h because other areas' headers have wrappers of the same names. */
#ifndef ENGINE_ANIM_H
#define ENGINE_ANIM_H
#include "object.h"
bool held_is_sane(void);                 /* what the Kong carries ($186B) is nothing or a block; ask it where the value is used, not at a routine's head (c/engine_anim.c) */
void set_animation(u16 number);          /* $B9A0BA ($B9A000): for the object being run */
void set_animation_of_new(u16 number);   /* $B9A078 ($B9A003): for NewObject */
void animate(void);                      /* $B9A101 ($B9A006): once a frame */
void set_kong_animation(u16 number);     /* $B9A0AC ($B9A009): for the Kong being run (AnimKong) */
void animate_keep_state(void);           /* $B9A0E2 ($B9A00C) */
void set_animation_of_kind(u16 number);         /* $B9A01E ($B9A00F): number + the first animation of the object's kind (animals) */
void set_mount_animation(u16 number);           /* $B9A035 ($B9A012): for the animal that is ridden */
void set_kong_animation_as_animal(u16 number);  /* $B9A067 ($B9A015): a Kong's, in the row of MountType */
void set_kong_animation_if_new(u16 number);     /* $B9A089 ($B9A018): unless it is the wanted one already */
void set_other_kong_animation(u16 number);      /* $B9A091 ($B9A01B): of the Kong that follows */
#endif
