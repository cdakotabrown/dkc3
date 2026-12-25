/* The Kongs, 3: what they do, one at a time: states $00-$3B but the rocket (c/kong_rocket.c). docs/kongs.md has the table.
 * A state's routine is entered from $B89F3A for the Kong whose turn it is (CurObject) and does the whole frame: buttons, speed, move, picture, and the end. */
#include "kong.h"

/* ---- the end of a turn ------------------------------------------------------------------------------------------- */

/* $B8A0C5: heights that the camera goes by: of the active Kong while it stands or jumps up, not while it falls */
static void remember_height(void)
{
    u16 k = this_object();
    if (k != ActiveKong) return;
    if (!(OBJ_YSPEED(k) & 0x8000)) {
        u16 ground = OBJ_CONTACT_WORD(k) & STANDS;
        if (ground == 0) return;
        if (ground == ON_GROUND) LastGroundY = CameraGroundY;
    }
    CameraGroundY = OBJ_Y(k);
    if (MountType != 0) MountGroundY = OBJ_Y(k);
    if (Carried != 0) CarriedGroundY = OBJ_Y(k);
}
NATIVE(0xB8A0C5, remember_height, RTS, X) { remember_height(); cpu.x = CurObject; }

/* $B8A0A7: the level's own routine for each Kong; it is told which one: 0 = the active one */
static void call_level_hook(void)
{
    if (!(LevelFlags & 0x0004)) return;
    level_hook(this_object() == ActiveKong ? 0 : 0x8000);
}
NATIVE(0xB8A0A7, call_level_hook, RTS, 0) { call_level_hook(); }

/* $B8A09B: the things to hang on to are filed anew by the objects that run after the Kongs */
void end_turn_short(void)
{
    call_level_hook();
    KD_HANDLE(this_data(), 0) = 0;
    KD_HANDLE(this_data(), 1) = 0;
}
NATIVE(0xB8A09B, end_turn_short, OBJ, 0) { end_turn_short(); }

/* $B8A075 */
void end_turn(void)
{
    remember_height();
    u16 k = this_object();
    OBJ_MESSAGE(k) = 0;
    blink();
    if (k == ActiveKong && (OBJ_Y(k) >= WaterY || (OBJ_CONTACT_WORD(k) & STANDS) == STANDS)) KongFlags &= ~0x2000;
    cpu.x = k; cpu.y = AnimKong;                /* the level's hook leaves Y in $A6 (UndersideKind) when it asks for the ground ($B7C907) */
    end_turn_short();
}
NATIVE(0xB8A075, end_turn, OBJ, 0) { end_turn(); }

/* ---- the usual parts of a turn --------------------------------------------------------------------------------------- */

/* the box needs A as the routine before it has left it: see body_box() in c/kong_calls.h */
void box_as_is(void) { body_box(cpu.a); }
NATIVE(0xB89FC6, box_as_is, RTS, A | X) { box_as_is(); }
void show_and_box(void) { run_animation(); box_as_is(); }

/* $B89FBC */
void finish_move(void) { keep_in_picture(); check_ground_below(); show_and_box(); }
NATIVE(0xB89FBC, finish_move, RTS, A | X) { finish_move(); }
/* $B89FB4 */
void move_on_ground(void) { slope_push_here(); walk_move(); finish_move(); }
NATIVE(0xB89FB4, move_on_ground, RTS, A | X) { move_on_ground(); }
/* $B89FB1 */
void move_to_goal(void) { approach_goal(); move_on_ground(); }
NATIVE(0xB89FB1, move_to_goal, RTS, A | X) { move_to_goal(); }
/* $B89FAE */
void fall_and_move(void) { kong_gravity(); move_to_goal(); }
NATIVE(0xB89FAE, fall_and_move, RTS, A | X) { fall_and_move(); }

/* $B89FCB: stands still, also while the things are frozen */
void stay(void)
{
    if (!(FreezeFlags & 0x0004)) {
        u16 k = this_object();
        OBJ_XSPEED(k) = 0;
        if (!(OBJ_CONTACT_WORD(k) & 0x1011)) OBJ_YSPEED(k) = 0;
        walk_move();
    }
    show_and_box();
}
NATIVE(0xB89FCB, stay, RTS, A | X) { stay(); }

/* $B89FED, $B8A011: without a box; in the second the animation may not change the state */
static void fall_free(void) { kong_gravity(); approach_goal(); slope_push_here(); walk_move(); blink(); }
void fall_without_box(void) { fall_free(); run_animation(); }
NATIVE(0xB89FED, fall_without_box, RTS, X) { fall_without_box(); }
void leave_falling(void) { fall_free(); run_animation_keep_state(); }
NATIVE(0xB8A011, leave_falling, RTS, X) { leave_falling(); }
/* $B8A027 */
static void leave_swimming(void) { approach_goal(); move_freely(); blink(); run_animation_keep_state(); }
NATIVE(0xB8A027, leave_swimming, RTS, 0) { leave_swimming(); }

static void rise_stops(u16 k) { if (OBJ_YSPEED(k) & 0x8000) OBJ_YSPEED(k) = 0; }

/* $B89F50: the bird: it does not come out of the water at the top */
static void fly_move(void)
{
    approach_x_target(3);
    approach_y_target(3);
    if (water_zone() == WATER_NONE) rise_stops(this_object());
    move_with_current();
    keep_in_picture();
    show_and_box();
}
NATIVE(0xB89F50, fly_move, RTS, 0) { fly_move(); }

/* $B89F76: swims; walks when it has come out on ground */
void swim_move(void)
{
    kong_gravity();
    approach_x_target(3);
    if (water_zone() == WATER_NONE) {
        u16 k = this_object();
        if (OBJ_CONTACT_WORD(k) & STANDS) {
            normal_fall_max();
            gravity_falling();
            land();
            box_as_is();
            return;
        }
        rise_stops(k);
    }
    move_with_current();
    keep_in_picture();
    show_and_box();
}
NATIVE(0xB89F76, swim_move, RTS, 0) { swim_move(); }

static bool state_is(u16 state) { return OBJ_STATE(this_object()) == state; }
static void stop(u16 k) { OBJ_XSPEED(k) = 0; OBJ_XTARGET(k) = 0; }
static void fall_by_buttons(u16 buttons) { read_buttons(buttons); face_goal(); gravity_when_falling(); fall_and_move(); }

/* ---- on foot ------------------------------------------------------------------------------------------------------------- */

/* $B8A37E: 00, left over from development: flies about with the pad until Start is pressed */
static void state_free_flight(void)
{
    if (Pad1New & PAD_START) { land(); PlaceFlags &= ~PLACE_FREE_FLIGHT; }
    else free_flight();
    end_turn();
}
NATIVE(0xB8A37E, state_free_flight, OBJ, 0) { y_is_this(); state_free_flight(); }

/* $B8A39C: 01 */
static void state_walk(void) { read_buttons(0x02); check_edge(); fall_and_move(); enter_water(); end_turn(); }
NATIVE(0xB8A39C, state_walk, OBJ, 0) { y_is_this(); state_walk(); }

/* $B8A3AE: 02, 07 */
static void state_air(void) { fall_by_buttons(0x03); enter_water(); grab_handles(); end_turn(); }
NATIVE(0xB8A3AE, state_air, OBJ, 0) { y_is_this(); state_air(); }
NATIVE(0xB8A44F, state_air_2, OBJ, 0) { y_is_this(); state_air(); }

/* $B8A3F2: a roll does not fall for KD_ROLL_TIME frames, so it goes over gaps and the edge of the ground. Each time that it leaves the ground or comes to
 * the steepest slope after that the time begins again. */
void roll_gravity(void)
{
    u16 d = this_data(), k = this_object();
    if ((u16)(FrameCount - KD_ROLL_START(d)) < KD_ROLL_TIME(d)) {
        if (OBJ_XSPEED(k) != 0) { OBJ_YSPEED(k) = 0; return; }
    } else {
        bool again = (OBJ_GROUND(k) & 7) == SteepestSlope;
        if (!again) {
            u16 ground = OBJ_GROUND_Y(k);
            bool near = !(ground & 0x8000) && (u16)(ground - OBJ_Y(k)) < 4;
            again = !near && (OBJ_CONTACT_WORD(k) & STANDS) == 0x0100;
        }
        if (again) { KD_ROLL_TIME(d) = constant(KC_ROLL_TIME); KD_ROLL_START(d) = FrameCount; }
    }
    kong_gravity();
}
NATIVE(0xB8A3F2, roll_gravity, RTS, 0) { roll_gravity(); }

/* $B8A3C6: 03, 04, 0E */
static void state_roll(void)
{
    read_buttons(0x04);
    face_goal();
    roll_gravity();
    move_to_goal();
    u16 k = this_object();
    if ((OBJ_CONTACT_WORD(k) & TOUCHES) && (OBJ_GROUND(k) & 7) >= SteepestSlope) OBJ_YSPEED(k) = 0x0100;
    enter_water();
    end_turn();
}
NATIVE(0xB8A3C6, state_roll, OBJ, 0) { y_is_this(); state_roll(); }

/* $B8A43A: 05 */
static void state_05(void) { read_buttons(0x04); face_goal(); fall_and_move(); enter_water(); end_turn(); }
NATIVE(0xB8A43A, state_05, OBJ, 0) { y_is_this(); state_05(); }

/* $B8A44C: 06: not there */
NATIVE(0xB8A44C, state_absent, OBJ, 0) { y_is_this(); end_turn(); }

/* $B8A57C: 0A */
static void state_0a(void) { read_buttons(0x03); face_goal(); gravity_when_falling(); move_to_goal(); enter_water(); end_turn(); }
NATIVE(0xB8A57C, state_0a, OBJ, 0) { y_is_this(); state_0a(); }

/* $B8A669: 0D: has lost its last life here: falls through everything (probably) */
static void state_fallen(void) { request(REQ_NOTHING); fall_and_move(); end_turn(); }
NATIVE(0xB8A669, state_fallen, OBJ, 0) { y_is_this(); state_fallen(); }

/* $B8A676: 0F: has jumped on something */
static void state_bounce(void) { fall_by_buttons(0x03); grab_handles(); enter_water(); end_turn(); }
NATIVE(0xB8A676, state_bounce, OBJ, 0) { y_is_this(); state_bounce(); }

/* $B8A68E: 10, 11 */
static void state_carry(void) { held_is_block(); read_buttons(0x0A); fall_and_move(); if (state_is(STATE_CARRY)) enter_water(); end_turn(); }
NATIVE(0xB8A68E, state_carry, OBJ, 0) { y_is_this(); state_carry(); }
static void state_carry_air(void) { held_is_block(); fall_by_buttons(0x0B); enter_water(); end_turn(); }
NATIVE(0xB8A6A6, state_carry_air, OBJ, 0) { y_is_this(); state_carry_air(); }

/* $B8A6BB: 12: sets down what it carries (Down and Y let go) */
static void state_set_down(void) { held_is_block(); read_buttons(0x01); fall_and_move(); end_turn(); }
NATIVE(0xB8A6BB, state_set_down, OBJ, 0) { y_is_this(); state_set_down(); }

static bool holds_still(void) { return Carried != 0 && !(OBJ_CONTACT_WORD(this_object()) & 0x0010); }

/* $B8A6C7: 13: picks something up, puts it down or throws it: with it in the hands the Kong does not move, except on an object that moves */
static void state_throw(void)
{
    held_is_block();
    read_buttons(0x01);
    if (holds_still()) show_and_box(); else fall_and_move();
    end_turn();
}
NATIVE(0xB8A6C7, state_throw, OBJ, 0) { y_is_this(); state_throw(); }

/* ---- on ropes and other things to hang on to --------------------------------------------------------------------------------- */

/* The box when a button has changed the state: the original has the state in A then. */
static void box_after_change(void) { body_box(OBJ_STATE(this_object())); }
static void change_and_box(u16 state) { set_state(this_object(), state); body_box(state); }

/* $B8A532: OBJ_5E: frames until it may change to another rope */
static void count_rope_wait(void) { u16 k = this_object(); if (OBJ_5E(k) != 0) OBJ_5E(k)--; }
NATIVE(0xB8A532, count_rope_wait, RTS, 0) { count_rope_wait(); }

/* $B8A4C9: moves along the rope. In levels with bit 2 of LevelFlags2 a rope pushes: $FFB3E1 has the list of the level: Y, X from which on, push. */
static u16 rope_push(u16 k)
{
    if (!(LevelFlags2 & 0x0004)) return 0;
    u16 entry = rom16(0xFFB3E1 + (LevelNumber == 0x92 ? 2 : LevelNumber < 0x92 ? 0 : 4));
    while (rom16(0xFF0000 | entry) < OBJ_Y(k) || (rom16(0xFF0000 | entry) == OBJ_Y(k) && OBJ_X(k) < rom16((0xFF0000 | entry) + 2))) entry += 6;
    return rom16(0xFF0000 | entry) == OBJ_Y(k) ? rom16((0xFF0000 | entry) + 4) : 0;
}
static void move_along_rope(void)
{
    u16 k = this_object();
    Current = OBJ_XPUSH(k) = rope_push(k);
    OBJ_X_BEFORE(k) = OBJ_X(k);
    move_x_freely();
}
NATIVE(0xB8A4C9, move_along_rope, RTS, 0) { move_along_rope(); }

/* $B8A493: true = the rope goes on. At its end the Kong stops; OBJ_5C: which end, -1 left, 1 right. A rope that pushes does not end. */
static bool climb_along(void)
{
    move_along_rope();
    rope_at_hands();
    u16 k = this_object(), end, side;
    OBJ_GROUND(k) |= 0x0800;
    if (Tmp3A >= OBJ_X(k)) { end = Tmp3A; side = -1; }
    else { end = Tmp3C; side = 1; if (end >= OBJ_X(k)) return true; }
    if (end == OBJ_X(k)) return true;
    OBJ_5C(k) = side;
    OBJ_X(k) = end;
    OBJ_X_FRACTION(k) = 0;
    Current = 0;
    if (OBJ_XPUSH(k) != 0) return true;
    stop(k);
    return false;
}
NATIVE(0xB8A493, climb_along, RTS, X | C) { cpu.c = climb_along(); cpu.x = CurObject; }

static void hang_still(void) { OBJ_GROUND_BELOW(this_object()) = 0x28; run_animation(); }

/* $B8A452: 08: on a level rope */
static void state_rope_across(void)
{
    GameFlags |= GF_HANGS;
    count_rope_wait();
    read_buttons(0x06);
    if (!state_is(STATE_ROPE_ACROSS)) box_after_change();
    else {
        face_goal();
        if (climb_along()) { approach_x_target(0x0B); hang_still(); box_as_is(); }
        else change_and_box(STATE_ROPE_ACROSS_END);
    }
    end_turn();
}
NATIVE(0xB8A452, state_rope_across, OBJ, 0) { y_is_this(); state_rope_across(); }

/* $B8A53B: 09: at the end of a level rope */
static void state_rope_across_end(void)
{
    GameFlags |= GF_HANGS;
    count_rope_wait();
    read_buttons(0x09);
    if (!state_is(STATE_ROPE_ACROSS_END)) box_after_change();
    else {
        climb_along();
        if (OBJ_XTARGET(this_object()) != 0) { set_state(this_object(), STATE_ROPE_ACROSS); run_animation(); }
        else { approach_x_target(0x0B); hang_still(); }
        box_as_is();
    }
    end_turn();
}
NATIVE(0xB8A53B, state_rope_across_end, OBJ, 0) { y_is_this(); state_rope_across_end(); }

static void climb_step(void)                    /* a frame up or down */
{
    approach_y_target(0x0B);
    u16 k = this_object();
    SavedY = OBJ_Y_FRACTION(k);
    SavedY2 = OBJ_Y(k);
    move_y_freely();
}
static void stop_climbing_at(u16 k, u16 y, u16 side) { OBJ_5C(k) = side; OBJ_Y(k) = y; OBJ_Y_FRACTION(k) = 0; OBJ_YTARGET(k) = 0; }

/* $B8A5D2: true = the rope goes on; its ends come from the map ($3A above, $3C below, 0 = not here) */
static bool climb_up_or_down(void)
{
    climb_step();
    bool goes_on = upright_rope_here();
    u16 k = this_object();
    OBJ_GROUND(k) = TileBelow;
    if (goes_on) return true;
    if (Tmp3A != 0) {
        if (Tmp3A <= OBJ_Y(k)) return true;
        stop_climbing_at(k, Tmp3A, -1);
    } else {
        if (Tmp3C == 0 || Tmp3C >= OBJ_Y(k)) return true;
        stop_climbing_at(k, Tmp3C, 1);
    }
    return false;
}
NATIVE(0xB8A5D2, climb_up_or_down, RTS, C) { cpu.c = climb_up_or_down(); }

/* $B8A591: 0B: on an upright rope */
static void state_rope_up(void)
{
    GameFlags |= GF_HANGS;
    TrailFlags |= 1;
    count_rope_wait();
    read_buttons(0x07);
    if (!state_is(STATE_ROPE_UP)) box_after_change();
    else if (climb_up_or_down() || OBJ_YTARGET(this_object()) != 0) { hang_still(); box_as_is(); }
    else change_and_box(STATE_ROPE_UP_END);
    end_turn();
}
NATIVE(0xB8A591, state_rope_up, OBJ, 0) { y_is_this(); state_rope_up(); }

/* lets go at the lower end */
static void drop_from_end(void)
{
    fall_off();
    stop(this_object());
    GrabWait = 0x10;
    body_box(0x10);
}
/* at an end: Up at the lower end or Down at the upper one climbs again */
static void at_end(u16 climbing)
{
    u16 k = this_object();
    if (OBJ_YTARGET(k) == 0) { approach_y_target(0x0B); show_and_box(); }
    else if (!((OBJ_YTARGET(k) | OBJ_5C(k)) & 0x8000)) drop_from_end();
    else { set_state(k, climbing); kong_animation(0x1C); box_as_is(); }
}

/* $B8A613: 0C */
static void state_rope_up_end(void)
{
    GameFlags |= GF_HANGS;
    count_rope_wait();
    read_buttons(0x08);
    if (state_is(STATE_ROPE_UP_END)) at_end(STATE_ROPE_UP); else box_after_change();
    end_turn();
}
NATIVE(0xB8A613, state_rope_up_end, OBJ, 0) { y_is_this(); state_rope_up_end(); }

/* $B8A6EB: 14: on a hook */
static void state_hook(void)
{
    TrailFlags |= 2;
    read_buttons(0x0C);
    if (state_is(STATE_HOOK)) {
        u16 k = this_object(), hook = other_object(OBJ_4C(k));
        OBJ_MESSAGE(hook) |= 0x0040;
        box_of_handle(hook);
        OBJ_Y(k) = BoxTop + 0x2A;
        OBJ_GROUND_BELOW(k) = 0;
        show_and_box();
    } else box_after_change();
    end_turn();
}
NATIVE(0xB8A6EB, state_hook, OBJ, 0) { y_is_this(); state_hook(); }

/* $B8A724: 15 */
NATIVE(0xB8A724, state_15, OBJ, 0) { y_is_this(); GameFlags |= GF_HANGS; end_turn(); }

/* $B8A7CB: where the rope hangs that an object is: X -> $3E, highest and lowest place for the Kong's Y -> $3A, $3C. OBJ_4E, OBJ_50 = the routine that gives
 * its box in $D8-$DE; that one may correct $3E for a rope that swings (probably). */
void rope_object_place(void)
{
    u16 k = this_object();
    Tmp42 = OBJ_4E(k);
    Tmp44 = OBJ_50(k);
    Tmp3E = OBJ_X(other_object(OBJ_4C(k))) + 3;
    cpu.a = Tmp3E; cpu.x = OBJ_4C(k); cpu.y = k;
    original(handle_box_routine(Tmp42, Tmp44), RTL);
    Tmp3A = BoxTop + (this_data() == KONG_1_DATA ? 0x28 : 0x35);
    Tmp3C = BoxBottom - 8;
}
NATIVE(0xB8A7CB, rope_object_place, RTS, A | Y) { rope_object_place(); cpu.a = BoxBottom; cpu.y = AnimKong; }

/* $B8A763: climbs on such an object. True = goes on. It also stops where the Kong would leave the picture at the top. */
static bool climb_object(void)
{
    climb_step();
    rope_object_place();
    u16 k = this_object();
    if (BoxBottom < OBJ_Y(k)) { stop_climbing_at(k, BoxBottom, AnimKong); return false; }       /* OBJ_5C: anything positive: below */
    OBJ_GROUND(k) = 0x1000;
    OBJ_X(k) = Tmp3E;
    if (Tmp3A >= OBJ_Y(k)) { stop_climbing_at(k, Tmp3A, -1); return false; }
    u16 top = CameraY + (KongInFront != 0 ? 0x2D : 0x20);
    if (top >= OBJ_Y(k)) {
        OBJ_5C(k) = -1;
        OBJ_Y(k) = top + 1;
        OBJ_Y_FRACTION(k) = 0;
        OBJ_YTARGET(k) = asr(OBJ_YTARGET(k), 1);
        return true;
    }
    if (Tmp3C < OBJ_Y(k)) { stop_climbing_at(k, Tmp3C, 1); return false; }
    return true;
}
NATIVE(0xB8A763, climb_object, RTS, X | C) { cpu.c = climb_object(); cpu.x = CurObject; }

/* $B8A72D: 16 */
static void state_handle_up(void)
{
    GameFlags |= GF_HANGS;
    read_buttons(0x07);
    if (!state_is(STATE_HANDLE_UP)) box_after_change();
    else if (climb_object() || OBJ_YTARGET(this_object()) != 0) { hang_still(); box_as_is(); }
    else change_and_box(STATE_HANDLE_UP_END);
    end_turn();
}
NATIVE(0xB8A72D, state_handle_up, OBJ, 0) { y_is_this(); state_handle_up(); }

/* $B8A805: 17 */
static void state_handle_up_end(void)
{
    GameFlags |= GF_HANGS;
    read_buttons(0x08);
    if (state_is(STATE_HANDLE_UP_END)) {
        rope_object_place();
        if (BoxBottom < OBJ_Y(this_object())) drop_from_end(); else at_end(STATE_HANDLE_UP);
    } else box_after_change();
    end_turn();
}
NATIVE(0xB8A805, state_handle_up_end, OBJ, 0) { y_is_this(); state_handle_up_end(); }

/* $B8ABCF: 22: on the handle of a thing of type $124 that lifts it */
static void state_handle_lift(void)
{
    TrailFlags |= 1;
    u16 k = this_object(), thing = other_object(OBJ_4C(k));
    OBJ_MESSAGE(thing) |= 0x0040;
    box_of_handle(thing);
    OBJ_X(k) = BoxLeft + 3;
    OBJ_Y(k) = BoxTop + 0x6A - OBJ_ANIM_SCRIPT(thing);
    OBJ_GROUND_BELOW(k) = 0;
    OBJ_XTARGET(k) = (u16)((OBJ_ATTR(thing) ^ ATTR_FLIP_X) << 1);
    if (OBJ_ANIM_SCRIPT(thing) == 0 && partner_there()) set_state(other_kong(), STATE_HANDLE_OTHER);
    show_and_box();
    end_turn();
}
NATIVE(0xB8ABCF, state_handle_lift, OBJ, 0) { y_is_this(); state_handle_lift(); }

/* ---- water ------------------------------------------------------------------------------------------------------------------- */

/* $B8A85F: 18 */
static void state_swim(void) { read_buttons(0x0D); if (state_is(STATE_SWIM)) swim_move(); end_turn(); }
NATIVE(0xB8A85F, state_swim, OBJ, 0) { y_is_this(); state_swim(); }

/* $B8A874: 19: Kong 2 comes down on the water in a roll and skips over it like a flat stone, twice at most. OBJ_5C: 0 down, 1 up, 2 down, 3 up */
static void state_skip_water(void)
{
    u16 k = this_object(), step = OBJ_5C(k);
    ASSUME(step < 4);                           /* begins with 0 ($B8D..), and only step 0 and 2 add 1 */
    if (step & 1) {
        read_buttons(0x0E);
        fall_and_move();
        enter_water();
        grab_handles();
    } else {
        read_buttons(0x01);
        if (WaterY < OBJ_Y(k)) {
            u16 half = asr(OBJ_XTARGET(k), 1);
            if (!(half & 0x8000)) half = -half;
            OBJ_YSPEED(k) = half + constant(step == 0 ? KC_SKIP_JUMP_1 : KC_SKIP_JUMP_2);
            OBJ_5C(k)++;
        }
        fall_and_move();
    }
    end_turn();
}
NATIVE(0xB8A874, state_skip_water, OBJ, 0) { y_is_this(); state_skip_water(); }

/* ---- leaves the level -------------------------------------------------------------------------------------------------------------- */

/* $B8A8E0: 1A: falls down to the ground first */
static void state_leave_fall(void)
{
    u16 k = this_object();
    if ((OBJ_CONTACT_WORD(k) & ON_GROUND) || (u16)(OBJ_Y(k) - CameraY) >= 0x0120) leave_swim_or_walk();
    else { leave_falling(); keep_in_picture(); }
    end_turn();
}
NATIVE(0xB8A8E0, state_leave_fall, OBJ, 0) { y_is_this(); state_leave_fall(); }

/* $B8A9DE: goes on with the speed in OBJ_5E. True: at the way out, or at the side of the picture */
static bool at_way_out(void)
{
    u16 k = this_object();
    OBJ_XSPEED(k) = OBJ_XTARGET(k) = OBJ_5E(k);
    u16 x = OBJ_X(k) - CameraX;
    if (x < 8 || x >= 0xF8) return true;
    return LeaveHasPlace != 0 && ((u16)(LeaveX - OBJ_X(k)) ^ OBJ_XSPEED(k)) & 0x8000;
}
NATIVE(0xB8A9DE, at_way_out, RTS, X | C) { x_is_this(); cpu.c = at_way_out(); }

/* $B8A9AF: towards the height of the way out, 2 pixels a frame at most. True: is there */
static bool at_height_of_way_out(void)
{
    u16 k = this_object(), way = LeaveY - OBJ_Y(k);
    if (LeaveHasPlace == 0 || way == 0) { OBJ_YSPEED(k) = 0; return true; }
    if (way & 0x8000) { if (way < 0xFFFE) way = 0xFFFE; }
    else if (way >= 2) way = 2;
    OBJ_YSPEED(k) = way << 8;
    return false;
}
NATIVE(0xB8A9AF, at_height_of_way_out, RTS, X | C) { cpu.c = at_height_of_way_out(); cpu.x = CurObject; }

static void go_dark(u16 k) { OBJ_MOVEMENT(k)++; leave_level(); }
static void leave_quarter_speed(u16 k)          /* while the picture gets dark */
{
    OBJ_XTARGET(k) = OBJ_XSPEED(k) = asr(OBJ_5E(k), 2);
    OBJ_YSPEED(k) = 0;
    move_freely();
    blink();
    run_animation_keep_state();
}
/* waits (OBJ_60) or goes on in the dark. True: that was all */
static bool leaves_or_waits(u16 k)
{
    TrailFlags |= 1;
    if (OBJ_MOVEMENT(k) != 0) leave_quarter_speed(k);
    else if (OBJ_60(k) != 0) { OBJ_60(k)--; run_animation_keep_state(); }
    else return false;
    return true;
}

/* $B8A903: 1B: on foot */
static void state_leave_walk(void)
{
    u16 k = this_object();
    if (!leaves_or_waits(k)) {
        bool out = at_way_out();
        if (!out) { leave_falling(); out = OBJ_CONTACT_WORD(k) & 0x0002; }
        if (out) go_dark(k);
    }
    end_turn();
}
NATIVE(0xB8A903, state_leave_walk, OBJ, 0) { y_is_this(); state_leave_walk(); }

/* $B8A955: 1E: swims or flies: first to the right height */
static void state_leave_swim(void)
{
    u16 k = this_object();
    if (!leaves_or_waits(k)) {
        if (!at_height_of_way_out()) {
            OBJ_XSPEED(k) = OBJ_XTARGET(k) = asr(OBJ_5E(k), 2);
            leave_swimming();
        } else {
            OBJ_ATTR(k) = (OBJ_ATTR(k) & ~ATTR_PRIORITY) | 0x2000;
            OBJ_ATTR(other_kong()) = (OBJ_ATTR(OtherKong) & ~ATTR_PRIORITY) | 0x2000;
            if (at_way_out()) go_dark(k); else leave_swimming();
        }
    }
    end_turn();
}
NATIVE(0xB8A955, state_leave_swim, OBJ, 0) { y_is_this(); state_leave_swim(); }

/* $B8AB80: 1F */
static void state_wait_fade(void)
{
    if (LevelKind == 2) { u16 k = this_object(); if (--OBJ_5C(k) == 0) leave_level(); }
    end_turn();
}
NATIVE(0xB8AB80, state_wait_fade, OBJ, 0) { y_is_this(); state_wait_fade(); }

/* $B8AB97: 20 */
static void state_wait_bonus_end(void)
{
    GameFlags |= GF_HANGS;
    u16 k = this_object();
    if (--OBJ_5C(k) == 0) {
        leave_at_once();
        LeaveReason = -1;
    }
    end_turn();
}
NATIVE(0xB8AB97, state_wait_bonus_end, OBJ, 0) { y_is_this(); state_wait_bonus_end(); }

/* ---- barrels ----------------------------------------------------------------------------------------------------------------------------- */

/* $B8AA07: 1C: inside, not seen */
static void state_in_barrel(void)
{
    TrailFlags |= 1;
    GameFlags |= GF_NO_TRAIL;
    read_buttons(0x01);
    u16 k = this_object();
    OBJ_CONTACT_WORD(k) = 0;
    OBJ_GROUND_BELOW(k) = 1;
    OBJ_XPUSH(k) = 0;
    if (Companion != 0) carried_box(companion());
    end_turn();
}
NATIVE(0xB8AA07, state_in_barrel, OBJ, 0) { y_is_this(); state_in_barrel(); }

/* OBJ_5E: frames without steering; OBJ_60: X target then; OBJ_64: flags of the barrel: 0002 can be steered at once, 0200 flies through walls */
static u16 shot_rate(u16 k)
{
    if (OBJ_5E(k) != 0) return 2;
    if (OBJ_64(k) & 0x0002) return 0x0D;
    return OBJ_XTARGET(k) == 0 ? 2 : constant(KC_SHOT_RATE);
}
static void shot_animals_can_grab(u16 k)        /* the Kongs, the elephant, the spider */
{
    if (--OBJ_5C(k) & 0x8000) {                 /* has flown straight long enough */
        OBJ_5C(k) = 0;
        OBJ_60(k) = 0;
        KD_GRAVITY(this_data()) = constant(KC_SHOT_GRAVITY);
        kong_gravity();
    }
    approach_x_target(shot_rate(k));
    run_animation();
    if (OBJ_64(k) & 0x0200) { body_box(move_freely()); return; }
    slope_push_here();
    walk_move();
    keep_in_picture();
    u16 x = check_ground_below();               /* bug of the original: after a hit X is no longer the Kong */
    bool in_water = false;
    if (!(W16(x + 0x2E) & 0x8000)) { grab_handles(); in_water = enter_water(); }
    if (!in_water) {
        cpu.a = OBJ_CONTACT_WORD(k) & TOUCHES;
        if (cpu.a != 0) { PushX = 0; PushY = 0; land(); }
    }
    box_as_is();
}
static void shot_fliers(u16 k)                  /* the bird and the swordfish */
{
    u16 rate;
    if (--OBJ_5C(k) & 0x8000) {
        OBJ_5C(k) = 0;
        OBJ_60(k) = 0;
        OBJ_YTARGET(k) = 0;
        approach_y_target(constant(KC_SHOT_RATE));
        rate = OBJ_5E(k) != 0 || OBJ_XTARGET(k) == 0 ? 2 : constant(KC_SHOT_RATE);
    } else rate = constant(KC_SHOT_RATE);
    approach_x_target(rate);
    run_animation();
    if (OBJ_64(k) & 0x0200) { body_box(move_freely()); return; }
    slope_push_here();
    walk_move();
    keep_in_picture();
    if ((OBJ_CONTACT_WORD(k) & TOUCHES) || OBJ_5E(k) == 0) stand(); else cpu.a = OBJ_5E(k);
    box_as_is();
}
/* out of the picture and out of the level: OBJ_62: the way it is left, OBJ_5C: frames */
static void shot_out_of_level(u16 k)
{
    W16(0x0533) = 2;
    if (--OBJ_5C(k) & 0x8000) { LeaveReason = OBJ_62(k) & 0xFF; leave_at_once(); }
    move_freely();
    run_animation();
    OBJ_COLLIDES(active_kong()) = 0;
    OBJ_COLLIDES(other_kong()) = 0;
    box_as_is();
}

/* $B8AA2F: 1D: shot out of a barrel. The numbers are Kong 1's for both. */
static void state_barrel_shot(void)
{
    TrailFlags |= 2;
    Constants = OBJ_CONSTANTS(other_object(Kong1Object));
    KD_FLAGS(this_data()) |= KD_RUNS;
    W16(0x0474) |= 0xC000;
    u16 k = this_object(), buttons = 0x01;
    if (--OBJ_5E(k) & 0x8000) { OBJ_5E(k) = 0; OBJ_64(k) = 0; buttons = 0x0F; }
    read_buttons(buttons);
    if (OBJ_62(k) & 0xFF) shot_out_of_level(k);
    else if (MountType == 0 || MountType == TYPE_ELEPHANT || MountType == TYPE_SPIDER) shot_animals_can_grab(k);
    else shot_fliers(k);
    end_turn();
}
NATIVE(0xB8AA2F, state_barrel_shot, OBJ, 0) { y_is_this(); state_barrel_shot(); }

/* $B8ABB3: 21: thrown back */
static void state_pushed(void)
{
    read_buttons(0x01);
    kong_gravity();
    approach_x_target(3);
    move_on_ground();
    grab_handles();
    enter_water();
    end_turn();
}
NATIVE(0xB8ABB3, state_pushed, OBJ, 0) { y_is_this(); state_pushed(); }

/* ---- with an animal --------------------------------------------------------------------------------------------------------------------------- */

/* $B8ADC5, $B8ADD8: the animal's body hurts */
static void hurt_by_touch(void) { attack_box_too(0x0B); OBJ_ANIM_FLAGS(this_object()) |= 0x4000; }
NATIVE(0xB8ADC5, hurt_by_touch, RTS, 0) { hurt_by_touch(); }
static bool strikes(void) { return (OBJ_ANIM_FLAGS(this_object()) & 0x3F00) == 0x1300; }
static void hurt_by_flying(void) { if (!strikes()) { attack_box_too(0x0C); OBJ_ANIM_FLAGS(this_object()) |= 0x4000; } }
NATIVE(0xB8ADD8, hurt_by_flying, RTS, 0) { hurt_by_flying(); }

/* $B8AD5C: only in level $2A of the map: charging into a thing of type $2F8 at one place asks for number $16 */
static bool in_reach(u16 o) { return OBJ_X(o) >= W16(0x18A7) && OBJ_X(o) < W16(0x18A9); }
static bool charge_at_2f8(void)
{
    u16 k = this_object();
    if (StartLevel != 0x2A || (OBJ_ANIM_FLAGS(k) & 0x0700) != 0x0200) return false;
    if (OBJ_MESSAGE(k) != 0x0080) { hurt_by_touch(); return false; }
    OBJ_MESSAGE(k) = 0;
    u16 thing = OBJ_SENDER(k);                  /* here the address itself */
    if (OBJ_TYPE(thing) != 0x02F8 || (u16)(W16(0x18A1) + 0xE0) >= 0x01C0 || !in_reach(thing) || !in_reach(k)) return false;
    request(REQ_UPDRAFT);
    RequestArg(0) = (u16)(OBJ_X(thing) - OBJ_X(k)) >> 1 & 0x4000;
    return true;
}
NATIVE(0xB8AD5C, charge_at_2f8, RTS, C) { cpu.c = charge_at_2f8(); }

/* $B8AC78: the elephant takes in water, one more every 8 frames, up to 7 */
static void take_in_water(void)
{
    if ((LevelFlags2 & 0x0020) && !(FrameCount & 7) && (u16)(SprayPower + 1) < 8) SprayPower++;
}
NATIVE(0xB8AC78, take_in_water, RTS, 0) { take_in_water(); }

static void ride_on_ground(u16 buttons) { read_buttons(buttons); check_edge(); fall_and_move(); enter_water(); }
static void ride_in_air(u16 buttons) { fall_by_buttons(buttons); enter_water(); }

/* $B8AC29, $B8AC3E, $B8AC94, $B8ACA9, $B8ACC1: 23, 24, 26, 27, 28: the elephant */
NATIVE(0xB8AC29, state_ride_walk, OBJ, 0)      { y_is_this(); ride_on_ground(0x10); charge_at_2f8(); end_turn(); }
NATIVE(0xB8AC3E, state_ride_air, OBJ, 0)       { y_is_this(); ride_in_air(0x11); charge_at_2f8(); end_turn(); }
NATIVE(0xB8AC94, state_ride_carry, OBJ, 0)     { y_is_this(); held_is_block(); ride_on_ground(0x12); charge_at_2f8(); end_turn(); }
NATIVE(0xB8ACA9, state_ride_carry_air, OBJ, 0) { y_is_this(); held_is_block(); ride_in_air(0x13); charge_at_2f8(); end_turn(); }
NATIVE(0xB8ACC1, state_ride_duck, OBJ, 0)      { y_is_this(); ride_on_ground(0x01); charge_at_2f8(); end_turn(); }

/* $B8AC56: 25: swims */
static void state_ride_surface(void)
{
    read_buttons(0x15);
    if (state_is(STATE_RIDE_SURFACE)) { face_goal(); bob(Mount != 0); take_in_water(); fall_and_move(); }
    end_turn();
}
NATIVE(0xB8AC56, state_ride_surface, OBJ, 0) { y_is_this(); state_ride_surface(); }

/* $B8ACD6: 29: takes something up or throws it */
static void state_ride_throw(void) { held_is_block(); if (holds_still()) show_and_box(); else fall_and_move(); charge_at_2f8(); end_turn(); }
NATIVE(0xB8ACD6, state_ride_throw, OBJ, 0) { y_is_this(); state_ride_throw(); }

void suck(void);                                /* $B8C663 */
/* $B8ACFA: 2A: draws things near with its trunk */
NATIVE(0xB8ACFA, state_ride_suck, OBJ, 0)   { y_is_this(); read_buttons(0x14); suck(); check_edge(); fall_and_move(); enter_water(); charge_at_2f8(); end_turn(); }
/* $B8AD12: 2B */
NATIVE(0xB8AD12, state_ride_cry, OBJ, 0)    { y_is_this(); read_buttons(0x14); OBJ_XTARGET(this_object()) = 0; check_edge(); fall_and_move(); enter_water(); end_turn(); }
/* $B8AD28: 2C */
NATIVE(0xB8AD28, state_ride_charge, OBJ, 0) { y_is_this(); ride_on_ground(0x10); end_turn(); }

/* $B8ADF5: the bird has flown into something (message $80). True: it turns over; false: it has struck it */
bool strike_from_flight(void)
{
    if (strikes()) { KongFlags |= 0x0001; return false; }
    ride_animation(4);
    OBJ_YSPEED(this_object()) = 0;
    face_goal();
    return true;
}
NATIVE(0xB8ADF5, strike_from_flight, RTS, C) { cpu.c = strike_from_flight(); }

static bool turned_over(void)
{
    u16 k = this_object();
    if (OBJ_MESSAGE(k) != 0x0080) return false;
    OBJ_MESSAGE(k) = 0;
    return strike_from_flight();
}

/* $B8AD3A: 2D: the bird flies */
static void state_fly(void) { if (!turned_over()) { read_buttons(0x16); fly_move(); hurt_by_flying(); } end_turn(); }
NATIVE(0xB8AD3A, state_fly, OBJ, 0) { y_is_this(); state_fly(); }
/* $B8AE19: 2E */
NATIVE(0xB8AE19, state_fly_strike, OBJ, 0) { y_is_this(); read_buttons(0x16); attack_box(0x10); fly_move(); end_turn(); }
/* $B8AE2C: 2F */
static void state_fly_turn(void) { if (!turned_over()) { read_buttons(0x01); fly_move(); hurt_by_flying(); } end_turn(); }
NATIVE(0xB8AE2C, state_fly_turn, OBJ, 0) { y_is_this(); state_fly_turn(); }
/* $B8AE4E: 30: darts forwards with the speed OBJ_5C until it hits a wall */
static void state_fly_pushed(void)
{
    read_buttons(0x17);
    u16 k = this_object();
    OBJ_XSPEED(k) = OBJ_XTARGET(k) = OBJ_5C(k);
    attack_box(0x10);
    fly_move();
    if ((OBJ_CONTACT_WORD(k) & WALLS) == WALLS) { set_state(k, STATE_FLY); ride_animation(0); }
    end_turn();
}
NATIVE(0xB8AE4E, state_fly_pushed, OBJ, 0) { y_is_this(); state_fly_pushed(); }
/* $B8AE81: 31 */
NATIVE(0xB8AE81, state_fly_hurt, OBJ, 0) { y_is_this(); read_buttons(0x01); approach_x_target(4); fly_move(); end_turn(); }

/* $B8AE94: 32: the animal that the Kongs were falls out of the level */
static void state_ride_fallen(void)
{
    request(REQ_NOTHING);
    kong_gravity();
    approach_goal();
    slope_push_here();
    move_freely();
    keep_in_picture();
    check_ground_below();
    run_animation();
    end_turn();
}
NATIVE(0xB8AE94, state_ride_fallen, OBJ, 0) { y_is_this(); state_ride_fallen(); }

/* ---- the partner -------------------------------------------------------------------------------------------------------------------------------- */

static void walk_trail(void) { step_on_trail(); show_trail_step(); run_animation(); }
static bool trail_is_over(void) { return ((TrailTail + 2) & 0x3F) == TrailHead; }

/* $B8AEB5: 33: follows the active Kong; on an object that moves it catches up two steps at a time */
static void state_follow(void)
{
    OBJ_COLLIDES(this_object()) &= ~0x0004;
    if (OBJ_CONTACT_BEFORE(active_kong()) & 0x10) TrailFlags |= 2;
    walk_trail();
    end_turn();
}
NATIVE(0xB8AEB5, state_follow, OBJ, 0) { y_is_this(); state_follow(); }

/* $B8AEDB: 34: follows into the barrel or the rocket */
static void state_follow_into(void)
{
    walk_trail();
    u16 where = OBJ_STATE(active_kong());
    if (trail_is_over() && (where == STATE_IN_BARREL || where == STATE_ROCKET)) {
        u16 k = this_object();
        OBJ_FRAME(k) = 0;
        OBJ_FRAME_SHOWN(k) = 0;
        OBJ_5C(k) = 0;
        set_state(k, STATE_WITH_OTHER);
    }
    end_turn();
}
NATIVE(0xB8AEDB, state_follow_into, OBJ, 0) { y_is_this(); state_follow_into(); }

/* $B8AF11: 35: is where OBJ_5C is. Without one it stays (the original asks the partner, itself). */
static void state_with_other(void)
{
    u16 k = this_object(), other = other_object(OBJ_5C(k));
    if (other == 0) other = other_kong();
    OBJ_X(k) = OBJ_X(other);
    OBJ_Y(k) = OBJ_Y(other);
    end_turn_short();
}
NATIVE(0xB8AF11, state_with_other, OBJ, 0) { y_is_this(); state_with_other(); }

/* ---- hurt -------------------------------------------------------------------------------------------------------------------------------------------- */

/* $B8AF27: 36 */
static void state_hurt(void)
{
    GameFlags |= GF_NO_TRAIL;
    read_buttons(0x00);
    OBJ_60(this_object()) = 0;
    fall_without_box();
    end_turn();
}
NATIVE(0xB8AF27, state_hurt, OBJ, 0) { y_is_this(); state_hurt(); }

/* $B8AF3D: 37: runs away to the right, faster and faster, jumps over walls; when it has not got anywhere for 8 frames it goes up and away */
static void state_hurt_run(void)
{
    GameFlags |= GF_NO_TRAIL;
    if (out_of_picture()) { absent(this_object()); end_turn_short(); return; }
    u16 k = this_object();
    OBJ_60(k)++;
    OBJ_COLLIDES(k) = 0;
    if ((OBJ_CONTACT_WORD(k) & 0x0203) == 0x0003) OBJ_YSPEED(k) = -0x0800;
    u16 speed = OBJ_60(k) << 3;
    if (speed >= 0x0600) speed = 0x0600;
    OBJ_XSPEED(k) = OBJ_XTARGET(k) = speed;
    walk_move();
    OBJ_XSPEED(k) = OBJ_XTARGET(k) = constant(KC_FLEE_SPEED);
    fall_without_box();
    if ((u16)(OBJ_5E(k) - OBJ_X(k) + 4) >= 8) { OBJ_5C(k) = 0; OBJ_5E(k) = OBJ_X(k); }
    else if (++OBJ_5C(k) >= 8) {
        OBJ_YSPEED(k) = 0;
        stop(k);
        set_state(k, STATE_HURT_FLEE);
        kong_animation(0x22);
    }
    end_turn_short();
}
NATIVE(0xB8AF3D, state_hurt_run, OBJ, 0) { y_is_this(); state_hurt_run(); }

/* $B8AFBF: 38 */
static void state_hurt_flee(void)
{
    if (out_of_picture()) { absent(this_object()); return; }
    move_freely();
    blink();
    run_animation();
    end_turn_short();
}
NATIVE(0xB8AFBF, state_hurt_flee, OBJ, 0) { y_is_this(); state_hurt_flee(); }

/* $B8AFD8: 39: the partner waits OBJ_5C frames before it takes over */
static void state_takeover_wait(void)
{
    u16 k = this_object();
    if (--OBJ_5C(k) & 0x8000) { set_state(k, STATE_TAKEOVER); protect(); kong_animation(0x7E); }
}
NATIVE(0xB8AFD8, state_takeover_wait, OBJ, 0) { y_is_this(); state_takeover_wait(); }

/* $B8B0A3: a speed for the way: 64 pixels a frame when far (128 pixels), else a sixteenth, 3 pixels at least, so it comes there exactly */
static u16 takeover_speed(u16 way)
{
    u16 far = way & 0x8000 ? -way : way;
    u16 speed = far >= 0x80 ? 0x4000 : far < 4 ? far << 8 : far << 4 < 0x0300 ? 0x0300 : far << 4;
    return way & 0x8000 ? -speed : speed;
}
NATIVE(0xB8B0A3, takeover_speed, RTS, A | X | Y) { flags_are_of_a(); if (cpu.a == 0) cpu.y--; cpu.a = takeover_speed(cpu.a); }

/* $B8B086: true: is where the hurt Kong was */
static bool takeover_there(void)
{
    u16 k = this_object();
    OBJ_XSPEED(k) = takeover_speed(SavedX - OBJ_X(k));
    OBJ_YSPEED(k) = takeover_speed(SavedY - OBJ_Y(k));
    return OBJ_XSPEED(k) == 0 && OBJ_YSPEED(k) == 0;
}
NATIVE(0xB8B086, takeover_there, RTS, N) { cpu.n = takeover_there(); }

/* $B8AFEF: 3A: flies there and is the active one from then on */
static void state_takeover(void)
{
    u16 k = this_object();
    OBJ_COLLIDES(k) = 0;
    if (!takeover_there()) { move_x_freely(); move_y_freely(); run_animation(); return; }
    unfreeze();
    GameFlags &= ~GF_PARTNER;
    OBJ_X_FRACTION(k) = 0x8000;
    OBJ_Y_FRACTION(k) = 0x8000;
    u16 hurt = active_kong(), order = OBJ_ORDER(k);
    OBJ_ORDER(k) = OBJ_ORDER(hurt);
    OBJ_ORDER(hurt) = order;
    swap_active_kong();
    restore_palettes();
    protect();
    gravity_rising();
    normal_fall_max();
    KD_JUMP_START(this_data()) = FrameCount;
    kong_animation(0x08);
    set_state(k, STATE_AIR);
    u16 now = active_kong();
    OBJ_XSPEED(now) = SavedXSpeed;
    OBJ_YSPEED(now) = -0x0A00;
    if (water_zone() == WATER_UNDER) { OBJ_YSPEED(k) = -0x0200; now = k; }
    if (TwoPlayerMode == 1) {                   /* the other player has to press Start */
        ASSUME(now == k);                       /* the partner has just become the active one */
        set_state(now, STATE_WAIT_START);
        OBJ_64(now) = 0;
        freeze(7, 0);
    }
    end_turn_short();
}
NATIVE(0xB8AFEF, state_takeover, OBJ, 0) { y_is_this(); state_takeover(); }

/* $B8B0D3: 3B: the partner jumps out of a barrel in an arc to its place: OBJ_5C frames, height OBJ_5E, speed OBJ_60, OBJ_62 is added to it */
static void state_tag_arc(void)
{
    walk_trail();
    u16 k = this_object();
    if (--OBJ_5C(k) == 0) {
        copy_layer(active_kong(), k);
        set_state(k, STATE_FOLLOW);
        unfreeze();
    } else {
        OBJ_60(k) += OBJ_62(k);
        OBJ_5E(k) += OBJ_60(k);
        OBJ_Y(k) += asr(OBJ_5E(k), 8);
    }
    end_turn();
}
NATIVE(0xB8B0D3, state_tag_arc, OBJ, 0) { y_is_this(); state_tag_arc(); }
