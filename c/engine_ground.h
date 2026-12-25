/* c/engine_ground.c. Not yet part of engine.h because c/enemies.h has a wrapper of the same name. */
#ifndef ENGINE_GROUND_H
#define ENGINE_GROUND_H
bool ground_routines_exist(void);   /* the level's two pointers to its ground routines ($1963, $1965) are what the loading can have put there */
void move_with_ground(void);     /* $B9EEA0 (others call $B9E006): the object being run; StepHeight $AA and MaxSlope $AC are the caller's */
#endif
