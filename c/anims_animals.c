/* Routines of the animation scripts, part 5 ($B9B1CC-$B9B597): the animals that the Kongs ride or are turned into: the elephant's
 * water, the bird's strike, the spider's webs and shots; a few of the Kongs' own. docs/anims.md
 * Which animal each belongs to is from the numbers of the animations that name it (the rows of $B9B1B3) and is marked "probably". */
#include "anims.h"
#include "engine_spawn.h"

enum { UP = 0x0800, LEFT_OR_RIGHT_NEW = 0x0300, PROTEST = 0x0001 /* KongFlags: a cry of protest is asked for */ };
static u16 return_place(u16 o) { return OBJ_6C(o); }
/* takes the cry of protest; true: one was asked for */
static bool take_protest(void) { bool asked = KongFlags & PROTEST; KongFlags &= ~PROTEST; return asked; }
/* the script of `o` goes on at `at`, and its routine after each step ends */
static void go_on_at(u16 o, u16 at) { OBJ_ANIM_SCRIPT(o) = at; OBJ_ANIM_ROUTINE(o) = 0; }

/* ---- questions ---- */

/* $B9B1E4: does the active Kong want a speed in x? */
static bool asks_active_wants_speed(void) { return OBJ_XTARGET(active_kong()) != 0; }
NATIVE(0xB9B1E4, asks_active_wants_speed, RTS, C) { cpu.c = asks_active_wants_speed(); }

/* $B9B30C: is there no water left to spray? */
static bool asks_no_spray(void) { return (u16)(SprayPower - 1) & 0x8000; }
NATIVE(0xB9B30C, asks_no_spray, RTS, C) { cpu.c = asks_no_spray(); }

/* $B9B312, $B9B4DF: does the object look against the speed it wants? */
static bool asks_looks_against(u16 o) { return OBJ_XTARGET(o) != 0 && looks_against(o, OBJ_XTARGET(o)); }
NATIVE(0xB9B312, asks_looks_against, RTS, C) { cpu.c = asks_looks_against(script_object()); }
NATIVE(0xB9B4DF, asks_looks_against_2, RTS, C) { cpu.c = asks_looks_against(script_object()); }

/* $B9B31D: is up held? */
static bool asks_up(void) { return PadHeld & UP; }
NATIVE(0xB9B31D, asks_up, RTS, C) { cpu.c = asks_up(); }

/* $B9B327: is there water to spray, and is +6C set? */
static bool asks_spray_and_6c(u16 o) { return SprayPower >= 1 && OBJ_6C(o) != 0; }
NATIVE(0xB9B327, asks_spray_and_6c, RTS, C) { cpu.c = asks_spray_and_6c(script_object()); }

/* $B9B335: was a cry of protest asked for? It is taken. */
NATIVE(0xB9B335, asks_protest, RTS, C) { cpu.c = take_protest(); }

/* $B9B3B3: does the object look another way than +5E says (bit 14)? */
static bool asks_looks_unlike_5e(u16 o) { return (OBJ_ATTR(o) ^ OBJ_5E(o)) & ATTR_FLIP_X; }
NATIVE(0xB9B3B3, asks_looks_unlike_5e, RTS, C) { cpu.c = asks_looks_unlike_5e(script_object()); }

/* ---- after each step ---- */

/* $B9B1C3: animation A for the animal that is ridden, if there is one. No caller and no script that names it was found. */
NATIVE(0xB9B1C3, animate_mount, RTS, 0) { if (Mount != 0) set_mount_animation(cpu.a); }

/* $B9B1D1 (Kong 1's animation $41), $B9B1CC (Kong 2's): when the active Kong wants a speed in x, the script of the object being run
 * goes on at $2C43 ($2CE7) and the routine ends */
static void go_on_when_active_moves(u16 at) { if (OBJ_XTARGET(active_kong()) != 0) go_on_at(run_object(), at); }
NATIVE(0xB9B1D1, go_on_when_active_moves, RTS, 0) { go_on_when_active_moves(0x2C43); }
NATIVE(0xB9B1CC, go_on_when_active_moves_2, RTS, 0) { go_on_when_active_moves(0x2CE7); }

/* $B9B20C: the animation runs $100 faster than the object is fast in x */
static void animate_by_speed(u16 o) { OBJ_ANIM_SPEED(o) = magnitude(OBJ_XSPEED(o)) + 0x0100; }
NATIVE(0xB9B20C, animate_by_speed, RTS, 0) { animate_by_speed(script_object()); }

/* $B9B21B, the elephant draws something near (probably): sound 6 is held; when there is nothing to draw near (SuckTarget) the script
 * goes on at $3167 */
static void suck_on(void)
{
    level_sound_held(6);
    u16 o = object_left_in_x();
    if (SuckTarget == 0) go_on_at(o, 0x3167);
}
NATIVE(0xB9B21B, suck_on, RTS, 0) { suck_on(); }

/* $B9B2A5, the elephant takes water in (probably): sound 6 is held. It goes on while select is held, or both down and B... (the
 * buttons $20, or $400 and $80 together) and no direction is pressed anew, and until there are 7 portions; then the script goes back
 * to its kept place. */
static void drink_on(void)
{
    level_sound_held(6);
    u16 o = object_left_in_x();
    if (!(PadNew & LEFT_OR_RIGHT_NEW) && ((PadHeld & 0x0020) || (PadHeld & 0x0480) == 0x0480) && SprayPower < 7) return;
    go_on_at(o, return_place(o));
}
NATIVE(0xB9B2A5, drink_on, RTS, 0) { drink_on(); }

/* $B9B2FF: the object stands still in x; +6C is cleared unless one of the buttons $80, $10 is held */
static void stand_and_watch_buttons(u16 o)
{
    OBJ_XSPEED(o) = 0;
    if (!(PadHeld & 0x0090)) OBJ_6C(o) = 0;
}
NATIVE(0xB9B2FF, stand_and_watch_buttons, RTS, 0) { stand_and_watch_buttons(script_object()); }

/* $B9B2E7: the same without standing still, until the object has come down on the ground (now and before, not rising): then the
 * state $2C begins and the routine after each step is the one above from now on */
static void watch_buttons_until_landed(u16 o)
{
    if (!(OBJ_YSPEED(o) & 0x8000) && (OBJ_CONTACT_WORD(o) & STANDS) == STANDS) {
        OBJ_ANIM_ROUTINE(o) = 0xB2FF;
        OBJ_STATE(o) = STATE_RIDE_CHARGE;
        OBJ_XSPEED(o) = 0;
    }
    if (!(PadHeld & 0x0090)) OBJ_6C(o) = 0;
}
NATIVE(0xB9B2E7, watch_buttons_until_landed, RTS, 0) { watch_buttons_until_landed(script_object()); }

/* $B9B473: on a cry of protest the object being run looks where it wants to go and the animal's animation 4 begins */
static void protest_as_animal(void)
{
    if (!take_protest()) return;
    look_along_wanted();
    begin_animal_animation(4);
}
NATIVE(0xB9B473, protest_as_animal, RTS, 0) { protest_as_animal(); }

/* $B9B487: the Kong stands again unless no speed is wanted and the active Kong holds the button $80 */
static bool holds_still_with_button(u16 o) { return OBJ_XTARGET(o) == 0 && (KD_HELD(active_data()) & 0x0080); }
static void stand_unless_held(u16 o) { if (!holds_still_with_button(o)) show_standing(); }
NATIVE(0xB9B487, stand_unless_held, RTS, 0) { stand_unless_held(script_object()); }

/* $B9B49A: when the button is let go the charge begins: 6.5 pixels a frame in the direction the animal looks (also kept in +5C),
 * state $30, the animal's animation 6. When a speed is wanted meanwhile: its animation 0 (never seen running). */
static void charge_when_let_go(u16 o)
{
    if (OBJ_XTARGET(o) != 0) { begin_animal_animation(0); return; }
    if (KD_HELD(active_data()) & 0x0080) return;
    u16 speed = mirrored(o, 0x0680);
    OBJ_5C(o) = speed;
    OBJ_XSPEED(o) = speed;
    OBJ_XTARGET(o) = speed;
    OBJ_STATE(o) = STATE_FLY_PUSHED;
    begin_animal_animation(6);
}
NATIVE(0xB9B49A, charge_when_let_go, RTS, 0) { charge_when_let_go(script_object()); }

/* $B9B4D0: the Kong stands again when it is slower than $60 */
static void stand_when_slower_60(u16 o) { if ((u16)(OBJ_XSPEED(o) + 0x0060) < 0x00C0) show_standing(); }
NATIVE(0xB9B4D0, stand_when_slower_60, RTS, 0) { stand_when_slower_60(script_object()); }

/* $B9B514: on a cry of protest the script goes on at $3A31 */
static void go_on_at_protest(u16 o) { if (take_protest()) go_on_at(o, 0x3A31); }
NATIVE(0xB9B514, go_on_at_protest, RTS, 0) { go_on_at_protest(script_object()); }

/* $B9B525: turns round; else stands when nothing is carried */
static void turn_or_stand(void)
{
    if (show_turning()) return;
    if (Carried == 0) show_standing();
}
NATIVE(0xB9B525, turn_or_stand, RTS, 0) { turn_or_stand(); }

/* $B9B547: the animation runs as fast as the object in x, at least $140; and it turns round */
static void animate_by_speed_and_turn(u16 o)
{
    u16 speed = magnitude(OBJ_XSPEED(o));
    OBJ_ANIM_SPEED(o) = speed < 0x0140 ? 0x0140 : speed;
    show_turning();
}
NATIVE(0xB9B547, animate_by_speed_and_turn, RTS, 0) { animate_by_speed_and_turn(script_object()); }

/* $B9B55C, the spider on a web (probably): when the web is gone (KongFlags bit 1) the script goes on at $3EC5: bit 2 is set, the
 * Kong stands still in state 1 */
static void leave_web_when_gone(u16 o)
{
    if (KongFlags & 0x0002) return;
    go_on_at(o, 0x3EC5);
    KongFlags |= 0x0004;
    OBJ_XSPEED(o) = 0;
    OBJ_XTARGET(o) = 0;
    OBJ_STATE(o) = STATE_WALK;
}
NATIVE(0xB9B55C, leave_web_when_gone, RTS, 0) { leave_web_when_gone(script_object()); }

/* ---- called ---- */

/* $B9B1EF: sound 8 of the level's kind, 7 when the object looks left */
static void sound_by_facing(u16 o) { level_sound(looks_left(o) ? 7 : 8); }
NATIVE(0xB9B1EF, sound_by_facing, RTS, 0) { sound_by_facing(script_object()); }

/* $B9B3FD: animation $57 (a plain one, not a Kong's), state $6C, and the Kong's number $2A0 as its speed in x */
static void begin_state_6c(void)
{
    begin_animation(0x0057);
    u16 o = object_left_in_x();
    OBJ_STATE(o) = STATE_6C;
    OBJ_XTARGET(o) = constant(0x02A0);
    OBJ_XSPEED(o) = OBJ_XTARGET(o);
}
NATIVE(0xB9B3FD, begin_state_6c, RTS, 0) { begin_state_6c(); }

/* $B9B1FE: in an updraft (KongFlags $4000) the above, else the Kong stands */
static void stand_or_state_6c(void) { if (KongFlags & 0x4000) begin_state_6c(); else show_standing(); }
NATIVE(0xB9B1FE, stand_or_state_6c, RTS, 0) { stand_or_state_6c(); }

/* $B9B22F, the elephant at water (probably; never seen running further than the first test): if the level has such water
 * (LevelFlags2 $20) and there are less than 7 portions, the script goes on where the elephant drinks: at $3193 when the water's
 * surface is less than $38 above its feet and the ground 20 pixels ahead lies under water; in levels whose ground asks for priority
 * (LevelFlags $200) instead when the place 32 pixels ahead lies in one of the stretches of the lists at $18B7 (begins) and $18C1
 * (ends): at $31DC with priority 3, else at $3211. */
bool drink_places_end(u16 o)
{
    /* The loader ($BB9C7F, load_walls() in c/world_load.c) fills what is left of the five with a number from $8000 up, which no place in a level
     * reaches, and only for levels with such lists; without them all ten words are 0, and the original looks on through memory and the hardware's
     * registers until some word is larger. Only the elephant's scripts call this, and only those levels have LevelFlags $200 (probably). The
     * reader asks this, too (c/engine_anim.c): it runs $B9B22F as the original's, where the ASSUME below does not act. */
    if (!(LevelFlags2 & 0x0020) || SprayPower >= 7 || !(LevelFlags & 0x0200)) return true;
    u16 ahead = OBJ_X(o) + (looks_left(o) ? 0xFFE0 : 0x0020);
    for (u16 i = 0; i < 10; i += 2) if (ahead < W16(0x18B7 + i) || ahead < W16(0x18C1 + i)) return true;
    return false;
}
static void drink_at_water(u16 o)
{
    if (!(LevelFlags2 & 0x0020) || SprayPower >= 7) return;
    if (!(LevelFlags & 0x0200)) {
        if ((u16)(WaterY - OBJ_Y(o)) >= 0x0038) return;
        Tmp1C = OBJ_Y(o);
        cpu.x = o; cpu.a = OBJ_X(o) + (looks_left(o) ? 0xFFEC : 0x0014);
        original(0xB880B1, RTL);                              /* kongs: the height of the ground there */
        if (cpu.a < WaterY) return;
        OBJ_ANIM_SCRIPT(object_left_in_x()) = 0x3193;
        return;
    }
    u16 ahead = OBJ_X(o) + (looks_left(o) ? 0xFFE0 : 0x0020);
    for (u16 i = 0;; i += 2) {
        ASSUME(i < 10);                                       /* five stretches; the lists end with a begin that nothing is below */
        if (ahead < W16(0x18B7 + i)) return;
        if (ahead < W16(0x18C1 + i)) break;
    }
    OBJ_ANIM_SCRIPT(o) = (OBJ_ATTR(o) & ATTR_PRIORITY) == ATTR_PRIORITY ? 0x31DC : 0x3211;
}
NATIVE(0xB9B22F, drink_at_water, RTS, 0) { drink_at_water(script_object()); }

/* $B9B2D4: one more portion of water, at most 7, with sound $0A */
static void take_water(void) { if (SprayPower < 7) { SprayPower++; level_sound(0x0A); } }
NATIVE(0xB9B2D4, take_water, RTS, 0) { take_water(); }

/* $B9B340, $B9B359: sprays: makes the thing $3C ($3E); if there was room for it, a portion less (never below 0) and sound 9 */
static void spray(u16 thing)
{
    if (!spawn_no_slot(thing)) return;
    SprayPower--;
    if (SprayPower & 0x8000) SprayPower = 0;
    level_sound(9);
}
NATIVE(0xB9B340, spray, RTS, 0) { spray(0x003C); }
NATIVE(0xB9B359, spray_2, RTS, 0) { spray(0x003E); }

/* $B9B3BE: the Kong's number $290 as speed in x, in the direction it looks; none wanted; the next step of its movement */
static void push_off(u16 o)
{
    OBJ_XSPEED(o) = mirrored(o, constant(0x0290));
    OBJ_XTARGET(o) = 0;
    OBJ_MOVEMENT(o)++;
}
NATIVE(0xB9B3BE, push_off, RTS, 0) { push_off(script_object()); }

/* $B9B413, $B9B41B: makes the thing $22 ($24) */
NATIVE(0xB9B413, spawn_22, RTS, 0) { spawn_no_slot(0x0022); }
NATIVE(0xB9B41B, spawn_24, RTS, 0) { spawn_no_slot(0x0024); }

/* $B9B423: state $6D, the Kong's number $298 as speed in y; the action counts as begun in the air and allows a jump again */
static void begin_state_6d(u16 o)
{
    OBJ_STATE(o) = STATE_6D;
    OBJ_YSPEED(o) = constant(0x0298);
    OBJ_ANIM_FLAGS(o) = (OBJ_ANIM_FLAGS(o) & 0xFFFE) | 0x0800;
}
NATIVE(0xB9B423, begin_state_6d, RTS, 0) { begin_state_6d(script_object()); }

/* $B9B43A, of things: speeds and movement from the numbers of the object's kind ($0C x, in the direction it looks; $0E y; $10 the
 * movement program), and the next state */
static void launch_by_kind(u16 o)
{
    OBJ_XTARGET(o) = mirrored(o, constant(0x0C));
    OBJ_XSPEED(o) = OBJ_XTARGET(o);
    OBJ_YTARGET(o) = constant(0x0E);
    OBJ_YSPEED(o) = OBJ_YTARGET(o);
    OBJ_MOVEMENT(o) = constant(0x10);
    OBJ_STATE(o)++;
}
NATIVE(0xB9B43A, launch_by_kind, RTS, 0) { launch_by_kind(script_object()); }

/* $B9B45E: the bird strikes (probably): state $2E, 4 pixels a frame in the direction it looks */
static void begin_strike(u16 o)
{
    OBJ_STATE(o) = STATE_FLY_STRIKE;
    OBJ_XSPEED(o) = mirrored(o, 0x0400);
    OBJ_XTARGET(o) = OBJ_XSPEED(o);
}
NATIVE(0xB9B45E, begin_strike, RTS, 0) { begin_strike(script_object()); }

/* $B9B4EA: shoots: makes the thing $12; it is moved out of the walls and gets the speed in x of the object being run on top of its
 * own; sound $11 */
static void fire_shot(void)
{
    if (!spawn_no_slot(0x0012)) return;
    out_of_walls(NewObject);
    ASSUME(has_block(NewObject));
    OBJ_XSPEED(NewObject) += OBJ_XSPEED(run_object());
    level_sound(0x11);
}
NATIVE(0xB9B4EA, fire_shot, RTS, 0) { fire_shot(); }

/* $B9B50D: no cry of protest is asked for any more. $B9B57B: bit 2 of KongFlags is cleared. */
NATIVE(0xB9B50D, forget_protest, RTS, 0) { take_protest(); }
static void clear_web_flag(void) { KongFlags &= ~0x0004; }
NATIVE(0xB9B57B, clear_web_flag, RTS, 0) { clear_web_flag(); }
