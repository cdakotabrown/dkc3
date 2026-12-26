/* What the Kongs' code calls in other areas, as long as it is still the original's: each a function with a real name. When an area publishes its C, only this
 * file changes. They leave cpu.a, cpu.x and cpu.y as the original does; where the Kongs' code uses one of them it says so. */
#ifndef KONG_CALLS_H
#define KONG_CALLS_H
#include "engine_anim.h"
#include "engine_away.h"
#include "engine_boxes.h"
#include "engine_contact.h"
#include "engine_ground.h"
#include "engine_programs.h"
#include "engine_spawn.h"
#include "sound.h"
#include "world.h"

static inline void call_with(u32 address, u16 a) { cpu.a = a; original(address, RTL); }
static inline void call_with_x(u32 address, u16 a, u16 x) { cpu.a = a; cpu.x = x; original(address, RTL); }

/* ---- sound: c/sound.h says what each does ---- */
static inline void music(u16 n)            { change_song_part(n); }
static inline void music_load(u16 n)       { play_song(n); }
static inline void sound_effect(u16 n)     { queue_effect(n); }       /* once, with the sounds of the present frame */
static inline void sound(u16 n)            { play_effect_if_free(n); }       /* high byte: channel; at once */
static inline void sound_loop(u16 n)       { hold_effect(n); }

/* ---- animation, $B9A000: a new animation does its first step at once ---- */
/* The original has no end when the partner is carried while an animal is ridden: routines that it runs after a step ($B9A833: turns; $B9A6F0: the end of a
 * throw) set an animation that calls them again, until the stack is gone. Not reached in play: $B8E7DF mounts only with nothing carried, a barrel lets go
 * first ($B88978, $B88A23), and the partner is taken up only from walking states (button sets 02, 19) or caught in a state without flag 0010. Of the riding
 * ones only 5E lacks it, and that is the Kong that was lost ($B8956D, $B895A5), not the active one. A real call that breaks this is a FAIL. */
/* And the routines that scripts run write through ActiveKong, OtherKong and, for a Kong, AnimKong ($B9B0D3: `ldx OtherKong`, `sta $0E,x`): these are always the two
 * Kongs' blocks and their data (only $B89C62, $B89CBD and the dispatcher $B89F2C write them). An invented one below $0200 lies in the original's own stack. */
static inline bool animation_ends_at_start(void) { return is_object(CurObject) && (MountType == 0 || (mount_known() && !is_kong(Carried))); }
static inline bool animation_ends(void)
{
    if (!is_kong(ActiveKong) || !is_kong(OtherKong) || (is_kong(CurObject) && !is_data(AnimKong))) return false;
    return animation_ends_at_start();
}
static inline void start_animation(u16 n)  { set_animation(n); }       /* of the object being run */
static inline void start_new_animation(u16 n) { set_animation_of_new(n); }    /* of NewObject */
static inline void kong_animation(u16 n)   { ASSUME(is_data(AnimKong) && animation_ends()); set_kong_animation(n); }       /* a Kong's: Kong 2 gets its own */
static inline void kong_first_animation(u16 n) { ASSUME(is_data(AnimKong) && animation_ends_at_start()); set_kong_animation(n); }       /* start_kongs(): nobody is the active Kong yet */
static inline void kong_animation_once(u16 n) { ASSUME(animation_ends()); set_kong_animation_if_new(n); }    /* not if it is the wanted one already */
static inline void ride_animation(u16 n)   { ASSUME(MountType != 0 && animation_ends()); set_kong_animation_as_animal(n); }       /* n-th of those for this kind of animal */
static inline void mount_animation(u16 n)  { ASSUME(MountType != 0 && animation_ends()); set_mount_animation(n); }       /* the same for the animal itself */
static inline void run_animation(void)     { ASSUME(animation_known() && animation_ends()); animate(); }
/* the swap in water ($B8C469, $B8C476): on its last frame the original writes ActiveKong, OtherKong and AnimKong without having read them, so the check may not read them either
 * (a real call's comparison puts other values there first: k_swap27, 28 differences with the full ASSUME) */
static inline void run_animation_of_swap(void) { ASSUME(animation_known() && animation_ends_at_start()); animate(); }
/* In the states with something in the hands: the scripts call routines that write into its block ($B9AD6C, $B9AEAD, $B9ADFB, $B9AEC5: set down, dropped, thrown). It is nothing
 * or an object's block; an invented one below $0200 lies in the stack. Asked only in these states: a script may set $186B itself before anything reads it (the Kong's animation $3C). */
static inline void held_is_block(void)     { ASSUME(Carried == 0 || is_object(Carried)); }
static inline void run_animation_keep_state(void) { ASSUME(animation_known() && animation_ends()); animate_keep_state(); }        /* an animation may set OBJ_STATE: not here */
/* Anims' C and not original(): it says what the numbers of the held thing's kind and the places in the scripts can be. */
void show_landing(void);
void show_standing(void);
static inline void land(void)              { ASSUME(animation_ends()); show_landing(); }      /* $B9A595: state and animation that fit the ground, what is carried and ridden */
static inline void stand(void)             { ASSUME(animation_ends()); show_standing(); }      /* $B9A598 */

/* before a step of a walk script ($B8F2C1): the step may choose the other Kong, which writes AnimKong; when nothing has read it before, the check finds other values there (k_script32) */
static inline void run_animation_before_step(void) { ASSUME(animation_known() && is_kong(ActiveKong) && is_kong(OtherKong) && animation_ends_at_start()); animate_keep_state(); }

/* ---- movement, $B9E000 ---- */
static inline void run_movement(void)      { ASSUME((OBJ_MOVEMENT(CurObject) & 0xFF) < 83); move_by_program(); }      /* the program in OBJ_MOVEMENT */
static inline void run_movement_number(u16 n) { move_by(n); }
static inline void walk_move(void)         { ASSUME(ground_routine_known() && map_loaded()); move_with_ground(); }      /* MoveWithGround */
static inline void slope_push_here(void)        { slope_push_of_level(cpu.y); }      /* Y only goes through it; no caller here reads it */
static inline u16  wave_x(u16 angle)       { call_with(0xB9E009, angle); return cpu.a; }       /* $FF = 1; the low byte counts */
static inline u16  wave_y(u16 angle)       { call_with(0xB9E00C, angle); return cpu.a; }
static inline void put_beside_kong(u16 object) { ASSUME(ground_routine_known() && map_loaded()); cpu.x = object; original(0xB9E021, RTL); }   /* moves the object out of walls, seen from the active Kong */

/* ---- boxes, $BCE2CB ---- */
/* The body of the active Kong, for the others. Bug: the original asks "bit $1804" with whatever is in A whether a body has been made in this frame already.
 * $1804 is cleared before the objects run, so it only counts when Kong 2 becomes the active one in its own turn, after Kong 1. So A must be the original's. */
/* the box of a Kong in the vehicle is made from the vehicle ($BCE395) */
/* ... or from the bird that comes along, or the animal that is ridden ($BCE39B, $BCE3A3): each is 0 or an object's block. One below $0200 lies in the stack, whose leftovers the C does not have. */
static inline void vehicle_is_object(void)
{
    ASSUME(KongsVehicle == 0 || is_object(KongsVehicle));
    ASSUME(Companion == 0 || is_object(Companion));
    ASSUME(MountType == 0 || Mount == 0 || is_object(Mount));
}
/* Engine's kong_box() with its registers: what it leaves in A and X goes up to the callers of $B89FAE-$B89FCB. Its C and not original(): it says which shapes a box can have
 * (shape16() in c/engine_boxes.c). With an invented picture the original finds the shape in the stack, among its own return addresses, which the C does not have (docs/kongs.md, stay). */
void native_kong_box(void);
static inline void body_box(u16 a)         { vehicle_is_object(); cpu.a = a; native_kong_box(); }
static inline void other_body_box(void)    { vehicle_is_object(); other_kong_box(); }
static inline void attack_box(u16 kind)    { vehicle_is_object(); kong_fixed_box(kind); }
static inline void attack_box_too(u16 kind) { vehicle_is_object(); kong_second_box(kind); }
static inline void load_own_box(void)      { load_hit_box(); }
static inline void load_box(u16 kind)      { fixed_hit_box(kind); }
static inline bool search_box(u16 mask)    { return find_touching(mask); }       /* -> OtherObject, its box in $D8-$DE */
static inline bool search_on(void)         { return find_next_touching(); }
static inline bool kong_in_box(u16 mask)   { return touches_kong_only(mask); }
#define BoxLeft   W16(0x00D8)
#define BoxTop    W16(0x00DA)
#define BoxRight  W16(0x00DC)
#define BoxBottom W16(0x00DE)
static inline void box_of_handle(u16 object) { box_at_own_point(object); }     /* -> BoxLeft ... */

/* ---- objects, $BB8582 ---- */
static inline bool make_object(u16 number) { cpu.y = number; original(0xBB8585, RTL); return !cpu.c; }      /* spawn(), through the registers: $B89EFB hands on its Y */        /* -> NewObject */
static inline void remove_this(u16 object) { remove_other_object(object); }
static inline void release_picture_of(u16 object) { cpu.x = object; original(0xBB85EB, RTL); }
static inline void set_palette(u16 object, u16 n) { call_with_x(0xBB85A0, n, object); }
static inline void restore_palettes(void)  { original(0xBB85FD, RTL); }
static inline bool out_of_picture(void)    { original(0xBBAB29, RTL); return cpu.c; }
static inline void mount_camera(void)      { camera_normal(); }

/* ---- the level's hook, $18B1: one of the four of c/world_load.c, called for each Kong at the end of its turn when LevelFlags has 0004. LevelHookArg tells it what is asked.
 * World's C and not original(): it asks for the ground through $1963, $1965 and the map's pointers, and says what these can be. With invented ones the original runs
 * bytes that are no routine, or reads its own stack (docs/kongs.md, "The three FAILs of 12:46"). ---- */
static inline void level_hook(u16 argument)
{
    LevelHookArg = argument;
    ASSUME(W8(0x18B3) == 0xBB);
    HookAnswer left = run_level_hook(cpu.y, false);
    cpu.y = left.y;
}
#endif
