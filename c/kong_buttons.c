/* The Kongs, 7: what the buttons do. Each state names one of 38 sets ($B8CC29); a set has an action for each button or pair of buttons, held or not:
 * 16 tables of 38 addresses at $B8CD67. docs/kongs.md shows them. */
#include "kong.h"

bool team_up_refused(void);
bool file_upright_rope(bool goes_on);           /* c/kong_grab.c */
bool upright_rope_ahead(void);

static bool now(u16 button)  { return ActionNew & button; }
static bool held(u16 button) { return ActionHeld & button; }
enum { PAD_SIDES = PAD_LEFT | PAD_RIGHT, PAD_UPDOWN = PAD_UP | PAD_DOWN };
static u16 anim_flags(void) { return OBJ_ANIM_FLAGS(this_object()); }
enum { BUSY_NO_JUMP = 0x0001, BUSY_NO_ROLL = 0x0002, BUSY_NO_THROW = 0x0004, BUSY_NO_STROKE = 0x0008, BUSY_NO_CRY = 0x0010, BUSY_NO_CHARGE = 0x0020 };       /* bits of the animation's flags */
static u16 since(u16 frame) { return FrameCount - frame; }
static void stop(u16 k) { OBJ_XTARGET(k) = 0; OBJ_XSPEED(k) = 0; }
static void ride(u16 state, u16 animation) { set_state(this_object(), state); ride_animation(animation); }
static void state_and_animation(u16 state, u16 animation) { set_state(this_object(), state); kong_animation(animation); }
static void jump_gravity(void) { normal_fall_max(); gravity_rising(); }
static void state_changed(void) { GameFlags2 |= GF2_STATE_CHANGED; }
static bool steeper_than_all(u16 k) { return !((u16)((OBJ_GROUND(k) & 7) - SteepestSlope) & 0x8000); }

/* ---- left and right --------------------------------------------------------------------------------------------- */

/* $B8D4C2: speed on foot, with something in the hands, with an animal; faster while Y is held */
static u16 walk_speed(void)
{
    if (Carried != 0) return constant(Carried == OtherKong ? KC_TEAM_WALK : MountType != 0 ? KC_RIDE_WALK_CARRY : KC_WALK_CARRY);
    if (KD_FLAGS(this_data()) & KD_RUNS) return constant(MountType != 0 ? (u16)((MountType - 0xC0) << 1) : KC_RUN);
    return constant(MountType != 0 ? (u16)((MountType - 0xD0) << 1) : KC_WALK);
}
NATIVE(0xB8D4C2, walk_speed, RTS, A | X) { u16 x = cpu.x; cpu.a = walk_speed(); cpu.x = x; }

void walk_left(void)  { OBJ_XTARGET(this_object()) = -walk_speed(); }
void walk_right(void) { OBJ_XTARGET(this_object()) = walk_speed(); }
NATIVE(0xB8D3C2, walk_left, RTS, X)  { walk_left(); cpu.x = CurObject; }
NATIVE(0xB8D448, walk_right, RTS, X) { walk_right(); cpu.x = CurObject; }

static void no_side(void) { OBJ_XTARGET(this_object()) = 0; }
NATIVE(0xB8D5BE, no_side, RTS, 0) { no_side(); }

/* $B8D3CE, $B8D49D: turns a roll round, but not on the ground of the steepest slope */
static void turn_roll(u16 side)
{
    u16 k = this_object(), goal = OBJ_XTARGET(k);
    if (steeper_than_all(k) && (OBJ_CONTACT_WORD(k) & ON_GROUND)) return;
    face(k, side);
    if ((goal & 0x8000) != (side ? 0x8000 : 0)) OBJ_XTARGET(k) = -goal;
}
NATIVE(0xB8D3CE, roll_left, RTS, 0)  { turn_roll(ATTR_FLIP_X); }
NATIVE(0xB8D49D, roll_right, RTS, 0) { turn_roll(0); }
static void roll_left(void)  { turn_roll(ATTR_FLIP_X); }
static void roll_right(void) { turn_roll(0); }

/* $B8D3F3...: in the water, on its surface with the elephant */
static u16 by_running(int slow, int fast) { return constant(KD_FLAGS(this_data()) & KD_RUNS ? fast : slow); }
static void swim_left(void)     { OBJ_XTARGET(this_object()) = -by_running(KC_SWIM, KC_SWIM_FAST); }
static void swim_right(void)    { OBJ_XTARGET(this_object()) = by_running(KC_SWIM, KC_SWIM_FAST); }
static void surface_left(void)  { OBJ_XTARGET(this_object()) = -by_running(KC_SURFACE, KC_SURFACE_FAST); }
static void surface_right(void) { OBJ_XTARGET(this_object()) = by_running(KC_SURFACE, KC_SURFACE_FAST); }
NATIVE(0xB8D3F3, swim_left, RTS, 0)     { swim_left(); }
NATIVE(0xB8D450, swim_right, RTS, 0)    { swim_right(); }
NATIVE(0xB8D410, surface_left, RTS, 0)  { surface_left(); }
NATIVE(0xB8D469, surface_right, RTS, 0) { surface_right(); }

/* $B8D42D, $B8D482: the bird; $B8D435, $B8D48A: against its flight ends its dash */
static void fly_left(void)  { OBJ_XTARGET(this_object()) = -0x0200; }
static void fly_right(void) { OBJ_XTARGET(this_object()) = 0x0200; }
static void end_dash_left(void)  { if (!(OBJ_XSPEED(this_object()) & 0x8000)) ride(STATE_FLY, 0); }
static void end_dash_right(void) { if (OBJ_XSPEED(this_object()) & 0x8000) ride(STATE_FLY, 0); }
NATIVE(0xB8D42D, fly_left, RTS, 0)       { fly_left(); }
NATIVE(0xB8D482, fly_right, RTS, 0)      { fly_right(); }
NATIVE(0xB8D435, end_dash_left, RTS, 0)  { end_dash_left(); }
NATIVE(0xB8D48A, end_dash_right, RTS, 0) { end_dash_right(); }

/* $B8D544: on a level rope */
static u16 rope_speed(void) { return by_running(KC_ROPE_SPEED, KC_ROPE_SPEED_FAST); }
NATIVE(0xB8D544, rope_speed, RTS, A | X) { cpu.a = rope_speed(); cpu.x = CurObject; }
static void rope_left(void)  { OBJ_XTARGET(this_object()) = -rope_speed(); }
static void rope_right(void) { OBJ_XTARGET(this_object()) = rope_speed(); }
NATIVE(0xB8D512, rope_left, RTS, 0)  { rope_left(); }
NATIVE(0xB8D52D, rope_right, RTS, 0) { rope_right(); }
/* $B8D51E, $B8D535: at its end (OBJ_5C: -1 left, 1 right): back, or further when the button is pressed anew */
static bool at_low_end(void) { return OBJ_5C(this_object()) & 0x8000; }     /* left or upper end */
static void rope_end_left(void)  { if (now(PAD_LEFT) || !at_low_end()) rope_left(); }
static void rope_end_right(void) { if (now(PAD_RIGHT) || at_low_end()) rope_right(); }
NATIVE(0xB8D51E, rope_end_left, RTS, 0)  { rope_end_left(); }
NATIVE(0xB8D535, rope_end_right, RTS, 0) { rope_end_right(); }

/* $B8D55C, $B8D566: from an upright rope to a level one that begins 4 pixels beside it */
static void leave_upright_rope(u16 speed, u16 aside)
{
    u16 k = this_object();
    OBJ_XTARGET(k) = speed;
    if (!(LevelFlags2 & 0x0002) || OBJ_5E(k) != 0) return;
    u16 y = Tmp40 = OBJ_Y(k) - 0x28;
    Tmp3E = OBJ_X(k) + aside;
    Tmp3A = height_at(k, Tmp3E, y);
    if (!(TileBelow & 0x0800) || (u16)(Tmp40 - Tmp3A + 8) >= 0x10) return;
    if (!request(REQ_ROPE_ACROSS_FROM_UP)) return;
    RequestArg(1) = Tmp3A;
    RequestArg(0) = Tmp3E;
    OBJ_GROUND(k) = TileBelow;
}
static void upright_rope_left(void)  { leave_upright_rope(-0x0080, -4); }
static void upright_rope_right(void) { leave_upright_rope(0x0080, 4); }
NATIVE(0xB8D55C, upright_rope_left, RTS, 0)  { upright_rope_left(); }
NATIVE(0xB8D566, upright_rope_right, RTS, 0) { upright_rope_right(); }

/* $B8D5C3, $B8D5D1, $B8D5DF: while it skips over the water: faster forwards, slower with the button against it; half of it without Y */
static void skip_speed(int which)
{
    u16 k = this_object(), speed = constant(which);
    if (!held(PAD_Y)) speed >>= 1;
    OBJ_XTARGET(k) = mirrored(k, speed);
}
static void skip_left(void)    { skip_speed(looks_left(this_object()) ? KC_SKIP_FAST : KC_SKIP_SLOW); }
static void skip_right(void)   { skip_speed(looks_left(this_object()) ? KC_SKIP_SLOW : KC_SKIP_FAST); }
static void skip_no_side(void) { skip_speed(KC_SKIP); }
NATIVE(0xB8D5C3, skip_left, RTS, 0)    { skip_left(); }
NATIVE(0xB8D5D1, skip_right, RTS, 0)   { skip_right(); }
NATIVE(0xB8D5DF, skip_no_side, RTS, 0) { skip_no_side(); }

/* $B8D5FF, $B8D60E, $B8D619: after a shot out of a barrel: the pad's speed is added to the shot's */
static void shot_left(void)    { u16 k = this_object(); OBJ_XTARGET(k) = OBJ_60(k) - walk_speed(); }
static void shot_right(void)   { u16 k = this_object(); OBJ_XTARGET(k) = OBJ_60(k) + walk_speed(); }
static void shot_no_side(void) { u16 k = this_object(); OBJ_XTARGET(k) = OBJ_60(k); }
NATIVE(0xB8D5FF, shot_left, RTS, 0)    { shot_left(); }
NATIVE(0xB8D60E, shot_right, RTS, 0)   { shot_right(); }
NATIVE(0xB8D619, shot_no_side, RTS, 0) { shot_no_side(); }

/* $B8DEA7: the swordfish, faster without a load */
static u16 dive_speed(void) { return constant(KC_DIVE_XSPEED + (Carried != 0 || Mount != 0 ? KC_DIVE_RIDER : 0) + (KD_FLAGS(this_data()) & KD_RUNS ? 8 : 0)); }
NATIVE(0xB8DEA7, dive_speed, RTS, A) { cpu.a = dive_speed(); }
static void dive_left(void)  { OBJ_XTARGET(this_object()) = -dive_speed(); }
static void dive_right(void) { OBJ_XTARGET(this_object()) = dive_speed(); }
NATIVE(0xB8DE93, dive_left, RTS, 0)  { dive_left(); }
NATIVE(0xB8DE9F, dive_right, RTS, 0) { dive_right(); }

/* ---- up and down ----------------------------------------------------------------------------------------------------- */

/* $B8D376: moves the picture ahead of a climbing Kong (probably): step by step between $D800 and 0. The original asks the sign that the caller's lda has left. */
static void push_picture(u16 step, bool negative)
{
    u16 push = PushY + step;
    if (negative) { if (push < 0xD800) push = 0xD800; }
    else if (!(push & 0x8000)) push = 0;
    PushY = push;
}
NATIVE(0xB8D376, push_picture, RTS, 0) { push_picture(cpu.a, cpu.n); }

static void climb_up(void)   { OBJ_YTARGET(this_object()) = by_running(KC_ROPE_UP, KC_ROPE_UP_FAST); push_picture(0x0080, false); }
static void climb_down(void) { OBJ_YTARGET(this_object()) = by_running(KC_ROPE_DOWN, KC_ROPE_DOWN_FAST); push_picture(-0x0080, true); }
NATIVE(0xB8D30C, climb_up, RTS, 0)   { climb_up(); }
NATIVE(0xB8D359, climb_down, RTS, 0) { climb_down(); }
/* $B8D329, $B8D395: at an end */
static void rope_end_up(void)   { if (now(PAD_UP) || !at_low_end()) climb_up(); }
static void rope_end_down(void) { if (at_low_end() || now(PAD_DOWN)) climb_down(); }
NATIVE(0xB8D329, rope_end_up, RTS, 0)   { rope_end_up(); }
NATIVE(0xB8D395, rope_end_down, RTS, 0) { rope_end_down(); }
/* $B8D628, $B8D63E, $B8D659: neither: B climbs, too */
static void climb_stop(void)        { if (held(PAD_B)) climb_up(); else { OBJ_YTARGET(this_object()) = 0; push_picture(0x0080, false); } }
static void rope_end_stop(void)     { if (now(PAD_B)) climb_up(); else OBJ_YTARGET(this_object()) = 0; }
static void fly_level(void)         { OBJ_YTARGET(this_object()) = 0; }
NATIVE(0xB8D628, climb_stop, RTS, 0)    { climb_stop(); }
NATIVE(0xB8D63E, rope_end_stop, RTS, 0) { rope_end_stop(); }
NATIVE(0xB8D659, fly_level, RTS, 0)     { fly_level(); }

/* $B8D2EF: Up on foot or on a level rope: climbs an upright one. The request's number is changed afterwards, so that it counts as "from a level rope". */
static void up_to_rope(void)
{
    if (!(LevelFlags2 & 0x0001) || OBJ_5E(this_object()) != 0) return;
    if (file_upright_rope(upright_rope_ahead())) Request = REQ_ROPE_UP_FROM_ACROSS;
}
NATIVE(0xB8D2EF, up_to_rope, RTS, 0) { up_to_rope(); }

static void fly_up(void)   { OBJ_YTARGET(this_object()) = -0x0300; }
static void fly_down(void) { OBJ_YTARGET(this_object()) = 0x0300; }
NATIVE(0xB8D338, fly_up, RTS, 0)   { fly_up(); }
NATIVE(0xB8D3BA, fly_down, RTS, 0) { fly_down(); }

/* $B8D340, $B8D620: ducks, stands up */
static void duck(void)
{
    u16 k = this_object();
    if (!(OBJ_CONTACT_WORD(k) & 0x1001)) return;
    OBJ_XTARGET(k) = 0;
    state_and_animation(STATE_DUCK, 0x07);
}
static void stand_up(void) { set_state(this_object(), STATE_WALK); }
NATIVE(0xB8D340, duck, RTS, 0)     { duck(); }
NATIVE(0xB8D620, stand_up, RTS, 0) { stand_up(); }

/* $B8D3A4, $B8D3AF: Down in the water, in a skip or jump: sinks, falls faster */
static void sink_faster(void) { KD_FALL_MAX(this_data()) = constant(KC_SWIM_DOWN_MAX); }
static void fall_faster(void) { KD_GRAVITY(this_data()) = constant(KC_DOWN_GRAVITY); }
NATIVE(0xB8D3A4, sink_faster, RTS, 0) { sink_faster(); }
NATIVE(0xB8D3AF, fall_faster, RTS, 0) { fall_faster(); }
/* $B8DEC6, $B8DECF: the swordfish: only Down lets it sink fast */
static void dive_float(void) { sinking_fall_max(); gravity_rising(); }
static void dive_down(void)  { normal_fall_max(); gravity_falling(); }
NATIVE(0xB8DEC6, dive_float, RTS, 0) { dive_float(); }
NATIVE(0xB8DECF, dive_down, RTS, 0)  { dive_down(); }

/* ---- B: jumps ------------------------------------------------------------------------------------------------------------- */

static void b_pressed(void) { KD_B_PRESSED(this_data()) = FrameCount; }
/* B pressed now or less than 16 frames ago. */
static bool wants_jump(void)
{
    if (now(PAD_B)) { b_pressed(); return true; }
    return (u16)(since(KD_B_PRESSED(this_data())) - 0x10) & 0x8000;
}

/* $B8D75D: turns the thing in the hands to the other side of the Kong while it jumps (probably) */
static void turn_carried(void)
{
    CarryFlags |= 0x4000;
    if (MountType == 0) { CarryOrder = KongInFront == 0 ? 1 : -1; return; }
    CarryOrder = 1;
    face(other_object(Carried), OBJ_ATTR(this_object()) ^ ATTR_FLIP_X);
}
NATIVE(0xB8D75D, turn_carried, RTS, X) { x_is_this(); u16 x = cpu.x; turn_carried(); cpu.x = x; }

static void jump(void)
{
    u16 k = this_object(), d = this_data();
    if (!wants_jump() || (OBJ_ANIM_FLAGS(k) & BUSY_NO_JUMP)) return;
    if (!(OBJ_CONTACT_WORD(k) & ON_OBJECT) && steeper_than_all(k)) return;
    if (Carried != 0 && Carried != OtherKong) {
        if ((CarryFlags & 0xBFFF) < 0x000F) { KD_B_PRESSED(d)++; return; }      /* not up in the hands yet: the wish is kept */
        turn_carried();
    }
    bool skips = Carried == 0 && MountType == 0 && !(WaterY & 0x8000) && (u16)(WaterY - 0x18) < OBJ_Y(k) && OBJ_TYPE(k) == TYPE_KONG_2 && (OBJ_ANIM_FLAGS(k) & 0x1000);
    gravity_rising();
    normal_fall_max();
    KD_JUMP_START(d) = FrameCount;
    if (skips) {                                /* Kong 2 rolls and is over water */
        set_state(k, STATE_SKIP_WATER);
        OBJ_5C(k) = 0;
        kong_animation(0x0F);
    } else if (MountType != 0) {
        if (OBJ_STATE(k) == STATE_RIDE_CHARGE) { ride_animation(4); ActionNew |= PadHeld & PAD_R; }
        else if (OBJ_STATE(k) == STATE_6C) start_animation(0x0058);
        else ride_animation(4);
    } else kong_animation(Carried == 0 ? 0x08 : Carried == OtherKong ? 0x2F : 0x24);
}
NATIVE(0xB8D65E, jump, RTS, 0) { jump(); }

/* $B8D795: in the air: only remembered */
static void remember_jump(void) { if (now(PAD_B)) b_pressed(); }
NATIVE(0xB8D795, remember_jump, RTS, 0) { remember_jump(); }

static void let_go_of_rope(void) { end_camera_lock(); GameFlags &= ~GF_ROPE; }

/* $B8D7A5: off a level rope; with Down it only lets go */
static void jump_off_rope(void)
{
    if (!now(PAD_B)) return;
    kong_animation(held(PAD_DOWN) ? 0x1A : 0x19);
    let_go_of_rope();
    jump_gravity();
    state_changed();
}
NATIVE(0xB8D7A5, jump_off_rope, RTS, 0) { jump_off_rope(); }

/* $B8D82F, $B8D83E: off an upright rope to a side */
static void jump_aside(u16 speed)
{
    u16 k = this_object();
    OBJ_XSPEED(k) = OBJ_XTARGET(k) = speed;
    GrabWait = 8;
    state_and_animation(STATE_ROPE_ACROSS, 0x1E);
    let_go_of_rope();
    jump_gravity();
    state_changed();
}
static u16 aside(void) { return (ActionHeld & PAD_SIDES) == PAD_RIGHT ? 0x0280 : -0x0280; }
static void jump_off_upright_rope(void) { if (now(PAD_B) && held(PAD_SIDES)) jump_aside(aside()); }
NATIVE(0xB8D7DB, jump_off_upright_rope, RTS, 0) { jump_off_upright_rope(); }
/* $B8D7EC: at its end; also upwards at the upper one, and down at the lower one */
static void jump_off_rope_end(void)
{
    if (!now(PAD_B)) return;
    if (held(PAD_SIDES)) { jump_aside(aside()); return; }
    u16 way = ActionHeld & PAD_UPDOWN;
    if (way == 0) return;
    if (way != PAD_DOWN) { if (at_low_end()) jump_aside(0); return; }
    if (at_low_end()) return;
    stop(this_object());
    GrabWait = 8;
    let_go_of_rope();
    fall_off();
}
NATIVE(0xB8D7EC, jump_off_rope_end, RTS, 0) { jump_off_rope_end(); }

/* $B8D86E: a stroke under water; on the surface it jumps out */
static void swim_stroke(void)
{
    if (!now(PAD_B)) return;
    u16 k = this_object();
    if (water_zone() == WATER_UNDER) {
        sound_effect(0x076C);
        OBJ_YSPEED(k) = constant(!held(PAD_UPDOWN) ? KC_STROKE : held(PAD_UP) ? KC_STROKE_UP : KC_STROKE_DOWN);
        OBJ_ANIM_SPEED(k) = 0x0200;
        return;
    }
    state_and_animation(STATE_AIR, 0x0E);
    apply_stomp_speed();
    OBJ_YSPEED(k) += 0x0100;
    jump_gravity();
    state_changed();
}
NATIVE(0xB8D86E, swim_stroke, RTS, 0) { swim_stroke(); }

/* $B8D8D7: skips over the water once more: B pressed just above it */
static void skip_again(void)
{
    u16 k = this_object();
    if (!wants_jump() || OBJ_5C(k) >= 3 || (OBJ_YSPEED(k) & 0x8000) || (u16)(WaterY - 0x10) >= OBJ_Y(k)) return;
    OBJ_5C(k)++;
}
NATIVE(0xB8D8D7, skip_again, RTS, 0) { skip_again(); }

/* $B8D910: the elephant jumps out of the water */
static void jump_out_of_water(void)
{
    u16 k = this_object();
    if (!now(PAD_B) || (OBJ_ANIM_FLAGS(k) & BUSY_NO_JUMP) || OBJ_62(k) == 0 || (u16)(WaterY + 0x24) < OBJ_Y(k)) return;
    OBJ_COLLIDES(k) |= 0x0004;
    ride(STATE_RIDE_AIR, 5);
    OBJ_YSPEED(k) = constant(KC_RIDE_LEAP);
    jump_gravity();
    state_changed();
}
NATIVE(0xB8D910, jump_out_of_water, RTS, 0) { jump_out_of_water(); }

/* $B8D95A: B or Y: the bird strikes, or turns over when it is striking */
static void fly_strike(void)
{
    if (!now(PAD_B | PAD_Y)) return;
    ActionNew &= ~(PAD_B | PAD_Y);
    strike_from_flight();
}
NATIVE(0xB8D95A, fly_strike, RTS, 0) { fly_strike(); }

/* $B8DED8: a stroke of the swordfish. The carry that is added to its animation's speed comes from the comparison in dive_float()/dive_down() before it. */
static void fish_stroke(bool carry)
{
    if (!now(PAD_B)) return;
    u16 k = this_object();
    bool up = held(PAD_UP);
    if (up) carry = false;
    Tmp1A = up ? 0x0100 : 0;
    OBJ_YSPEED(k) = constant(KC_DIVE_STROKE + rider_column() + (up ? 8 : 0));
    if (!(OBJ_ANIM_FLAGS(k) & BUSY_NO_STROKE)) OBJ_ANIM_SPEED(k) = (DeepWater == 0 ? 0x0340 : 0x0200) + Tmp1A + carry;
    sound_effect(0x0727);
}
static void dive_stroke(void)
{
    ASSUME(MountType == TYPE_SWORDFISH);                 /* the states 63-66 are the swordfish's; without it nothing is compared and the carry is some older one */
    fish_stroke(true);
}
NATIVE(0xB8DED8, dive_stroke, RTS, 0) { fish_stroke(cpu.c); }

/* $B8D96C, $B8D971: B is not held: falls faster than while it rises with B */
static void short_jump(void) { gravity_falling(); }
static void short_jump_or_down(void) { if (PadHeld & PAD_DOWN) fall_faster(); else short_jump(); }
NATIVE(0xB8D96C, short_jump, RTS, 0)         { short_jump(); }
NATIVE(0xB8D971, short_jump_or_down, RTS, 0) { short_jump_or_down(); }

/* ---- Y: runs, rolls, picks up, throws ------------------------------------------------------------------------------------------- */

static void set_runs(bool runs) { u16 d = this_data(); KD_FLAGS(d) = runs ? KD_FLAGS(d) | KD_RUNS : KD_FLAGS(d) & ~KD_RUNS; }
/* $B8DA4F: runs while a side is held, too */
static void run(void) { set_runs(KD_HELD(this_data()) & PAD_SIDES); }
NATIVE(0xB8DA4F, run, RTS, 0)     { run(); }
NATIVE(0xB8DA33, run_too, RTS, 0) { run(); }
/* $B8DC59: the same on an upright rope */
static void climb_fast(void) { set_runs(KD_HELD(this_data()) & PAD_UPDOWN); }
NATIVE(0xB8DC59, climb_fast, RTS, 0) { climb_fast(); }
/* $B8DC77: Y is let go */
static void run_no_more(void) { set_runs(false); SuckTarget = 0; SuckTime = 0; }
NATIVE(0xB8DC77, run_no_more, RTS, 0) { run_no_more(); }

/* $B8DABF: takes `thing` up; most buttons do nothing more in this frame */
static void take(u16 thing)
{
    u16 k = this_object();
    Carried = thing;
    CarryFlags = 0;
    OBJ_MESSAGE(thing) = 1;
    OBJ_SENDER(thing) = k;
    CarriedCollides = OBJ_COLLIDES(thing);
    OBJ_COLLIDES(thing) = (CarriedCollides & 0xFFFA) | 0x0020;
    CarriedOrder = OBJ_ORDER(thing);
    CarryX = mirrored(k, OBJ_X(thing) - OBJ_X(k));
    CarryY = OBJ_Y(thing) - OBJ_Y(k);
    CarryOrder = -1;
    ActionHeld &= PAD_SIDES | PAD_START;
}
NATIVE(0xB8DABF, take, RTS, X | C) { y_is_object(); take(cpu.y); cpu.c = true; cpu.x = CurObject; }

static bool on_ground(u16 o) { return OBJ_CONTACT_WORD(o) & STANDS; }
/* $B8DA99: something to pick up in the box `kind`, that stands on the ground, as the Kong does */
static bool pick_up(u16 kind)
{
    if (!(OBJ_CONTACT_WORD(this_object()) & ON_GROUND)) return false;
    /* through the registers: when nothing is found X stays as the search leaves it ($B8DA99 names X, its callers read it when something was found) */
    call_with(0xBCE43C, kind);                  /* load_box() */
    call_with(0xBCE75E, 0x0001);                /* search_box() */
    for (; cpu.c; original(0xBCE779, RTL))      /* search_on() */
        if (on_ground(other_object(OtherObject))) { take(OtherObject); return true; }
    return false;
}
NATIVE(0xB8DA99, pick_up, RTS, X | C) { cpu.c = pick_up(cpu.y); if (cpu.c || !(OBJ_CONTACT_WORD(CurObject) & ON_GROUND)) cpu.x = CurObject; }

static bool pick_up_on_foot(void) { if (!pick_up(0x01)) return false; state_and_animation(STATE_CARRY, 0x10); return true; }
static bool pick_up_riding(void)  { if (!pick_up(0x0E)) return false; ride(STATE_RIDE_CARRY, 0x10); return true; }
NATIVE(0xB8DA6D, pick_up_on_foot, RTS, C) { cpu.c = pick_up_on_foot(); }
NATIVE(0xB8DA83, pick_up_riding, RTS, C)  { cpu.c = pick_up_riding(); }

/* $B8DB0F: the swordfish takes something in its mouth that is at most 8 pixels higher than its own box ends */
static bool pick_up_in_water(void)
{
    load_box(0x0F);
    for (bool found = search_box(0x0001); found; found = search_on()) {
        if (!on_ground(other_object(OtherObject)) || (u16)(W16(0x00D6) - BoxTop) >= 8) continue;
        take(OtherObject);
        set_state(this_object(), STATE_DIVE_PICK);
        OBJ_MOVEMENT(this_object()) = 0;
        ride_animation(5);
        GlideStep = 0;
        GlideSteps = 0x0F;
        return true;
    }
    return false;
}
NATIVE(0xB8DB0F, pick_up_in_water, RTS, 0) { pick_up_in_water(); }

/* $B8E271: starts a roll. Faster (state 4) when Y was held for 32 frames or more, let go and pressed again within 20 frames, and a side is held. */
static void start_roll(void)
{
    u16 d = this_data(), k = this_object(), state = STATE_ROLL;
    int speed = KC_ROLL_FROM_STANDING;
    if (held(PAD_SIDES)) {
        u16 ago = since(KD_Y_RELEASED(d));
        speed = KC_ROLL;
        if (!(ago & 0x8000) && ((u16)(ago - 0x14) & 0x8000) && (u16)(KD_Y_RELEASED(d) - KD_Y_PRESSED2(d)) >= 0x20) { speed = KC_ROLL_FAST; state = STATE_ROLL_FAST; }
    }
    set_state(k, state);
    KD_ROLL_SPEED(d) = constant(speed);
    KD_ROLL_TIME(d) = 0;
}
NATIVE(0xB8E271, start_roll, RTL, 0) { start_roll(); }

/* $B8D9A0: on the ground: picks up, else rolls: pressed now or less than 12 frames ago */
static void pick_up_or_roll(void)
{
    run();
    if (pick_up_on_foot()) return;
    u16 k = this_object(), d = this_data();
    if ((OBJ_ANIM_FLAGS(k) & BUSY_NO_ROLL) || ((u16)(OBJ_Y(k) - OBJ_GROUND_Y(k)) & 0x8000)) return;
    if (!now(PAD_Y) && !((u16)(since(KD_Y_PRESSED(d)) - 0x0C) & 0x8000)) return;
    start_roll();
    KD_ROLL_START(d) = KD_Y_PRESSED(d);
    OBJ_YSPEED(k) = 1;
    kong_animation(0x05);
}
NATIVE(0xB8D9A0, pick_up_or_roll, RTS, 0) { pick_up_or_roll(); }

/* $B8D9E9: in the air: Kong 1 spins her hair and falls slowly, at least 24 pixels above the ground, in the 16 frames after Y was pressed.
 * Again and again: each press sets the speed anew when that animation is over. */
static void hair_spin(void)
{
    run();
    u16 k = this_object(), d = this_data();
    if (d != KONG_1_DATA || OBJ_STATE(k) != STATE_AIR || (OBJ_YSPEED(k) & 0x8000)) return;
    u16 above = OBJ_GROUND_Y(k) - OBJ_Y(k);
    if ((!(above & 0x8000) && above < 0x18) || since(KD_Y_PRESSED(d)) >= 0x10 || OBJ_ANIMATION(k) == 0x000A) return;
    start_animation(0x000A);
    OBJ_YSPEED(k) = constant(KC_SPIN_VY);
    KD_FALL_MAX(d) = constant(KC_SPIN_FALL_MAX);
}
NATIVE(0xB8D9E9, hair_spin, RTS, 0) { hair_spin(); }

/* $B8DA37: throws the partner */
static void throw_partner(void) { if (now(PAD_Y)) state_and_animation(STATE_TEAM_THROW, 0x32); }
NATIVE(0xB8DA37, throw_partner, RTS, 0) { throw_partner(); }

/* $B8DC89: Y let go: throws what is in the hands; with Down puts it down; $B8DCBB with an animal */
static bool puts_down(u16 k) { return held(PAD_DOWN) && (OBJ_CONTACT_WORD(k) & ON_GROUND); }
static void throw_thing(void)
{
    u16 k = this_object();
    if (OBJ_ANIM_FLAGS(k) & BUSY_NO_THROW) return;
    if (puts_down(k)) state_and_animation(STATE_SET_DOWN, 0x14); else state_and_animation(STATE_THROW, 0x15);
}
static void throw_thing_riding(void)
{
    u16 k = this_object();
    if (OBJ_ANIM_FLAGS(k) & BUSY_NO_THROW) return;
    if (puts_down(k)) ride(STATE_RIDE_DUCK, 0x11); else ride(STATE_RIDE_THROW, 0x12);
}
NATIVE(0xB8DC89, throw_thing, RTS, 0)        { throw_thing(); }
NATIVE(0xB8DCBB, throw_thing_riding, RTS, 0) { throw_thing_riding(); }

/* $B8DF5E: the swordfish lets go of it */
static void drop_in_water(void)
{
    u16 k = this_object();
    if (OBJ_ANIM_FLAGS(k) & BUSY_NO_THROW) return;
    ride(STATE_DIVE_TURN, held(PAD_DOWN) && OBJ_GROUND_BELOW(k) < 0x38 ? 7 : 0x0B);
}
NATIVE(0xB8DF5E, drop_in_water, RTS, 0) { drop_in_water(); }

/* $B8DB56: the elephant, standing still with Y held for 30 frames: finds the nearest thing in front of it to draw near -> SuckTarget */
static bool find_to_suck(void)
{
    u16 k = this_object();
    SuckTarget = 0;                             /* the original clears it at the end of each way out */
    if (OBJ_XTARGET(k) != 0) { SuckTime = 1; return false; }
    if (SuckTime < 0x1E) { SuckTime++; return false; }
    if (!(OBJ_CONTACT_WORD(k) & ON_GROUND)) { SuckTime = 1; return false; }
    Tmp1A = 0;
    load_box(0x0D);
    bool found = search_box(0xC000);
    if (!found) return false;
    for (; found; found = search_on()) {
        u16 x = OBJ_X(other_object(OtherObject));
        if (Tmp1A == 0 || (looks_left(k) ? x >= Tmp1C : x < Tmp1C)) { Tmp1A = OtherObject; Tmp1C = x; }
    }
    if (!(OBJ_COLLIDES(Tmp1A) & 0x8000)) return false;
    SuckTarget = Tmp1A;
    return true;
}
NATIVE(0xB8DB56, find_to_suck, RTS, X | C) { cpu.c = find_to_suck(); cpu.x = CurObject; }

/* $B8DBD8: in some levels: is the ground free as far as the thing? It asks the map every 32 pixels. False: a wall is between them. */
static bool way_to_target(u16 k)
{
    u16 target = other_object(SuckTarget), way = OBJ_X(target) - OBJ_X(k);
    bool right = OBJ_X(target) >= OBJ_X(k);
    if (!right) way = -way;
    Tmp3E = (u16)(way + 0x1F) >> 5;
    Tmp40 = right ? 0x20 : -0x20;
    Tmp2E = OBJ_X(k) - 0x0100;
    Tmp30 = OBJ_Y(k) - 0x14;
    Tmp32 = OBJ_GROUND_Y(k);
    W16(0x0034) = Tmp32 - 0x2C;
    for (;;) {
        u16 x;
        if ((--Tmp3E) & 0x8000) return true;
        if (Tmp3E == 0) x = OBJ_X(target) - 0x0100; else x = Tmp2E += Tmp40;
        u16 height = map_height(k, x + 0x0100, Tmp30);
        if (height & 0x8000) return true;
        u16 y = 0x6300 - height;
        if (y < W16(0x0034)) return false;
        u16 before = Tmp32;
        Tmp32 = y;
        if (before < y) return true;            /* it goes down there */
        if ((u16)(before - y) >= 0x20) return false;
    }
}
/* $B8DBBC */
static void start_sucking(void)
{
    if (anim_flags() & 0x0010) return;
    if ((LevelFlags & 0x0100) && !way_to_target(this_object())) return;
    ride(STATE_RIDE_SUCK, 0x0C);
}
NATIVE(0xB8DBBC, start_sucking, RTS, 0) { x_is_this(); start_sucking(); }

/* $B8D97C: Y with an animal; only the elephant picks up and sucks */
static void ride_y(void)
{
    ASSUME(mount_known() && MountType != 0);    /* the original jumps through a table by (MountType - $0234) >> 1 */
    run();
    if (MountType != TYPE_ELEPHANT) return;
    if (!pick_up_riding() && find_to_suck()) start_sucking();
}
NATIVE(0xB8D97C, ride_y, RTS, 0) { ride_y(); }

/* $B8C663: draws it: 2 pixels a frame more towards the elephant */
void suck(void)
{
    u16 thing = other_object(SuckTarget);
    if (thing != 0) OBJ_XPUSH(thing) += OBJ_X(this_object()) < OBJ_X(thing) ? -0x0200 : 0x0200;
}
NATIVE(0xB8C663, suck, RTS, 0) { suck(); }

/* $B8DF20: the swordfish: takes up in the levels with 0010, else thrusts */
static void dive_y(void)
{
    run();
    if (LevelFlags2 & 0x0010) { if (Carried == 0) pick_up_in_water(); return; }
    if (!now(PAD_Y) || Carried != 0) return;
    if (KD_ANIMATION(this_data()) == 0x0069) KongFlags |= 0x0001; else ride_animation(4);
}
NATIVE(0xB8DF20, dive_y, RTS, 0) { dive_y(); }

static void aim_up_or_down(u16 shot, u16 up, u16 down) { if (held(PAD_UPDOWN)) OBJ_62(shot) = held(PAD_UP) ? up : down; }

/* $B8DF90: the spider shoots: every 16 frames, 3 at once */
static void shoot(void)
{
    run();
    if (!now(PAD_Y)) return;
    Tmp1A = since(ShotTime);
    if (Tmp1A < 0x10) return;
    ShotTime = FrameCount;
    if (ShotsOut >= 3 || !make_object(0x006A)) return;
    ShotsOut++;
    put_beside_kong(NewObject);
    u16 shot = other_object(NewObject);
    OBJ_XSPEED(shot) = looks_left(this_object()) ? -0x0400 : 0x0400;
    aim_up_or_down(shot, -0x12, 0x12);
    sound_effect(0x0722);
}
NATIVE(0xB8DF90, shoot, RTS, 0) { shoot(); }

/* $B8E080: how many webs are out -> $1A, the oldest that does not end yet -> $1E, its age -> $1C */
static u16 count_webs(void)
{
    Tmp1A = 0; Tmp1C = 0; Tmp1E = 0;
    for (u16 o = OBJECTS_FIRST; o < OBJECTS_END; o += OBJECT_SIZE) {
        if (OBJ_TYPE(o) != TYPE_WEB) continue;
        Tmp1A++;
        if (OBJ_5E(o) != 0 || ((u16)(OBJ_5C(o) - Tmp1C) & 0x8000)) continue;
        Tmp1C = OBJ_5C(o);
        Tmp1E = o;
    }
    return Tmp1A;
}
NATIVE(0xB8E080, count_webs, RTS, A) { cpu.a = count_webs(); }

/* $B8DFF5: A, L or R: the spider makes a web to stand on: every 12 frames; with two out the older one goes */
static void make_web(void)
{
    if (!now(PAD_A | PAD_L | PAD_R)) return;
    ActionNew &= ~(PAD_A | PAD_L | PAD_R);
    stop(this_object());
    bool still_closed = KongFlags & 0x0002;
    KongFlags &= ~0x0002;
    if (still_closed || (KongFlags & 0x0004) || since(WebTime) < 0x0C) return;
    WebTime = FrameCount;
    if (count_webs() >= 2) W16(Tmp1E + 0x5E) = 1;
    if (!make_object(0x006C)) return;
    put_beside_kong(NewObject);
    KongFlags |= 0x0002;
    start_new_animation(0x0122);
    u16 web = other_object(NewObject);
    OBJ_XSPEED(web) = looks_left(this_object()) ? -0x0200 : 0x0200;
    aim_up_or_down(web, -0x0E, 0x0E);
    sound_effect(0x0723);
}
NATIVE(0xB8DFF5, make_web, RTS, 0) { make_web(); }

/* ---- A, X, L, R ----------------------------------------------------------------------------------------------------------------------- */

/* $B8DD20 */
bool team_up_refused(void) { return !partner_there() || Carried != 0; }
NATIVE(0xB8DD20, team_up_refused, RTS, C) { cpu.c = team_up_refused(); }

/* $B8DCED: A: takes the partner on the shoulders, or lets it down */
static void team_button(void)
{
    if (!now(PAD_A)) return;
    if (Carried == 0) { if (OBJ_STATE(other_kong()) == STATE_FOLLOW && !team_up_refused()) request(REQ_TEAM_UP); }
    else if (Carried == OtherKong) request(REQ_PUT_DOWN);
}
NATIVE(0xB8DCED, team_button, RTS, 0) { team_button(); }

/* $B8DD31: the bird turns round in the air (probably) */
static void fly_turn(void)
{
    if (!now(PAD_A)) return;
    u16 k = this_object();
    stop(k);
    OBJ_YTARGET(k) = 0;
    OBJ_YSPEED(k) = 0;
    ride(STATE_FLY_TURN, 5);
}
NATIVE(0xB8DD31, fly_turn, RTS, 0) { fly_turn(); }

/* $B8DDB1: the elephant charges; in the air or in deep water it stamps down */
static void charge(void)
{
    u16 k = this_object();
    if (OBJ_ANIM_FLAGS(k) & BUSY_NO_CHARGE) { KongFlags |= 0x0001; return; }
    if (OBJ_CONTACT_WORD(k) & ON_GROUND) {
        if (KD_ANIMATION(this_data()) == 0x0046) apply_stomp_speed();
        else if (OBJ_Y(k) < WaterY) { ride(STATE_RIDE_CHARGE, 0x0E); return; }
    }
    PushX = 0;
    PushY = 0;
    ride(STATE_RIDE_BUTTONS_OFF, 0x0F);
}
/* $B8DE05: cries */
static void cry(void)
{
    u16 k = this_object();
    if (OBJ_ANIM_FLAGS(k) & BUSY_NO_CRY) return;
    stop(k);
    ride(STATE_RIDE_CRY, 0x0D);
}
static void held_in_a(void) { ASSUME(cpu.a == ActionHeld); }          /* read_buttons() has just loaded it */
static void ride_a(void)     { if (!held(PAD_R) && MountType == TYPE_ELEPHANT && now(PAD_A) && !held(PAD_DOWN)) charge(); }
static void ride_r(void)     { if (!held(PAD_A) && MountType == TYPE_ELEPHANT && now(PAD_R)) charge(); }
static void ride_air_a(void) { if (!held(PAD_R) && now(PAD_A)) { if (on_ground(this_object()) && held(PAD_DOWN)) cry(); else charge(); } }
static void ride_air_r(void) { if (!held(PAD_A) && now(PAD_R)) charge(); }
static void ride_l(void)     { if (now(PAD_L)) cry(); }
NATIVE(0xB8DD50, ride_a, RTS, 0)     { held_in_a(); ride_a(); }
NATIVE(0xB8DD6D, ride_r, RTS, 0)     { held_in_a(); ride_r(); }
NATIVE(0xB8DD82, ride_air_a, RTS, 0) { held_in_a(); ride_air_a(); }
NATIVE(0xB8DDA3, ride_air_r, RTS, 0) { held_in_a(); ride_air_r(); }
NATIVE(0xB8DDFC, ride_l, RTS, 0)     { ride_l(); }

/* $B8D247: X pressed now or in the last 16 frames */
static bool x_pressed(void)
{
    u16 d = this_data();
    if (now(PAD_X)) { KD_X_PRESSED(d) = FrameCount; return true; }
    return since(KD_X_PRESSED(d)) < 0x10;
}
NATIVE(0xB8D247, x_pressed, RTS, Z) { cpu.z = !x_pressed(); }
/* $B8D229, $B8D23A: jumps off the animal; in the second not in the first steps of bobbing on the water: the press is kept */
static void dismount_button(void) { if (Mount != 0 && x_pressed()) request(REQ_DISMOUNT); }
static void dismount_in_water(void) { if (OBJ_62(this_object()) >= 3) dismount_button(); else x_pressed(); }
NATIVE(0xB8D229, dismount_button, RTS, 0)   { dismount_button(); }
NATIVE(0xB8D23A, dismount_in_water, RTS, 0) { dismount_in_water(); }

/* ---- the rocket's engines: each burns up to 30 frames longer, one more for each frame that its button is held -------------------------------------------- */

static void burnt(void) { if (W16(0x18E9) != 1) cpu.x = CurObject; }
static void burn(int engine)
{
    if (W16(0x18E9) == 1) return;               /* no fuel */
    u16 rocket = other_object(OBJ_5C(this_object())), time = W16(rocket + engine);
    if ((u16)(time + 1) < 0x1E) W16(rocket + engine) = time + 1;
    else if (time <= 0x1E) W16(rocket + engine) = 0x1E;
}
void rocket_left(void)  { burn(0x62); }
void rocket_right(void) { burn(0x66); }
void rocket_main(void)  { burn(0x5E); }
NATIVE(0xB8DE36, rocket_left, RTS, X)  { rocket_left(); burnt(); }
NATIVE(0xB8DE55, rocket_right, RTS, X) { rocket_right(); burnt(); }
NATIVE(0xB8DE74, rocket_main, RTS, X)  { rocket_main(); burnt(); }
/* $B8DE1F: Up: both side engines, but not the one whose side is held already */
static void rocket_both(void) { if (!held(PAD_LEFT)) rocket_left(); if (!held(PAD_RIGHT)) rocket_right(); }
NATIVE(0xB8DE1F, rocket_both, RTS, 0) { rocket_both(); }

/* ---- Start and Select ------------------------------------------------------------------------------------------------------------------------------------------ */

/* $B8D26D: asks for the pause; not in the dark, not while the picture changes, not after a life is lost */
static void pause_button(void)
{
    if (!now(PAD_START)) return;
    u16 brightness = W16(0x04EC);
    if (brightness != 0 && brightness < 0x0100 && !(GameFlags & GF_LOST)) GameFlags2 |= FLAG2_ASK_PAUSE;
}
NATIVE(0xB8D26D, pause_button, RTS, 0) { pause_button(); }

/* $B8D28F, $B8D298: two players: the other one takes over, not before 32 frames */
static void take_over(void)
{
    if (OBJ_64(this_object()) < 0x20) return;
    state_changed();
    GameFlags &= ~GF_WAIT_START;
    unfreeze();
}
static void take_over_start(void) { if (PadNew & PAD_START) take_over(); }
static void take_over_y(void)     { if (PadNew & PAD_Y) take_over(); }
NATIVE(0xB8D28F, take_over_start, RTS, 0) { take_over_start(); }
NATIVE(0xB8D298, take_over_y, RTS, 0)     { take_over_y(); }

/* $B8D2C0, $B8D2BB: Select: the two change places, when the partner is right behind */
static void swap_button(u16 number)
{
    Tmp3A = number;
    bool pressed = PadNew & PAD_SELECT;
    PadNew &= ~PAD_SELECT;
    if (pressed && partner_there() && (state_flags(other_kong()) & SF_FOLLOWS)) request(number);
}
static void swap_button_on_foot(void)  { swap_button(REQ_SWAP); }
static void swap_button_in_water(void) { swap_button(REQ_SWAP_WATER); }
NATIVE(0xB8D2C0, swap_button_on_foot, RTS, 0)  { swap_button_on_foot(); }
NATIVE(0xB8D2BB, swap_button_in_water, RTS, 0) { swap_button_in_water(); }

/* ---- the sets ----------------------------------------------------------------------------------------------------------------------------------------------------- */

static void nothing(void) { }
NATIVE(0xB8D227, nothing, RTS, 0) { }
NATIVE(0xB8D228, nothing_too, RTS, 0) { }

enum ActionTable {                              /* 38 words each: the routine for a set */
    ON_LEFT = 0xB8CD67, ON_RIGHT = 0xB8CDB3, ON_UP = 0xB8CDFF, ON_DOWN = 0xB8CE4B, ON_A = 0xB8CE97, ON_B = 0xB8CEE3, ON_X = 0xB8CF2F, ON_Y = 0xB8CF7B, ON_L = 0xB8CFC7, ON_R = 0xB8D013,
    ON_START = 0xB8D05F, ON_SELECT = 0xB8D0AB, ON_NO_SIDE = 0xB8D0F7, ON_NO_UPDOWN = 0xB8D143, ON_NO_B = 0xB8D18F, ON_NO_Y = 0xB8D1DB
};
static const struct { u16 address; void (*action)(void); } actions[] = {
    {0xD227, nothing}, {0xD228, nothing}, {0xD229, dismount_button}, {0xD23A, dismount_in_water}, {0xD26D, pause_button}, {0xD28F, take_over_start}, {0xD298, take_over_y},
    {0xD2BB, swap_button_in_water}, {0xD2C0, swap_button_on_foot}, {0xD2EF, up_to_rope}, {0xD30C, climb_up}, {0xD329, rope_end_up}, {0xD338, fly_up}, {0xD340, duck}, {0xD359, climb_down},
    {0xD395, rope_end_down}, {0xD3A4, sink_faster}, {0xD3AF, fall_faster}, {0xD3BA, fly_down}, {0xD3C2, walk_left}, {0xD3CE, roll_left}, {0xD3F3, swim_left}, {0xD410, surface_left},
    {0xD42D, fly_left}, {0xD435, end_dash_left}, {0xD448, walk_right}, {0xD450, swim_right}, {0xD469, surface_right}, {0xD482, fly_right}, {0xD48A, end_dash_right}, {0xD49D, roll_right},
    {0xD512, rope_left}, {0xD51E, rope_end_left}, {0xD52D, rope_right}, {0xD535, rope_end_right}, {0xD55C, upright_rope_left}, {0xD566, upright_rope_right}, {0xD5BE, no_side},
    {0xD5C3, skip_left}, {0xD5D1, skip_right}, {0xD5DF, skip_no_side}, {0xD5FF, shot_left}, {0xD60E, shot_right}, {0xD619, shot_no_side}, {0xD620, stand_up}, {0xD628, climb_stop},
    {0xD63E, rope_end_stop}, {0xD659, fly_level}, {0xD65E, jump}, {0xD795, remember_jump}, {0xD7A5, jump_off_rope}, {0xD7DB, jump_off_upright_rope}, {0xD7EC, jump_off_rope_end},
    {0xD86E, swim_stroke}, {0xD8D7, skip_again}, {0xD910, jump_out_of_water}, {0xD95A, fly_strike}, {0xD96C, short_jump}, {0xD971, short_jump_or_down}, {0xD97C, ride_y},
    {0xD9A0, pick_up_or_roll}, {0xD9E9, hair_spin}, {0xDA33, run}, {0xDA37, throw_partner}, {0xDC59, climb_fast}, {0xDC77, run_no_more}, {0xDC89, throw_thing}, {0xDCBB, throw_thing_riding},
    {0xDCED, team_button}, {0xDD31, fly_turn}, {0xDD50, ride_a}, {0xDD6D, ride_r}, {0xDD82, ride_air_a}, {0xDDA3, ride_air_r}, {0xDDFC, ride_l}, {0xDE1F, rocket_both}, {0xDE36, rocket_left},
    {0xDE55, rocket_right}, {0xDE93, dive_left}, {0xDE9F, dive_right}, {0xDEC6, dive_float}, {0xDECF, dive_down}, {0xDED8, dive_stroke}, {0xDF20, dive_y}, {0xDF5E, drop_in_water},
    {0xDF90, shoot}, {0xDFF5, make_web},
};
static void act(u32 table)
{
    ASSUME(ActionSet < 0x4C && ActionSet % 2 == 0);             /* each table has 38 sets; behind them the original's index wraps inside the bank */
    u16 address = rom16(table + ActionSet);
    for (unsigned i = 0; i < sizeof actions / sizeof actions[0]; i++) if (actions[i].address == address) { actions[i].action(); return; }
    ASSUME(!"an address of the tables that is not in actions[]");
}

/* $B8CCEC: remembers when Y was pressed and let go, the last two times */
static void watch_y(void)
{
    u16 d = this_data();
    if (!((KD_Y_BEFORE(d) ^ KD_HELD(d)) & PAD_Y)) return;
    KD_Y_BEFORE(d) = KD_HELD(d);
    if (KD_HELD(d) & PAD_Y) { KD_Y_PRESSED2(d) = KD_Y_PRESSED(d); KD_Y_PRESSED(d) = FrameCount; }
    else { KD_Y_RELEASED2(d) = KD_Y_RELEASED(d); KD_Y_RELEASED(d) = FrameCount; }
}
NATIVE(0xB8CCEC, watch_y, RTS, 0) { watch_y(); }

static void act_side(void)   { act(!held(PAD_SIDES) ? ON_NO_SIDE : held(PAD_RIGHT) ? ON_RIGHT : ON_LEFT); }
static void act_updown(void) { act(!held(PAD_UPDOWN) ? ON_NO_UPDOWN : held(PAD_DOWN) ? ON_DOWN : ON_UP); }
static void act_b(void)      { act(held(PAD_B) ? ON_B : ON_NO_B); }
static void act_y(void)      { act(held(PAD_Y) ? ON_Y : ON_NO_Y); }
NATIVE(0xB8CD13, act_side, RTS, 0)   { act_side(); }
NATIVE(0xB8CD2C, act_updown, RTS, 0) { act_updown(); }
NATIVE(0xB8CD45, act_b, RTS, 0)      { act_b(); }
NATIVE(0xB8CD56, act_y, RTS, 0)      { act_y(); }

/* $B8CC29: does what the buttons say in this set. Only for the active Kong, and while the picture is bright enough. The actions see copies of the pad, and
 * one may take buttons away from the next. True: an action has changed the state so that the caller must not go on as usual (nearly nobody asks).
 * A is left as in the original, a box may want it. */
bool read_buttons(u16 set)
{
    ASSUME(mount_known());
    ActionSet = set << 1;
    GameFlags2 &= ~GF2_STATE_CHANGED;
    if (this_object() != ActiveKong) { cpu.a = GF2_STATE_CHANGED; return false; }
    u16 brightness = cpu.a = W16(0x04EC);
    if (brightness & 0x8000) return false;                      /* gets dark */
    if (brightness >= 0x0100 && (cpu.a = brightness & 0xFF) < 4) return false;      /* gets bright, but is not yet */
    ActionNew = PadNew;
    ActionHeld = PadHeld;
    KD_HELD(this_data()) = ActionHeld;
    KD_PRESSED(this_data()) = ActionNew;
    watch_y();
    act_side();
    act_updown();
    act_b();
    act_y();
    static const struct { u16 button; u32 table; } rest[] = { {PAD_A, ON_A}, {PAD_X, ON_X}, {PAD_L, ON_L}, {PAD_R, ON_R}, {PAD_SELECT, ON_SELECT}, {PAD_START, ON_START} };
    for (int i = 0; i < 6; i++) if (held(rest[i].button)) act(rest[i].table);
    cpu.a = GameFlags2 & GF2_STATE_CHANGED;
    return cpu.a;
}
NATIVE(0xB8CC29, read_buttons, RTS, A | X | C) { cpu.c = read_buttons(cpu.a); cpu.x = CurObject; }

/* ---- falls ------------------------------------------------------------------------------------------------------------------------------------------------------------- */

/* $B8CBCB: goes over an edge, lets go of a rope */
void fall_off(void)
{
    normal_fall_max();
    gravity_rising();
    u16 k = this_object();
    OBJ_YSPEED(k) = 0x0100;
    OBJ_YTARGET(k) = 0;
    if (MountType != 0) ride(MountType == TYPE_ELEPHANT ? STATE_RIDE_AIR : STATE_RIDE_68, 6);
    else if (Carried == OtherKong) state_and_animation(STATE_TEAM_AIR, 0x31);
    else state_and_animation(STATE_AIR, 0x0C);
}
NATIVE(0xB8CBCB, fall_off, RTS, X) { fall_off(); cpu.x = CurObject; }

/* $B8CBB2: the ground is 4 pixels or more below, or there is none. Some animations hold the Kong. */
void check_edge(void)
{
    u16 k = this_object(), ground = OBJ_GROUND_Y(k);
    if (OBJ_ANIM_FLAGS(k) & 1) return;
    if ((ground & 0x8000) || (ground >= OBJ_Y(k) && ground - OBJ_Y(k) >= 4)) fall_off();
}
NATIVE(0xB8CBB2, check_edge, RTS, 0) { check_edge(); }
