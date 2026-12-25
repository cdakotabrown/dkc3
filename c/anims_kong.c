/* Routines of the animation scripts, part 2 ($B9A91E-$B9AD69, $B9ADAA-$B9ADD1): the Kongs on foot: questions about speed and ground,
 * the ends of rolling and jumping, ropes. docs/anims.md
 * X at entry is the object whose script runs; "o" below. Questions answer with the carry: true = the script goes to its other part. */
#include "anims.h"

enum { GROUND_NOW = 0x0001, ON_OBJECT_BEFORE = 0x1000, UP = 0x0800, RIGHT = 0x0100, LEFT_OR_RIGHT = 0x0300, BUTTON_Y = 0x4000 };
#define CounterObject W16(0x18DF)      /* area world: the object that shows a count, or 0 */
static u16 return_place(u16 o) { return OBJ_6C(o); }      /* of a Kong: the place in the script to go back to */

/* ---- questions ---- */

/* $B9A91E: is up held? */
static bool asks_up_held(void) { return PadHeld & UP; }
NATIVE(0xB9A91E, asks_up_held, RTS, C) { cpu.c = asks_up_held(); }

/* $B9A928: on the ground now, or on an object in the frame before? $B9A931: neither? */
static bool asks_on_ground(u16 o) { return OBJ_CONTACT_WORD(o) & (ON_OBJECT_BEFORE | GROUND_NOW); }
NATIVE(0xB9A928, asks_on_ground, RTS, C) { cpu.c = asks_on_ground(script_object()); }
NATIVE(0xB9A931, asks_in_air, RTS, C) { cpu.c = !asks_on_ground(script_object()); }

/* $B9A93C: is the object being run faster than 2 pixels a frame? $B9A94F: at least $C0? */
static bool asks_faster_than_2(void) { return magnitude(OBJ_XSPEED(run_object())) >= 0x0201; }
NATIVE(0xB9A93C, asks_faster_than_2, RTS, C) { cpu.c = asks_faster_than_2(); }
static bool asks_not_slow(void) { return magnitude(OBJ_XSPEED(run_object())) >= 0x00C0; }
NATIVE(0xB9A94F, asks_not_slow, RTS, C) { cpu.c = asks_not_slow(); }

/* $B9A962: does it rise? $B9A966: does it not? (no script names the second one) */
static bool asks_rising(u16 o) { return OBJ_YSPEED(o) & 0x8000; }
NATIVE(0xB9A962, asks_rising, RTS, C) { cpu.c = asks_rising(script_object()); }
NATIVE(0xB9A966, asks_not_rising, RTS, C) { cpu.c = !asks_rising(script_object()); }

/* $B9A983: in the air (now and in the frame before) and not yet $F0 below the picture's top? */
static bool asks_falling_in_picture(u16 o)
{
    return !(OBJ_CONTACT_WORD(o) & STANDS) && (s16)(OBJ_Y(o) - CameraY - 0x00F0) < 0;
}
NATIVE(0xB9A983, asks_falling_in_picture, RTS, C) { cpu.c = asks_falling_in_picture(script_object()); }

/* $B9AA34: is this not a level (the mode's routine is not $B38076)? Never seen running. */
static bool asks_outside_level(void) { return ModeRoutine != 0x8076; }
NATIVE(0xB9AA34, asks_outside_level, RTS, C) { cpu.c = asks_outside_level(); }

/* $B9AB2F: is there no counter of type $28C? */
static bool asks_no_counter(void)
{
    if (CounterObject == 0) return true;
    ASSUME(has_block(CounterObject));                         /* area world sets it from an object */
    return OBJ_TYPE(CounterObject) != 0x028C;
}
NATIVE(0xB9AB2F, asks_no_counter, RTS, C) { cpu.c = asks_no_counter(); }

/* $B9AC95: has +5E a value? On the way the animation gets faster by a quarter of how far the Y speed is above -4 pixels a frame
 * (rounded as the shifts leave it). */
static bool speed_up_and_ask_5e(u16 o)
{
    u16 above = OBJ_YSPEED(o) + 0x0400;
    if (!(above & 0x8000)) OBJ_ANIM_SPEED(o) += (above >> 2) + (above >> 1 & 1);
    return OBJ_5E(o) != 0;
}
NATIVE(0xB9AC95, speed_up_and_ask_5e, RTS, C) { cpu.c = speed_up_and_ask_5e(script_object()); }

/* ---- small things ---- */

/* $B9AA07, after each step: when a cry of protest is asked for (KongFlags bit 0, taken away here) the script goes back to its kept place */
static void return_on_protest(u16 o)
{
    bool asked = KongFlags & 0x0001;
    KongFlags &= ~0x0001;
    if (asked) OBJ_ANIM_SCRIPT(o) = return_place(o);
}
NATIVE(0xB9AA07, return_on_protest, RTS, 0) { return_on_protest(script_object()); }

/* $B9AA15, after each step: looks where +52 goes, if that is not 0 */
static void look_along_52(u16 o) { if (OBJ_52(o) != 0) look_along(o, OBJ_52(o)); }
NATIVE(0xB9AA15, look_along_52, RTS, 0) { look_along_52(script_object()); }

/* $B9AA24, after each step of ducking: when the state is another one, the script goes back at once and this routine ends */
static void return_after_duck(u16 o)
{
    if (OBJ_STATE(o) == STATE_DUCK) return;
    OBJ_ANIM_SCRIPT(o) = return_place(o);
    OBJ_ANIM_ROUTINE(o) = 0;
    OBJ_ANIM_TIME(o) = 0;
}
NATIVE(0xB9AA24, return_after_duck, RTS, 0) { return_after_duck(script_object()); }

/* $B9AA3F: sound $1A of the level's kind, if the partner is there (GF_PARTNER) and, in a level, the object is in the picture. Never seen running. */
static void partner_sound(u16 o)
{
    if (!(GameFlags & GF_PARTNER)) return;
    if (ModeRoutine == 0x8076 && ((u16)(OBJ_X(o) - CameraX) >= 0x0100 || (u16)(OBJ_Y(o) - CameraY) >= 0x00F0)) return;
    level_sound(0x1A);
}
NATIVE(0xB9AA3F, partner_sound, RTS, 0) { partner_sound(script_object()); }

/* $B9AA84: the wanted speed is the roll's (KD_ROLL_SPEED), in the direction the Kong looks */
static void want_roll_speed(u16 o) { OBJ_XTARGET(o) = mirrored(o, KD_ROLL_SPEED(this_data())); }
NATIVE(0xB9AA84, want_roll_speed, RTS, 0) { want_roll_speed(script_object()); }

/* $B9AA94: a roll that has hit something (state $E) becomes a plain roll again; the answer is whether it was one. No script names it. */
static bool asks_roll_hit(u16 o)
{
    if (OBJ_STATE(o) != STATE_ROLL_HIT) return false;
    OBJ_STATE(o) = STATE_ROLL;
    return true;
}
NATIVE(0xB9AA94, asks_roll_hit, RTS, C) { cpu.c = asks_roll_hit(script_object()); }

/* $B9AAA4: the end of a roll. If a speed is wanted and Y is held, and was pressed for this very roll or at least 6 frames ago, the
 * Kong goes on walking or running (pressed again within the last 5 frames, it brakes). Else it brakes (state 5): the speed is halved, unless the ground is slippery, and nothing is wanted. */
static void end_roll(u16 o)
{
    if (OBJ_STATE(o) != STATE_ROLL_FAST && OBJ_XTARGET(o) != 0) {
        u16 d = this_data();
        if (KD_HELD(d) & BUTTON_Y) {
            if (KD_ROLL_START(d) == KD_Y_PRESSED(d) || (u16)(FrameCount - KD_Y_PRESSED(d)) >= 6) { show_moving(); return; }      /* the second way was never seen running */
        }
    }
    if (!(LevelFlags & 0x0060)) OBJ_XSPEED(o) = asr(OBJ_XSPEED(o), 1);
    OBJ_XTARGET(o) = 0;
    OBJ_STATE(o) = STATE_05;
    OBJ_ANIM_FLAGS(o) &= ~0x1000;
}
NATIVE(0xB9AAA4, end_roll, RTS, 0) { end_roll(script_object()); }

/* $B9AAEE, after each step: on the ground the script goes back to its kept place */
static void return_on_ground(u16 o) { if (asks_on_ground(o)) OBJ_ANIM_SCRIPT(o) = return_place(o); }
NATIVE(0xB9AAEE, return_on_ground, RTS, 0) { return_on_ground(script_object()); }

/* $B9ABC8: kongs' "landed on foot" ($B8813B); $B9ABCD: "landed with an animal" ($B8821D) */
static void landed_on_foot(u16 o) { ASSUME(has_block(CurObject)); cpu.x = o; original(0xB880BA, RTL); }      /* the Kongs' routine works on the object being run */
static void landed_riding(u16 o)  { ASSUME(has_block(CurObject)); cpu.x = o; original(0xB880BD, RTL); }
NATIVE(0xB9ABC8, landed_on_foot, RTS, 0) { landed_on_foot(script_object()); }
NATIVE(0xB9ABCD, landed_riding, RTS, 0) { landed_riding(script_object()); }
/* $B9ABC0: the first, if the object stands on the ground */
static void landed_if_standing(u16 o) { if (OBJ_CONTACT_WORD(o) & STANDS) landed_on_foot(o); }
NATIVE(0xB9ABC0, landed_if_standing, RTS, 0) { landed_if_standing(script_object()); }

/* $B9ABD2: the object being run has come down: "landed" if it stands on an object, the usual limit of falling, and on as the ground asks */
static void come_down(void)
{
    u16 o = run_object();
    if (OBJ_CONTACT_WORD(o) & ON_OBJECT) landed_on_foot(o);
    normal_fall_max();
    show_moving();
}
NATIVE(0xB9ABD2, come_down, RTS, 0) { come_down(); }

/* $B9AAFA, after each step of a roll: on the ground as come_down; in the air the roll lasts while Y is held, then the Kong falls */
static void roll_on(u16 o)
{
    if (OBJ_CONTACT_WORD(o) & STANDS) come_down();
    else if (!(KD_HELD(this_data()) & BUTTON_Y)) show_falling(o);
}
NATIVE(0xB9AAFA, roll_on, RTS, 0) { roll_on(script_object()); }

/* $B9AB12: while the picture is one of the five from $0CBC, the script goes on at $151C */
static void skip_from_pictures(u16 o, u16 s) { if ((u16)(OBJ_FRAME(o) - 0x0CBC) < 0x0019) move_script_to(o, 0x151C, s); }
NATIVE(0xB9AB12, skip_from_pictures, RTS, 0) { skip_from_pictures(script_object(), cpu.s); }

/* $B9AB24, after each step: as soon as ground or a wall is touched (now or before), the Kong lands */
static void land_at_touch(u16 o) { if (OBJ_CONTACT_WORD(o) & TOUCHES) show_landing(); }
NATIVE(0xB9AB24, land_at_touch, RTS, 0) { land_at_touch(script_object()); }

/* ---- jumping ---- */

/* $B9AB3F: the speed of a jump (kongs' $B8906D) and the state in the air that fits what is carried */
static void begin_jump(void)
{
    ASSUME(mount_known());                /* its type is the index into the Kong's numbers there: any other reads far outside them */
    apply_stomp_speed();
    u16 o = CurObject;
    if (Carried == 0) { OBJ_STATE(o) = STATE_AIR; GrabWait = 0; }
    else OBJ_STATE(o) = Carried == OtherKong ? STATE_TEAM_AIR : STATE_CARRY_AIR;
}
NATIVE(0xB9AB3F, begin_jump, RTS, 0) { begin_jump(); }

/* $B9AB62: the same on an animal, with its animation 5 */
static void begin_ride_jump(void)
{
    ASSUME(mount_known());
    apply_stomp_speed();
    OBJ_STATE(CurObject) = MountType == TYPE_SPIDER ? STATE_RIDE_68 : Carried == 0 ? STATE_RIDE_AIR : STATE_RIDE_CARRY_AIR;
    begin_animal_animation(5);
}
NATIVE(0xB9AB62, begin_ride_jump, RTS, 0) { begin_ride_jump(); }

/* $B9AB85: the object being run lets go: two pixels a frame upwards, the animation at double speed, state 7 */
static void begin_drop(void)
{
    u16 o = run_object();
    OBJ_YSPEED(o) = 0xFE00;
    OBJ_ANIM_SPEED(o) = 0x0200;
    OBJ_STATE(o) = STATE_AIR_2;
}
NATIVE(0xB9AB85, begin_drop, RTS, 0) { begin_drop(); }

/* $B9AB97, after each step: the animation runs at double speed once the object does not rise any more */
static void hurry_when_falling(u16 o) { if (!(OBJ_YSPEED(o) & 0x8000)) OBJ_ANIM_SPEED(o) = 0x0200; }
NATIVE(0xB9AB97, hurry_when_falling, RTS, 0) { hurry_when_falling(script_object()); }

/* $B9ABA2, after each step: near the ground the animation hurries: double speed less than 16 pixels above it, three times below it */
static void hurry_near_ground(u16 o)
{
    if (OBJ_GROUND_Y(o) & 0x8000) return;
    s16 above = OBJ_GROUND_Y(o) - OBJ_Y(o);
    if (above < 0) OBJ_ANIM_SPEED(o) = 0x0300;
    else if (above != 0 && above < 0x0010) OBJ_ANIM_SPEED(o) = 0x0200;
}
NATIVE(0xB9ABA2, hurry_near_ground, RTS, 0) { hurry_near_ground(script_object()); }

/* ---- ropes (probably: the states 9 and the animations $16-$1D) ---- */

/* $B9AC50: the speed with which a rope is left. From the state 9 (the end of a rope across): by the button, the rope's speed (the
 * faster one with KD_RUNS): half of it to the right, but the whole to the left (the original forgets to halve there; never seen
 * running), 0 without a direction. From any other state: what pushed the Kong (OBJ_XPUSH) is halved and taken off its speed. */
static void leave_rope_speed(u16 o)
{
    if (OBJ_STATE(o) != STATE_ROPE_ACROSS_END) {
        OBJ_XPUSH(o) = asr(OBJ_XPUSH(o), 1);
        OBJ_XSPEED(o) -= OBJ_XPUSH(o);
        return;
    }
    u16 which = KD_FLAGS(this_data()) & KD_RUNS ? KC_ROPE_SPEED_FAST : KC_ROPE_SPEED;
    u16 speed = 0;
    if (ActionHeld & LEFT_OR_RIGHT) speed = ActionHeld & RIGHT ? asr(constant(which), 1) : -constant(which);
    OBJ_XSPEED(o) = speed;
    OBJ_XPUSH(o) = 0;
}
NATIVE(0xB9AC50, leave_rope_speed, RTS, 0) { leave_rope_speed(script_object()); }

/* $B9ABE6: jumps off: that speed, the gravity of a rising jump, the jump itself; nothing is grabbed for 8 frames */
static void leap_off_rope(u16 o)
{
    leave_rope_speed(o);
    gravity_rising();
    begin_jump();
    GrabWait = 8;
}
NATIVE(0xB9ABE6, leap_off_rope, RTS, 0) { leap_off_rope(script_object()); }

/* $B9ABF7: lets go: nothing is grabbed for 16 frames */
static void drop_off_rope(u16 o)
{
    leave_rope_speed(o);
    begin_drop();
    GrabWait = 0x10;
}
NATIVE(0xB9ABF7, drop_off_rope, RTS, 0) { drop_off_rope(script_object()); }

/* $B9AC04, after each step of hanging still: animation $18 when a speed is wanted. Not for the Kong that follows. */
static void hang_or_move(u16 o) { if (o != OtherKong && OBJ_XTARGET(o) != 0) begin_kong_animation(0x18); }
NATIVE(0xB9AC04, hang_or_move, RTS, 0) { hang_or_move(script_object()); }

/* $B9AC15, after each step of moving along: the animation's speed is half of the Kong's own speed (without the rope's push), at least $100 */
static void rope_animation_speed(u16 o)
{
    if (o == OtherKong) return;
    u16 speed = magnitude(OBJ_XSPEED(o) - OBJ_XPUSH(o)) >> 1;
    OBJ_ANIM_SPEED(o) = speed < 0x0100 ? 0x0100 : speed;
}
NATIVE(0xB9AC15, rope_animation_speed, RTS, 0) { rope_animation_speed(script_object()); }

/* $B9AC31: animation $17 when nothing is wanted and the own speed is below half a pixel */
static void hang_when_stopped(u16 o)
{
    if (o != OtherKong && OBJ_XTARGET(o) == 0 && (u16)(OBJ_XSPEED(o) - OBJ_XPUSH(o) + 0x0080) < 0x0100) begin_kong_animation(0x17);
}
NATIVE(0xB9AC31, hang_when_stopped, RTS, 0) { hang_when_stopped(script_object()); }

/* $B9ACBD: animation $1D if a speed in x is wanted and the Kong looks that way already (it turns to the other side of the rope,
 * probably). Result: the object that the original has in X afterwards. */
static u16 turn_on_rope(u16 o)
{
    if (OBJ_XTARGET(o) == 0 || looks_against(o, OBJ_XTARGET(o))) return o;
    begin_kong_animation(0x1D);
    return object_left_in_x();
}
NATIVE(0xB9ACBD, turn_on_rope, RTS, X) { cpu.x = turn_on_rope(script_object()); }

/* $B9ACA9, after each step of hanging on a rope upwards: animation $1C when a speed in y is wanted; and the turn */
static void climb_or_turn(u16 o)
{
    if (o == OtherKong) return;
    if (OBJ_YTARGET(o) != 0) { begin_kong_animation(0x1C); o = object_left_in_x(); }
    turn_on_rope(o);
}
NATIVE(0xB9ACA9, climb_or_turn, RTS, 0) { climb_or_turn(script_object()); }

/* $B9ACD1, after each step of climbing: the turn, and the animation's speed is half the speed in y, at least $100. The Kong that
 * follows takes the active Kong's speed. */
static u16 climbing_speed(u16 of) { u16 speed = magnitude(OBJ_YSPEED(of)) >> 1; return speed < 0x0100 ? 0x0100 : speed; }
static void climb_on(u16 o)
{
    if (o == OtherKong) { OBJ_ANIM_SPEED(o) = climbing_speed(active_kong()); return; }
    o = turn_on_rope(o);
    OBJ_ANIM_SPEED(o) = climbing_speed(o);
}
NATIVE(0xB9ACD1, climb_on, RTS, 0) { climb_on(script_object()); }

/* $B9AD05: animation $1B when no speed in y is wanted and the speed is below a quarter of a pixel */
static void hang_when_not_climbing(u16 o)
{
    if (o != OtherKong && OBJ_YTARGET(o) == 0 && (u16)(OBJ_YSPEED(o) + 0x0040) < 0x0080) begin_kong_animation(0x1B);
}
NATIVE(0xB9AD05, hang_when_not_climbing, RTS, 0) { hang_when_not_climbing(script_object()); }

/* ---- carrying ---- */

/* $B9AD21, $B9AD28: the carried thing is drawn before or behind the Kong; $B9AD2F: bit 14 of CarryFlags */
static void carry_in_front(void) { CarryOrder = 1; }
NATIVE(0xB9AD21, carry_in_front, RTS, 0) { carry_in_front(); }
static void carry_behind(void) { CarryOrder = 0xFFFF; }
NATIVE(0xB9AD28, carry_behind, RTS, 0) { carry_behind(); }
static void set_carry_flag_14(void) { CarryFlags |= 0x4000; }
NATIVE(0xB9AD2F, set_carry_flag_14, RTS, 0) { set_carry_flag_14(); }

/* $B9AD36, $B9ADC7, after each step of standing with a thing: walks when a speed is wanted; without the thing the Kong lands */
static void carry_or_land(void) { if (Carried != 0) walk_when_wanted(); else show_landing(); }
NATIVE(0xB9AD36, carry_or_land, RTS, 0) { carry_or_land(); }
NATIVE(0xB9ADC7, carry_or_land_2, RTS, 0) { carry_or_land(); }

/* $B9AD41, after each step of walking with a thing: turns; else the animation's speed is twice the Kong's speed, from $C0 to $200.
 * Without the thing the Kong lands. */
static void carry_on(void)
{
    if (Carried == 0) { show_landing(); return; }
    if (show_turning()) return;
    u16 o = object_left_in_x();
    Tmp1A = magnitude(OBJ_XSPEED(o)) << 1;
    OBJ_ANIM_SPEED(o) = Tmp1A <= 0x00C0 ? 0x00C0 : Tmp1A > 0x0200 ? 0x0200 : Tmp1A;
}
NATIVE(0xB9AD41, carry_on, RTS, 0) { carry_on(); }

/* $B9ADAA, after each step: the animation slows down by $10 a step to $100; animation $29 when the Kong looks against the wanted speed.
 * Not for the Kong that follows. */
static void slow_and_turn(u16 o)
{
    if (o == OtherKong) return;
    u16 speed = OBJ_ANIM_SPEED(o) - 0x0010;
    OBJ_ANIM_SPEED(o) = speed < 0x0100 ? 0x0100 : speed;
    turn_with(o, 0x29);
}
NATIVE(0xB9ADAA, slow_and_turn, RTS, 0) { slow_and_turn(script_object()); }
