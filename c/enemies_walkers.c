/* Walkers, buzzers, swimmers; floating platforms that give way; what comes from above and rolls ($B680DE-$B6840D, $B6847B-$B68930). docs/enemies.md
 * The usual order in a state: was it struck, does it touch a Kong, picture, movement, leave when it is far away. */
#include "enemies.h"

/* ---- $B680DE: type 2F8, a walking enemy ---- */
enum { WALKER_STEP_SOUND = 0x4B /* frames */ };
static void walker_beaten(u16 o, u16 sound)
{
    play_sound(sound);
    begin_defeat(0x137);
    throw_off();
    OBJ_STATE(o)++;
    leave_if_away();
}
static void walker(u16 o, u16 state)
{
    switch (state) {
    case 0:                                                 /* walks */
        if (++OBJ_6A(o) == WALKER_STEP_SOUND) { OBJ_6A(o) = 0; play_sound(0x63D); }
        if (was_struck(0x38) != NOT_STRUCK) { walker_beaten(o, 0x63C); return; }
        if (touch_kong(0x08A8) == KONG_BEAT_IT) { walker_beaten(o, 0x63B); return; }
        run_animation();
        run_movement();
        leave_if_away();
        return;
    case 1:                                                 /* beaten */
        run_movement();
        run_animation();
        fall_away();
        return;
    case 2:                                                 /* until the Kong is in state $6B */
        if (OBJ_STATE(known_object(ActiveKong)) == 0x6B) { OBJ_STATE(o)++; start_animation(0x138); }
        else { run_movement(); run_animation(); }
        leave_if_away();
        return;
    case 3:
        run_animation();
        leave_if_away();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB680DE, walker, OBJ, 0) { walker(entered_object(), entered_state()); }

/* ---- $B68170: type 2FC, a flying enemy with a humming sound ---- */

/* $B68212 */
static void hum(void) { loop_sound(0x644); loop_sound(0x545); }
NATIVE(0xB68212, hum, RTS, 0) { hum(); }

static void buzzer_flies(void)
{
    run_animation();
    run_movement();
    hum();
    leave_if_away();
}
static void buzzer_beaten(u16 o)
{
    begin_defeat(0x13D);
    throw_off();
    OBJ_STATE(o) = 2;
}
static void buzzer(u16 o, u16 state)
{
    switch (state) {
    case 0: case 1:                                         /* 0: anything beats it; 1: only one kind of attack */
        if (state == 0 ? was_struck(0x38) != NOT_STRUCK : was_struck(0x20) == STRUCK) { buzzer_beaten(o); leave_if_away(); return; }
        if (touch_kong(0) >= KONG_BOUNCED) { buzzer_beaten(o); leave_if_away(); return; }          /* it is gone, too, when the two only bounce apart */
        buzzer_flies();
        return;
    case 2:
        run_movement();
        run_animation();
        fall_away();
        return;
    case 3:                                                 /* gets another palette when it is beaten and drops slowly */
        if (was_struck(0x120) != NOT_STRUCK) {
            set_palette_of(o, 0x2F);
            buzzer_beaten(o);
            OBJ_YSPEED(o) = -0x80;
            leave_if_away();
            return;
        }
        if (W16(0x18E9) != 1) { load_hit_box(); NoContactEffect++; kong_contact(0x55); }
        buzzer_flies();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB68170, buzzer, OBJ, 0) { buzzer(entered_object(), entered_state()); }

/* ---- $B68221: type 300, an enemy under water ---- */
static void swimmer(u16 o, u16 state)
{
    switch (state) {
    case 0:
        if (touch_kong_3(0, 0, 0xA0) == KONG_BEAT_IT) {
            begin_defeat(0x140);
            throw_off();
            OBJ_STATE(o)++;
            leave_if_away();
            return;
        }
        offer_to_fish(o);
        if (++OBJ_6A(o) == 0x4B) OBJ_6A(o) = 0;             /* counts like the walker's, but for nothing */
        run_animation();
        run_movement();
        leave_if_away();
        return;
    case 1:
        run_movement();
        run_animation();
        fall_away();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB68221, swimmer, OBJ, 0) { swimmer(entered_object(), entered_state()); }

/* ---- $B68272: type 27C, a platform that sinks a little under who lands on it ----
 * It has two places (split_place()): +2C, +32 where the movement program has it, +59 how many pixels lower it is drawn.
 * +46 the movement program it changes to when somebody stands on it, negative: frames until it stops; +48 its box; +68 somebody stands on it;
 * +6A how far the landing pushes, +6C how far it is, both in 1/256 pixel; +40 a second object that is drawn at the same place. */
#define PLATFORM_NEXT_MOVE(o)  OBJ_ANIM_SCRIPT(o)
#define PLATFORM_BOX(o)        OBJ_ANIM_ROUTINE(o)
#define PLATFORM_PARTNER(o)    OBJ_ANIMATION(o)
#define PLATFORM_LOADED(o)     OBJ_68(o)
#define PLATFORM_PUSH(o)       OBJ_6A(o)
#define PLATFORM_DEPTH(o)      OBJ_6C(o)

/* $B6834B */
void platform_begins(u16 o)
{
    split_place();
    PLATFORM_PUSH(o) = 0;
    PLATFORM_DEPTH(o) = 0;
    OBJ_STATE(o)++;
}
NATIVE(0xB6834B, platform_begins, RTS, X) { platform_begins(this_object()); cpu.x = CurObject; }

/* $B683B3: down to PLATFORM_PUSH with half of what is left, at most 3 pixels a frame, then back with a quarter, at most 2 */
void platform_gives_way(u16 o)
{
    u16 way = PLATFORM_PUSH(o) - PLATFORM_DEPTH(o);
    if (PLATFORM_PUSH(o) == 0 && way == 0) { OBJ_58(o) = 0; return; }
    if (PLATFORM_PUSH(o) != 0 && !minus(way)) {
        way >>= 1;
        PLATFORM_DEPTH(o) += way >= 0x300 ? 0x300 : way >= 0x40 ? way : 0x40;
        if (!minus(PLATFORM_DEPTH(o) - PLATFORM_PUSH(o))) PLATFORM_PUSH(o) = 0;
    } else {
        way = half(half(way));
        PLATFORM_DEPTH(o) += way < 0xFE00 ? 0xFE00 : way >= 0xFFE0 ? 0xFFE0 : way;       /* unsigned: a way that is positive after all counts as far up */
        if (minus(PLATFORM_DEPTH(o) - PLATFORM_PUSH(o))) { PLATFORM_PUSH(o) = 0; PLATFORM_DEPTH(o) = 0; OBJ_58(o) = 0; return; }
    }
    OBJ_58(o) = PLATFORM_DEPTH(o) & 0xFF00;
}
NATIVE(0xB683B3, platform_gives_way, RTS, X) { platform_gives_way(known_object(cpu.x)); }
NATIVE(0xB683AF, platform_gives_way_far, RTL, 0) { platform_gives_way(known_object(cpu.x)); }

/* $B68364: after the box was compared with who falls on it: `landed` as from stand_on_fixed_box() */
static void platform_is_landed_on(u16 o, int landed)
{
    if (landed == RIDER_NONE) { PLATFORM_LOADED(o) = 0; return; }
    if (landed == RIDER_FIRM) return;                                /* stands there already */
    u16 who = NewObject;
    if (!minus(OBJ_YSPEED(who))) {
        u16 weight = OBJ_TYPE(who) == TYPE_KONG_1 ? 0x600 : OBJ_TYPE(who) == TYPE_KONG_2 ? 0xA00 : 0x800;
        if (weight != 0x800) W8(o + 0x68) = 1;              /* only a Kong sets it off */
        if (weight >= PLATFORM_PUSH(o)) { PLATFORM_PUSH(o) = weight; play_sound(0x763); }
    } else W8(o + 0x68) = 1;
}
/* $B68356, $B68360: called when all objects have run (defer_call()) */
static void platform_carries_fixed_box(void) { u16 o = this_object(); platform_is_landed_on(o, stand_on_fixed_box(PLATFORM_BOX(o))); }
static void platform_carries(void)           { u16 o = this_object(); platform_is_landed_on(o, stand_on_box(cpu.a)); }
NATIVE(0xB68356, platform_carries_fixed_box, RTL, 0) { platform_carries_fixed_box(); }
NATIVE(0xB68360, platform_carries, RTL, 0) { platform_carries(); }
enum { PLATFORM_CARRIES_FIXED_BOX = 0x8356, PLATFORM_CARRIES = 0x8360 };

/* $B682E8 */
static void platform_moves_partner(u16 o)
{
    u16 partner = PLATFORM_PARTNER(o);
    OBJ_X(partner) = OBJ_X(o);
    OBJ_Y(partner) = OBJ_Y(o);
    W8(partner + 0x59) = W8(o + 0x59);
}
NATIVE(0xB682E8, platform_moves_partner, RTS, 0) { known_object(PLATFORM_PARTNER(known_object(cpu.x))); platform_moves_partner(cpu.x); }

static void platform_gets_partner(u16 o, u16 number)
{
    PLATFORM_LOADED(o) = 0;
    platform_begins(o);
    spawn(number);
    PLATFORM_PARTNER(NewObject) = o;
    PLATFORM_PARTNER(o) = NewObject;
}
/* `mover`: whose next move it is: its own, but in the frame that makes the partner, by mistake, the partner's (Y still holds NewObject at the `tyx`) */
static void platform_with_partner_moves(u16 o, u16 mover, bool gives_way)
{
    u16 next = PLATFORM_NEXT_MOVE(mover);
    if (minus(next)) {
        if (!minus(++PLATFORM_NEXT_MOVE(mover))) OBJ_MOVEMENT(mover) = 9;
    } else if (next != 0 && (gives_way ? PLATFORM_LOADED(mover) != 0 : minus(W16(0x194F)))) {      /* somebody stands on it; or the level says so */
        OBJ_MOVEMENT(mover) = next;
        PLATFORM_NEXT_MOVE(mover) = 0;
    }
    move_split_place();
    if (gives_way) platform_gives_way(o);
    platform_moves_partner(o);
    defer_call(PLATFORM_CARRIES_FIXED_BOX, THIS_BANK);
    if (leave_if_away()) remove_other_object(PLATFORM_PARTNER(o));      /* the block is free now, but still holds the number */
}
static void platform(u16 o, u16 state)
{
    switch (state) {
    case 0:
        platform_begins(o);
        /* fall through */
    case 1:
        move_split_place();
        platform_gives_way(o);
        defer_call(PLATFORM_CARRIES, THIS_BANK);
        leave_if_away();
        return;
    case 2:
        platform_gets_partner(o, 0x31A);
        platform_with_partner_moves(o, NewObject, true);
        return;
    case 3:
        platform_with_partner_moves(o, o, true);
        return;
    case 4:                                                 /* the partner: nothing of its own */
        return;
    case 5:
        platform_gets_partner(o, 0x34C);
        platform_with_partner_moves(o, NewObject, false);
        return;
    case 6:
        platform_with_partner_moves(o, o, false);
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB68272, platform, OBJ, 0)
{
    u16 o = entered_object(), state = entered_state();
    if (state == 3 || state == 6) known_object(PLATFORM_PARTNER(o));
    platform(o, state);
}

/* ---- $B6847B: type 178, a place that sends the pursuer after the Kong; $B68507: type 374, the pursuer ----
 * The place: its own X, +5C the other end; the numbers from +4C on go to the pursuer. $1B6B = the pursuer that is there, 0 = none. */
#define Pursuer          W16(0x1B6B)
enum { SPAWN_PURSUER = 0x82, PURSUER_FOLLOWS = 1, PURSUER_LEAVES = 2, CONST_PURSUER_COMES = 8 };
static void pursuer_place(u16 o)
{
    u16 kong = known_object(ActiveKong);
    if (!minus((u16)(OBJ_5C(o) - OBJ_X(kong)) ^ OBJ_5E(o))) {               /* +5E: which side of +5C belongs to it */
        if (Pursuer != 0) OBJ_STATE(Pursuer) = PURSUER_LEAVES;
    } else if (Pursuer != 0) {
        u16 pursuer = Pursuer;
        if (OBJ_STATE(pursuer) == PURSUER_LEAVES) {
            OBJ_STATE(pursuer) = PURSUER_FOLLOWS;
            Constants = OBJ_CONSTANTS(pursuer);
            if (CameraY >= OBJ_Y(pursuer)) OBJ_YSPEED(pursuer) = constant(CONST_PURSUER_COMES);
        }
    } else {
        spawn(SPAWN_PURSUER);
        u16 pursuer = NewObject;
        Pursuer = pursuer;
        OBJ_X(pursuer) = OBJ_5C(o);
        OBJ_Y(pursuer) = CameraY;
        OBJ_CONSTANTS(pursuer) = OBJ_4C(o);
        OBJ_GROUND_Y(pursuer) = OBJ_60(o);
        OBJ_6A(pursuer) = OBJ_62(o);
        OBJ_60(pursuer) = OBJ_64(o);
        OBJ_5E(pursuer) = OBJ_66(o);
        OBJ_6C(pursuer) = OBJ_68(o);
        OBJ_68(pursuer) = OBJ_6A(o);
        OBJ_64(pursuer) = OBJ_6C(o);
    }
    leave_if_away();
}
NATIVE(0xB6847B, pursuer_place, OBJ, 0) { other_object(Pursuer); pursuer_place(entered_object()); }

/* $B685ED: the Kong bounces off it */
static void pursuer_contact(u16 o)
{
    if (touch_kong(0x8000) == KONG_NOT_TOUCHED) { cpu.c = 0; return; }      /* the carry flag of each step is handed on */
    cpu.c = ContactKind >= 4;
    if (ContactKind != 4) return;
    answer_contact();
    if (!minus(OBJ_YSPEED(o))) OBJ_YSPEED(o) = 0;
}
NATIVE(0xB685ED, pursuer_contact, RTS, X | C) { pursuer_contact(this_object()); cpu.x = CurObject; }

/* $B6860E */
static void pursuer_aims(u16 o)
{
    OBJ_5C(o) = OBJ_X(ActiveKong);
    OBJ_XTARGET(o) = OBJ_62(o);
    OBJ_YTARGET(o) = OBJ_66(o);
}
/* $B6861C: movement programs 14 and 13 (its Y and X speed, probably); the targets stay.
 * Known difference, seen only with an invented Y (level 50): the ground's routine ($B7D9A2) then reads the original's own stack, where the two targets lie, and the
 * scratch words $50 and $9C differ by 4. With the same two pushes the C gives the same (tried 2026-12-24: 30 differences, then 0). */
static void pursuer_moves(void)
{
    u16 o = this_object();
    u16 x = OBJ_XTARGET(o), y = OBJ_YTARGET(o);
    run_movement_program(0x0E);
    run_movement_program(0x0D);
    OBJ_XTARGET(o) = x;
    OBJ_YTARGET(o) = y;
}
NATIVE(0xB6861C, pursuer_moves, RTS, X) { pursuer_moves(); cpu.x = CurObject; }

enum { CONST_PURSUER_X_NEAR = 6, CONST_PURSUER_Y_NEAR = 8, CONST_PURSUER_X = 0x0A, CONST_PURSUER_Y = 0x0C, CONST_PURSUER_1A = 0x0E, CONST_PURSUER_1C = 0x10 };
static void pursuer_follows(u16 o)
{
    u16 kong = known_object(ActiveKong);
    if (OBJ_COLLIDES(kong) & 0x100) {                       /* the Kong cannot be touched (probably): it stays at the top of the picture */
        pursuer_aims(o);
        u16 kept = OBJ_5E(o);
        OBJ_5E(o) = CameraY + 0x10;
        run_movement();
        OBJ_5E(o) = kept;
    } else if (OBJ_Y(kong) >= OBJ_6A(o)) {
        pursuer_aims(o);
        run_movement();
    } else {                                                /* straight at the Kong's head */
        bool above = (u16)(OBJ_Y(kong) - 0x0E) >= OBJ_Y(o), left = OBJ_X(kong) >= OBJ_X(o);
        OBJ_YTARGET(o) = above ? constant(CONST_PURSUER_Y_NEAR) : negate(constant(CONST_PURSUER_Y_NEAR));
        OBJ_66(o) = minus(OBJ_YTARGET(o)) ? negate(constant(CONST_PURSUER_Y)) : constant(CONST_PURSUER_Y);
        OBJ_62(o) = left ? constant(CONST_PURSUER_X) : negate(constant(CONST_PURSUER_X));
        OBJ_XTARGET(o) = minus(OBJ_62(o)) ? negate(constant(CONST_PURSUER_X_NEAR)) : constant(CONST_PURSUER_X_NEAR);
    }
    pursuer_moves();
    run_animation();
}
static void pursuer_leaves(u16 o)
{
    pursuer_contact(o);
    OBJ_XTARGET(o) = 0;
    OBJ_YTARGET(o) = -0x200;
    if (remove_if_away()) { Pursuer = 0; return; }
    pursuer_moves();
    run_animation();
}
static void pursuer(u16 o, u16 state)
{
    loop_sound(0x562);
    switch (state) {
    case 0:
        OBJ_62(o) = constant(CONST_PURSUER_X);
        OBJ_66(o) = constant(CONST_PURSUER_Y);
        OBJ_GROUND_BELOW(o) = constant(CONST_PURSUER_1A);
        OBJ_GROUND(o) = constant(CONST_PURSUER_1C);
        OBJ_2C(o) = OBJ_GROUND_Y(o);
        OBJ_STATE(o)++;
        /* fall through */
    case PURSUER_FOLLOWS:
        pursuer_contact(o);
        if (OBJ_X(ActiveKong) >= OBJ_6C(o) && OBJ_X(ActiveKong) >= OBJ_68(o)) { OBJ_STATE(o)++; pursuer_leaves(o); }
        else pursuer_follows(o);
        return;
    case PURSUER_LEAVES:
        pursuer_leaves(o);
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB68507, pursuer, OBJ, 0) { known_object(ActiveKong); pursuer(entered_object(), entered_state()); }

/* ---- $B6863B: type 378; $B6871F: type 37C: brittle things that go to pieces ---- */

/* $B68766: four pieces (probably: things $13E, $140, $142), dy pixels from their usual place */
static void fly_to_pieces(u16 dy)
{
    for (u16 piece = 0x13E; piece <= 0x142; piece += 2) { spawn(piece); OBJ_Y(NewObject) += dy; }
}
NATIVE(0xB68766, fly_to_pieces, RTS, X) { fly_to_pieces(cpu.a); cpu.x = CurObject; }

enum { BRITTLE_BROKEN = 2 };
/* $B6873C: whatever touches it breaks it */
static void brittle_contact(u16 o)
{
    if (was_struck(0x18) == NOT_STRUCK) {
        load_hit_box();
        NoContactEffect++;
        if (kong_contact(0) == KONG_NOT_TOUCHED) return;
    }
    OBJ_6A(o) = 4;
    OBJ_STATE(o) = BRITTLE_BROKEN;
    fly_to_pieces(-5);
}
NATIVE(0xB6873C, brittle_contact, RTS, X) { brittle_contact(this_object()); cpu.x = CurObject; }

/* $B686F0: gone after four frames */
static void brittle_is_broken(u16 o)
{
    if (--OBJ_6A(o) != 0) return;
    play_sound(0x60E);
    play_sound(0x70F);
    forget_place();
    remove_object();
}

/* +5C, +5E, +60, +62: left, right, top, bottom of its room, from the list relative to its place; +64 its place; +66 its speed */
static void brittle_follower(u16 o, u16 state)
{
    switch (state) {
    case 0:
        OBJ_STATE(o)++;
        OBJ_64(o) = OBJ_X(o);
        OBJ_5C(o) += OBJ_X(o);
        OBJ_5E(o) += OBJ_X(o);
        OBJ_60(o) += OBJ_Y(o);
        OBJ_62(o) += OBJ_Y(o);
        /* fall through */
    case 1: {
        brittle_contact(o);
        u16 kong = known_object(ActiveKong);
        if (OBJ_Y(kong) >= OBJ_60(o) && OBJ_Y(kong) < OBJ_62(o)) {          /* the Kong is on its level: below or above him */
            u16 way = OBJ_X(kong) - OBJ_X(o);
            if (magnitude(way) < 8) {
                OBJ_XTARGET(o) = 0;
                if (magnitude(OBJ_XSPEED(o)) < 0x40) OBJ_XSPEED(o) = 0;
            } else OBJ_XTARGET(o) = minus(way) ? negate(OBJ_66(o)) : OBJ_66(o);
        } else {                                                            /* back to its place */
            u16 way = magnitude(OBJ_X(o) - OBJ_64(o));
            AimY = way;
            if (OBJ_66(o) >> 5 < way) OBJ_XTARGET(o) = OBJ_X(o) < OBJ_64(o) ? OBJ_66(o) : negate(OBJ_66(o));
            else OBJ_XTARGET(o) = 0;
        }
        run_movement_program(0x0D);
        u16 x;
        if (OBJ_5C(o) >= OBJ_X(o)) x = OBJ_5C(o);
        else if (OBJ_5E(o) < OBJ_X(o)) x = OBJ_5E(o) + 1;
        else { leave_or_animate(); return; }
        OBJ_X(o) = x;                                                       /* at the edge: it stops unless it wants to go back */
        if (!minus((u16)(x - OBJ_64(o)) ^ OBJ_XTARGET(o))) { OBJ_XTARGET(o) = 0; OBJ_XSPEED(o) = 0; }
        leave_or_animate();
        return;
    }
    case BRITTLE_BROKEN:
        brittle_is_broken(o);
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6863B, brittle_follower, OBJ, 0) { brittle_follower(entered_object(), entered_state()); }

static void brittle_mover(u16 o, u16 state)
{
    switch (state) {
    case 0:
        OBJ_STATE(o)++;
        if (minus(OBJ_XTARGET(o))) flip_x(o);
        /* fall through */
    case 1:
        brittle_contact(o);
        run_movement();
        leave_or_animate();
        return;
    case BRITTLE_BROKEN:
        brittle_is_broken(o);
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6871F, brittle_mover, OBJ, 0) { brittle_mover(entered_object(), entered_state()); }

/* ---- $B6879A: type 3D8, makes rolling enemies; $B6881B: type 380, one of them ----
 * The maker: +5C frames between two, +60 how fast they come out, +64 and +66 their speeds, +68 0 to the left, negative to the right, else towards the Kong; +6A how far down they go */
enum { SPAWN_ROLLER = 0x86 };
static void roller_maker(u16 o, u16 state)
{
    ASSUME(state <= 1);                                     /* NO_SUCH_STATE */
    if (state == 0) { OBJ_5E(o) = 1; OBJ_STATE(o)++; }
    if (--OBJ_5E(o) == 0) {
        OBJ_5E(o) = OBJ_5C(o);
        if (spawn(SPAWN_ROLLER)) {
            u16 roller = NewObject;
            OBJ_YSPEED(roller) = OBJ_60(o);
            OBJ_60(roller) = OBJ_6A(o);
            u16 way = OBJ_68(o), speed = OBJ_66(o);
            bool right = minus(way) || (way != 0 && OBJ_X(o) < OBJ_X(known_object(ActiveKong)));
            if (right) OBJ_5C(roller) = OBJ_64(o);
            else {
                OBJ_ATTR(roller) |= ATTR_FLIP_X;
                OBJ_5C(roller) = negate(OBJ_64(o));
                speed = negate(speed);
            }
            OBJ_5E(roller) = OBJ_XSPEED(roller) = OBJ_XTARGET(roller) = speed;
            if (!is_away()) play_level_sound(0x32);
        }
    }
    leave_if_away();
}
NATIVE(0xB6879A, roller_maker, OBJ, 0) { roller_maker(entered_object(), entered_state()); }

enum { ROLLER_BEATEN = 3 };
/* the ends of $B688E9 and $B68917: true = it is beaten and its routine is over */
static bool roller_beaten(u16 sound) { play_sound(sound); be_beaten(ROLLER_BEATEN, 0x1B0); return true; }
static bool roller_contact(void)
{
    if (was_struck(0x38) != NOT_STRUCK) return roller_beaten(0x63C);
    if (touch_kong(0x0008) >= KONG_BOUNCED) return roller_beaten(0x63B);
    return false;
}
static bool roller_contact_flying(void)                     /* here the two sounds are the other way round */
{
    if (was_struck(0x38) != NOT_STRUCK) return roller_beaten(0x63B);
    if (touch_kong(0x08AA) >= KONG_BOUNCED) return roller_beaten(0x63C);
    return false;
}

/* on the ground its picture follows from the slope: 14 words for each direction, the second half for slopes that go down to the right */
enum { ROLLER_PICTURES_RIGHT = 0x8931, ROLLER_PICTURES_LEFT = 0x894D, ROLLER_LEVEL_PICTURE = 0x2D19 /* on flat ground it is animated */, ROLLS = 0x1B1 };
static void roller_rolls(u16 o)
{
    u16 ground = OBJ_GROUND(o), speed = OBJ_XSPEED(o);
    if (OBJ_GROUND_BELOW(o) == 0 && ground != 0 && ground != GROUND_LEVEL_MIRRORED)
        speed = minus(ground ^ speed) ? OBJ_5C(o) : OBJ_5E(o);              /* down or up the slope */
    OBJ_XTARGET(o) = speed;
    ASSUME((ground & 0x7FFF) <= 6);                         /* rollers live where the map has nothing but slopes; else the table of pictures would be left (probably) */
    Tmp1A = minus(speed) ? ROLLER_PICTURES_LEFT : ROLLER_PICTURES_RIGHT;
    u16 picture = b6w(Tmp1A + (u16)(ground * 2) + (minus(ground) ? 14 : 0));
    if (picture == ROLLER_LEVEL_PICTURE) {
        if (OBJ_ANIMATION(o) == ROLLS) run_animation(); else start_animation(ROLLS);
    } else { OBJ_FRAME(o) = picture; OBJ_ANIMATION(o) = 0; }
    run_movement();
    if ((OBJ_GROUND(o) & 0x0F) == 6) { OBJ_Y(o) = OBJ_Y_BEFORE(o); OBJ_YSPEED(o) = 0; }       /* too steep: stays up */
}
static void roller(u16 o, u16 state)
{
    switch (state) {
    case 0:                                                 /* comes out */
        if (roller_contact_flying()) return;
        run_movement_program(0x15);
        run_animation();
        return;
    case 1:                                                 /* falls until it touches something */
        if (roller_contact()) return;
        run_movement_program(0x44);
        if (OBJ_CONTACT_WORD(o) != 0) { OBJ_STATE(o)++; if (!is_away()) play_level_sound(0x31); }
        run_animation();
        return;
    case 2:
        if ((u16)(CameraX + 0x140) >= OBJ_X(o) && OBJ_6A(o) == 0) { OBJ_6A(o)++; play_level_sound(0x31); }        /* once, when it comes near */
        if (OBJ_Y(o) >= OBJ_60(o)) { remove_object(); return; }
        if (roller_contact()) return;
        roller_rolls(o);
        return;
    case ROLLER_BEATEN:
        beaten_flies();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6881B, roller, OBJ, 0)
{
    roller(entered_object(), entered_state());
}
