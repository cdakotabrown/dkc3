/* The routines that animation scripts name, $B9A641-$B9BF68. docs/anims.md
 * A script (bank $F9, c/engine_anim.c) can name a routine of bank $B9 in five ways:
 *   $81 a question: the carry it leaves is the answer (set = the script goes to the address that follows);
 *   $83, $84 a call ($84 with a word of the script in A); it may move the place in the script (move_script_to);
 *   $86 a call before another animation begins;
 *   $85 the routine is kept in OBJ_ANIM_ROUTINE and runs after every step of the animation, each frame;
 *   $80 a wait: the routine does not return but jumps back into the reader ($B9A1B0 go on, $B9A1B7 ask again at the next step).
 *       In C they are questions with an answer (c/anims_waits.c), compared as a part of the reader.
 * All are entered with the object in X and the data bank $B9. Many load X again from CurObject, some do not: after SetAnimationOfNew
 * ($B9A078) X is the new object while CurObject is its maker, so each routine here says which of the two it works on.
 * What they leave in A, X and Y the reader does not use (it loads X again and takes the carry of a question only); a routine after a step
 * returns to whoever called Animate with them. */
#ifndef ANIMS_H
#define ANIMS_H
#include "game.h"
#include "object.h"
#include "kong.h"
#include "engine_anim.h"

#ifdef ANIMS_WATCH
/* For docs/anims.md, "Seen in play": a build with PC_DEFS=-DANIMS_WATCH prints, for every call of a routine of this area, its address,
 * the type and the animation of the object in X, and the type of the object being run. Meant for plain play with the C in place
 * (NATIVE=1): there every call is one of the game's. build/scratch/anims/watch.sh adds the lines up. */
#include <stdio.h>
static inline void anims_watch(u32 address)
{
    u16 x = cpu.x < 0x1F00 ? cpu.x : 0, run = CurObject < 0x1F00 ? CurObject : 0;
    fprintf(stderr, "AW %06X %04X %04X %04X\n", address, W16(x), W16(x + 0x40), W16(run));
}
#undef NATIVE
#define NATIVE(addr, name, ret, results) static void watched_##name(void); void native_##name(void) { anims_watch(addr); watched_##name(); } static void watched_##name(void)
#endif

/* the object in X at the entry of a routine that a script names */
static inline u16 script_object(void) { ASSUME(has_block(cpu.x)); return cpu.x; }
/* the object being run, for the routines that load X from CurObject themselves */
static inline u16 run_object(void) { ASSUME(has_block(CurObject)); return CurObject; }
/* X as a routine of another area has left it, where the original goes on with it */
static inline u16 object_left_in_x(void) { ASSUME(has_block(cpu.x)); return cpu.x; }
/* a speed without its sign; $8000 stays $8000 */
static inline u16 magnitude(u16 v) { return v & 0x8000 ? (u16)-v : v; }
/* true: the object looks against the speed `v` (negative = left) */
static inline bool looks_against(u16 o, u16 v) { return ((v >> 1) ^ OBJ_ATTR(o)) & ATTR_FLIP_X; }
/* the object looks where the speed `v` goes */
static inline void look_along(u16 o, u16 v) { OBJ_ATTR(o) = (((v >> 1) ^ OBJ_ATTR(o)) & ATTR_FLIP_X) ^ OBJ_ATTR(o); }
/* $B9A221: the script goes on at `at`. The reader keeps the place on its stack while a routine of the kinds $83/$84 runs: the fourth and
 * fifth byte above the routine's return address. `s` = the stack pointer at the routine's entry. */
static inline void move_script_to(u16 o, u16 at, u16 s) { OBJ_ANIM_SCRIPT(o) = at; W16((u16)(s + 4)) = at; }

/* ---- the engine's small routines of $B9A5C4-$B9A640 (c/engine_anim.c keeps them to itself): by their address ---- */
/* $B9A625: how the speed in x stands to the wanted one; $1A = the wanted one's size when that is not 0 */
enum Pace { PACE_STILL = 0 /* both 0 */, PACE_COASTS = 2 /* only the wanted one is 0 */, PACE_STARTS = 4 /* only the speed is 0 */,
            PACE_TOO_FAST = 6, PACE_GAINS = 8, PACE_REACHED = 10 };
static inline u16 pace(u16 o) { cpu.x = o; original(0xB9A625, RTS); return cpu.a; }
/* $B9A5F7: a number of the kind of object `o` (bank $FF, OBJ_CONSTANTS); leaves the pointer in $42-$44 */
static inline u16 kind_number(u16 o, u16 which) { cpu.x = o; cpu.y = which; original(0xB9A5F7, RTS); return cpu.a; }
/* the next ones through the pointer that kind_number() left */
static inline u16 kind_number_again(u16 which) { return mem16(((u32)W8(0x0044) << 16 | W16(0x0042)) + which); }
/* $B9A5E6: speed and wanted speed in x of the object being run are halved */
static inline void halve_x_speeds(void) { original(0xB9A5E6, RTS); }
/* $B9A5C4: the object being run looks where its wanted speed goes */
static inline void look_along_wanted(void) { original(0xB9A5C4, RTS); }
/* $B9A60E: the Kong's animation `number` if the object looks against its wanted speed */
static inline void turn_with(u16 o, u16 number) { cpu.x = o; cpu.y = number; original(0xB9A60E, RTS); }

/* ---- other areas' routines whose headers do not go together with kong.h: by their address ---- */
static inline void level_sound(u16 number)      { cpu.a = number; original(0xBFF006, RTL); }      /* items: the sound of that number for this kind of level */
static inline void level_sound_held(u16 number) { cpu.a = number; original(0xBFF009, RTL); }      /* items: the same, held on */

/* The engine's three ways to begin an animation work on the object being run: that must be a block of the list (an invented $0877
 * lies across two blocks, and the fields written are then the script's own). */
static inline void begin_animation(u16 number)        { ASSUME(has_block(CurObject)); set_animation(number); }
static inline void begin_kong_animation(u16 number)   { ASSUME(has_block(CurObject)); set_kong_animation(number); }
static inline void begin_animal_animation(u16 number) { ASSUME(has_block(CurObject)); set_kong_animation_as_animal(number); }

/* $B9E021: the object is moved out of the walls, seen from the active Kong (kongs' put_beside_kong). It asks the level's ground
 * routine ($1963, bank $B7): that must be one of the level's own, any other address is not a routine at all (an invented one ran
 * code that copied the stack into VRAM). */
static inline void out_of_walls(u16 object) { ASSUME(ground_routine_known() && map_loaded()); put_beside_kong(object); }

/* ---- c/anims_walk.c: the Kong on the ground: which state and animation fit what it does ---- */
void show_standing(void);              /* $B9A6F2 */
void show_walking(void);               /* $B9A763 */
void show_running(void);               /* $B9A7D4 */
bool show_turning(void);               /* $B9A833: true = the Kong turns round; leaves the object in cpu.x */
void show_moving(void);                /* $B9A8B0: standing, walking or running */
void show_falling(u16 o);              /* $B9A8D9 */
void show_landing(void);               /* $B9A8A7: on the ground as show_moving, in the air as show_falling */
void walk_when_wanted(void);           /* $B9A65D */

/* ---- c/anims_things.c ---- */
void turn_to_wanted(u16 o, u16 animation);       /* $B9B867: the animation of turning round, if the object looks against the speed it wants */
void turn_to_kong(u16 o, u16 animation);         /* $B9B8B1: ... if the active Kong is 8 pixels or more behind it */
void turn_to_far_kong(u16 o, u16 animation);     /* $B9B88D: ... if the active Kong is farther behind it than +68 */
void remove_and_end_script(void);                /* $B9B84C */
u16  five_times_its_animation(u16 o);            /* $B9B6DC: 5 * the animation number of the object in +5C: pictures that follow it */
#endif
