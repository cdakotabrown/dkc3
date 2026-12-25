/* c/engine_programs.c: movement by program. */
#ifndef ENGINE_PROGRAMS_H
#define ENGINE_PROGRAMS_H
#include "object.h"
void move_by_program(void);      /* $B9E02A ($B9E000): the object being run, by OBJ_MOVEMENT */
void move_by(u16 movement);      /* $B9E02E ($B9E003): low byte = program, high byte = its step */
bool programs_a(u16 program, u16 step, u16 o);     /* c/engine_programs_a.c: programs 1-3, 12-15, 21, 29, 53, 58, 59, 61, 63; false = not one of them */
bool programs_b(u16 program, u16 step, u16 o);     /* c/engine_programs_b.c: programs 64-68, 74-82 (on the ground); step = what MoveBy was given */
void keep_in_level(u16 o);                         /* $B9E548 (program 29); the carry is its answer */
void slope_push(u16 y_register);                   /* $B9F65E: the push of a slope on the object being run, the plain one (SlopePush $B9F62E chooses other tables first) */
bool programs_c(u16 program, u16 step, u16 o);     /* c/engine_programs_c.c: programs 10, 16-20, 24-26, 54, 60, 62, 69-73 */
void place_on_circle(u16 o);                       /* $B9E4EE: on the circle round +5C/+5E; the carry is its answer */
bool programs_d(u16 program, u16 step, u16 o);     /* c/engine_programs_d.c: programs 9, 11, 22, 23, 27, 55, 56, 57 */
void slope_push_of_level(u16 y_register);          /* $B9F62E ($B9E018): SlopePush, with the table of the level's kind of ground */
#endif
