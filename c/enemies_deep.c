/* Things that come out of the depth of the picture or go into it, and some that only show themselves ($B6C886-$B6CCB5). docs/enemies.md */
#include "enemies.h"

/* ---- depth: what is far away is drawn nearer to the middle of the picture. +2C, +32 = by how much, taken off again before the next move ---- */

/* $B6C9BE */
static void leaves_depth(u16 o) { OBJ_X(o) -= OBJ_2C(o); OBJ_Y(o) -= OBJ_32(o); }
NATIVE(0xB6C9BE, leaves_depth, RTS, X | Y) { leaves_depth(known_object(cpu.y)); }

/* $B6C9FD: distance * depth / $50, with the console's multiplier of mode 7 */
static u16 shortened(u16 distance, u16 depth)
{
    u16 way = magnitude(distance);
    reg8(0x211B, way);
    reg8(0x211B, way >> 8);
    reg8(0x211C, depth);
    way = hw_divide(way * (s8)depth, 0x50, 0);
    return minus(distance) ? negate(way) : way;
}
NATIVE(0xB6C9FD, shortened, RTS, A | X) { ASSUME(cpu.n == cpu.a >> 15); cpu.a = shortened(cpu.a, cpu.y); }          /* behind a subtraction */

static u16 shortened_x(u16 o, u16 depth) { return shortened(CameraX + 0x80 - OBJ_X(o), depth); }
static u16 shortened_y(u16 o, u16 depth) { return shortened(CameraY + 0x80 - OBJ_Y(o), depth); }
/* $B6C9E8, $B6C9D3: nearer to the middle; $B6CBC7, $B6CBAE: away from it */
static void depth_x(u16 o, u16 depth)      { OBJ_X(o) += OBJ_2C(o) = shortened_x(o, depth); }
static void depth_y(u16 o, u16 depth)      { OBJ_Y(o) += OBJ_32(o) = shortened_y(o, depth); }
static void depth_x_away(u16 o, u16 depth) { OBJ_X(o) += OBJ_2C(o) = negate(shortened_x(o, depth)); }
static void depth_y_away(u16 o, u16 depth) { OBJ_Y(o) += OBJ_32(o) = negate(shortened_y(o, depth)); }
NATIVE(0xB6C9E8, depth_x, RTS, X)      { depth_x(known_object(cpu.x), cpu.y); }
NATIVE(0xB6C9D3, depth_y, RTS, X)      { depth_y(known_object(cpu.x), cpu.y); }
NATIVE(0xB6CBC7, depth_x_away, RTS, X) { depth_x_away(known_object(cpu.x), cpu.y); }
NATIVE(0xB6CBAE, depth_y_away, RTS, X) { depth_y_away(known_object(cpu.x), cpu.y); }

/* ---- $B6C886: type 484, stands far away and throws something of type 488 to the front, again and again ----
 * its timer is that of $B6F371, 16 bytes lower than usual (+4C-+52); in states 2 and 3 it also goes up and down with the Kong, between +6A and +6C */
enum { SPAWN_COMES_NEAR = 0x8A, THROWER_DEPTH = 0x14, TIMER_IS_LOWER = 0x10, THROWN_FROM = 0x1400 };

/* $B6C958: the thrown one gets the place, +5E its speed (so that it is in front when it is at the ground), +62, +64 what it aims at */
static void far_thrower_throws(u16 o)
{
    spawn(SPAWN_COMES_NEAR);
    u16 one = NewObject;
    OBJ_66(one) = OBJ_GROUND_Y(o);
    OBJ_62(one) = OBJ_5C(o);
    OBJ_64(one) = OBJ_68(o);
    OBJ_2C(one) = OBJ_2C(o);
    OBJ_32(one) = OBJ_32(o);
    OBJ_5C(one) = THROWN_FROM;
    OBJ_6A(one) = OBJ_GROUND_BELOW(o);
    OBJ_5E(one) = hw_divide(THROWN_FROM, OBJ_GROUND_BELOW(o), 0);
    OBJ_ANIM_SPEED(one) = hw_divide(0x1C00, OBJ_GROUND_BELOW(o), 0);
    start_animation(0x29E);
}
NATIVE(0xB6C958, far_thrower_throws, RTS, X) { far_thrower_throws(this_object()); cpu.x = CurObject; }

/* $B6C91A, $B6C94D */
static void far_thrower_follows_kong(u16 o)
{
    u16 y = OBJ_Y(ActiveKong) - 0x1E;
    if (OBJ_6A(o) >= y) y = OBJ_6A(o);
    else if (OBJ_6C(o) < y) y = OBJ_6C(o);
    OBJ_5E(o) = y;
    u16 away = OBJ_Y(o) - y;
    u16 speed = magnitude(away) >= 0x1E ? OBJ_GROUND(o) : 0x40;     /* +1C: the kind of ground, taken as a speed (probably a number of the level's list) */
    OBJ_66(o) = OBJ_YTARGET(o) = minus(away) ? negate(speed) : speed;
}
NATIVE(0xB6C91A, far_thrower_follows_kong, RTS, X) { known_object(ActiveKong); far_thrower_follows_kong(known_object(cpu.y)); cpu.x = cpu.y; }

static bool far_thrower_moves(u16 o)
{
    run_movement();
    depth_x(o, THROWER_DEPTH);
    depth_y(o, THROWER_DEPTH);
    if (!spawn_timer(o - TIMER_IS_LOWER)) return false;
    far_thrower_throws(o);
    play_sound(0x60C);
    return true;
}
static void far_thrower(u16 o, u16 state)
{
    ASSUME(state <= 3);                                     /* NO_SUCH_STATE */
    if (state == 0 || state == 2) { start_spawn_timer(o - TIMER_IS_LOWER); OBJ_STATE(o)++; }
    leaves_depth(o);
    if (state >= 2) {
        far_thrower_follows_kong(o);
        if (far_thrower_moves(o)) {
            u16 y = OBJ_Y(ActiveKong);
            OBJ_64(NewObject) = (y < OBJ_68(o) ? y : OBJ_68(o)) - 0x3C;
        }
    } else far_thrower_moves(o);
    leave_or_animate();
}
NATIVE(0xB6C886, far_thrower, OBJ, 0) { known_object(ActiveKong); far_thrower(entered_object(), entered_state()); }

/* ---- $B6CA2F: type 488, what it throws. +5C how far away it still is (high byte: the depth), +5E what is taken off each frame, +60 not 0: it can be touched ---- */
enum { SPAWN_SPLASH_NEAR = 0x84, SPAWN_SPLASH_FAR = 0x146 };
static void thrown_near_contact(u16 o) { if (OBJ_60(o) != 0) touch_kong(0); }       /* $B6CABF */
NATIVE(0xB6CABF, thrown_near_contact, RTS, X) { u16 o = known_object(cpu.y); cpu.x = OBJ_60(o) != 0 ? CurObject : o; thrown_near_contact(o); }

static void thrown_near(u16 o, u16 state)
{
    switch (state) {
    case 0: {                                               /* comes nearer */
        thrown_near_contact(o);
        leaves_depth(o);
        run_movement();
        u16 depth = W8(o + 0x5D);
        depth_x(o, depth);
        depth_y(o, depth);
        u16 rest = OBJ_5C(o) - OBJ_5E(o);
        if (minus(rest)) { OBJ_STATE(o)++; OBJ_MOVEMENT(o) = 0x145; rest = 0; }
        OBJ_5C(o) = rest;
        run_animation();
        return;
    }
    case 1: {                                               /* until it is at the ground: jumps up again, with 3/4 of the speed */
        thrown_near_contact(o);
        u16 falls = OBJ_YSPEED(o);
        run_movement();
        if (OBJ_GROUND_BELOW(o) < 0x14) {
            play_level_sound(0x30);
            OBJ_YSPEED(o) = (falls >> 2) - OBJ_YSPEED(o);
            OBJ_66(o) <<= 1;
            OBJ_MOVEMENT(o) = 0x11A;
            OBJ_STATE(o)++;
            OBJ_XSPEED(o) = 0;
            OBJ_ORDER(o) = 0xEA;
            if (remove_if_away()) return;
            start_animation(0x2A0);
            spawn(SPAWN_SPLASH_NEAR);
        }
        run_animation();
        return;
    }
    case 2:
        thrown_near_contact(o);
        run_movement();
        remove_or_animate();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6CA2F, thrown_near, OBJ, 0) { thrown_near(entered_object(), entered_state()); }

/* ---- $B6CAD0: type 48C, the other way round: comes from in front of the picture. +68 not 0: it has been at the ground ---- */
/* $B6CB93 */
static void thrown_far_contact(u16 o) { if (OBJ_60(o) != 0) { touch_kong(0); strike(0x40, 0x38); } }
NATIVE(0xB6CB93, thrown_far_contact, RTS, X) { u16 o = known_object(cpu.y); cpu.x = OBJ_60(o) != 0 ? CurObject : o; thrown_far_contact(o); }
/* $B6CB36 */
static void thrown_far_moves(u16 o)
{
    if (OBJ_68(o) != 0) { run_movement_program(1); OBJ_YSPEED(o) += OBJ_66(o); return; }
    u16 program = OBJ_MOVEMENT(o) & 0xFF00;
    if (OBJ_60(o) == 0) { run_movement_program(program | 0x1A); return; }
    run_movement_program(program | 0x45);
    if (OBJ_GROUND_BELOW(o) >= 0x14) return;
    play_level_sound(0x30);
    OBJ_68(o)++;
    OBJ_YSPEED(o) = -0x280;
    OBJ_ORDER(o) = 0xC0;
    spawn(SPAWN_SPLASH_FAR);
    set_priority(NewObject, 0x2000);
}
NATIVE(0xB6CB36, thrown_far_moves, RTS, X) { thrown_far_moves(this_object()); cpu.x = CurObject; }

static void thrown_far(u16 o, u16 state)
{
    ASSUME(state <= 1);                                     /* NO_SUCH_STATE */
    thrown_far_contact(o);
    leaves_depth(o);
    thrown_far_moves(o);
    u16 depth = W8(o + 0x5D);
    if (state == 0) {
        depth_x_away(o, depth);
        depth_y_away(o, depth);
        u16 rest = OBJ_5C(o) - OBJ_5E(o);
        if (minus(rest)) { OBJ_STATE(o)++; rest = 0; }
        OBJ_5C(o) = rest;
        OBJ_VISIBLE(o) = 0;
        run_animation();
        return;
    }
    depth_x(o, depth);
    depth_y(o, depth);
    u16 way = OBJ_5C(o) + OBJ_5E(o);
    OBJ_5C(o) = way >= 0x2000 ? 0x2000 : way;
    if (!minus(OBJ_YSPEED(o))) set_priority(o, 0x1000);
    remove_or_animate();
}
NATIVE(0xB6CAD0, thrown_far, OBJ, 0) { thrown_far(entered_object(), entered_state()); }

/* ---- $B6CBE0: type 490, flies about with a second picture (a light, probably); who jumps on it puts it out for a while (probably) ----
 * +68 frames until it can be touched again, +6A, +6B, +6C numbers for the picture */
#define PictureX      W16(0x1B77)        /* where the second picture stands (probably) */
#define PictureY      W16(0x1B79)
static void lantern_begins(u16 o) { W8(0x1B6D) = OBJ_6A(o); W8(0x1B6B) = OBJ_6A(o) >> 8; }          /* $B6CC8B */
NATIVE(0xB6CC8B, lantern_begins, RTS, X | Y | C) { lantern_begins(known_object(cpu.x)); }
static void lantern(u16 o, u16 state)
{
    u16 counts = o;                                         /* whose +68 is counted down */
    switch (state) {
    case 0:
        OBJ_STATE(o)++;
        target_follows_facing(o);
        lantern_begins(o);
        break;
    case 1: case 2:
        break;
    case 3:
        look_at_kong(o);
        counts = ActiveKong;                                /* `tyx`, but Y is the Kong by now: a fault of the original, in this one frame */
        lantern_begins(o);
        OBJ_STATE(o)--;
        break;
    default: NO_SUCH_STATE;
    }
    OBJ_68(counts)--;
    if (minus(OBJ_68(counts))) {
        OBJ_68(counts)++;
        if (touch_kong_3(0, 0, 0xA0) == KONG_BEAT_IT) {
            u16 who = known_object(OtherObject);
            play_sound(0x662);
            play_sound(0x763);
            u16 speed = OBJ_X(o) >= OBJ_X(who) ? -0x300 : 0x300;            /* the Kong away from it, it the other way */
            OBJ_XSPEED(o) += minus(speed) ? 0x180 : -0x180;
            if (ask_kong_action(0x13)) { AskedXSpeed = speed; AskedYSpeed = 0; AskedValue = 0; }
            OBJ_68(o) = 0x0F;
            W16(0x1B6F) = OBJ_6C(o);
            W16(0x15E6) = 1;
            start_animation(0x273);
        }
    }
    run_movement();
    PictureX = OBJ_X(o) - 0x86;
    PictureY = OBJ_Y(o) - 0x68;
    leave_or_animate();
}
NATIVE(0xB6CBE0, lantern, OBJ, 0) { known_object(ActiveKong); lantern(entered_object(), entered_state()); }

/* ---- four small ones ---- */
/* $B6CC9A: type 49C: is not there for +5C frames */
NATIVE(0xB6CC9A, shows_later, OBJ, 0)
{
    u16 o = entered_object();
    OBJ_5C(o)--;
    if (OBJ_5C(o) != 0 && !minus(OBJ_5C(o))) return;
    if (OBJ_5C(o) == 0) OBJ_VISIBLE(o) = 0;
    run_animation();
}
NATIVE(0xB6CCA9, moves_and_shows, OBJ, 0) { entered_object(); run_movement(); run_animation(); }     /* type 3CC */
NATIVE(0xB6CCB0, does_nothing, OBJ, 0)    { }                                                         /* type 3FC */
NATIVE(0xB6CCB3, only_shows, OBJ, 0)      { entered_object(); run_animation(); }                     /* type 04C */
